// Question pool: scenery, daily life, sensory impressions, plus concrete
// station facts the player knows (operator type, how many lines stop,
// neighbour spacing, direction of the sea / the big city, distances).
// No prefecture / line name / first-letter questions, ever.
// Each question carries a model p(yes | station attributes) and the
// attendant cat's reaction lines.

import { clamp, sig, type Station } from "./stations";

export type Category = "life" | "scenery" | "sense" | "station" | "travel" | "train" | "landmark";

export interface Question {
  id: string;
  category: Category;
  /** exclusion group: at most `groupLimit` questions from the group per game */
  group?: string;
  groupLimit?: number;
  text: string;
  /** Set by the engine when this question is asked as an endgame decider. */
  decisive?: boolean;
  /** Concrete station fact (operator type, line count, structure...):
   *  the player knows it reliably and the model is near-deterministic,
   *  so the engine prioritises it in endgame head-to-head questions. */
  hard?: boolean;
  /** Answer-model noise: how much a yes/no may contradict the model p.
   *  Hard facts are near 0.03; soft heuristic questions (facilities,
   *  impressions) sit near 0.2 so one answer nudges the posterior
   *  instead of crushing the true station among urban look-alikes. */
  noise?: number;
  /** Set by the engine for a synthesized regional-landmark time question. */
  landmark?: boolean;
  landmarkId?: string;
  landmarkThreshold?: number;
  reactYes: string;
  reactNo: string;
  p: (s: Station) => number;
}

/** Effective answer noise for a question (see Question.noise). */
export function questionNoise(q: Question): number {
  if (q.noise !== undefined) return q.noise;
  if (q.hard) return 0.03;
  switch (q.category) {
    case "life": return 0.2;
    case "sense": return 0.18;
    case "scenery": return 0.13;
    case "station": return 0.15;
    case "travel": return 0.13;
    case "train": return 0.15;
    case "landmark": return 0.12;
  }
}

const cl = (x: number, lo = 0.04, hi = 0.96) => clamp(x, lo, hi);
const westCoast = (s: Station) => s.coastDir === 5 || s.coastDir === 6 || s.coastDir === 7;
const eastCoast = (s: Station) => s.coastDir === 1 || s.coastDir === 2 || s.coastDir === 3;
const jr = (s: Station) => (s.flags & 1 ? 1 : 0);
const subway = (s: Station) => (s.flags & 2 ? 1 : 0);
const priv = (s: Station) => (s.flags & 16 ? 1 : 0);
// Direction questions: p peaks when the target bearing matches.
const dirP = (bearing: number, target: number, strength: number) =>
  0.5 + strength * Math.cos(((bearing - target) * Math.PI) / 180);
// Direction of the dominant metropolis (Tokyo for the whole capital
// region), not the nearest listed metro: players there mean 都心 even
// when Yokohama is closer, and the old model crushed their stations.
const cityDirP = (target: number) => (s: Station) =>
  cl(dirP(s.bigCityBearing, target, 0.38 * sig((s.bigCityKm - 3) / 4) * sig((110 - s.bigCityKm) / 35)), 0.08, 0.92);
const seaDirP = (target: number) => (s: Station) =>
  s.coastDir < 0
    ? 0.2
    : cl(dirP(s.coastDir * 45, target, 0.42 * sig((28 - s.coastKm) / 10)), 0.05, 0.95);

export const QUESTIONS: Question[] = [
  // ---- 暮らし ----
  {
    id: "bustle", category: "life",
    text: "まず駅前の様子を教えて。駅前は人通りが多くて、にぎやかな感じ？",
    reactYes: "にぎやかな駅前かあ。人の流れが見えてきたよ",
    reactNo: "静かな駅前なんだね。のんびりしてそう",
    p: (s) => cl(sig(-2.8 + 5.0 * s.urban + 0.8 * s.scale)),
  },
  {
    id: "rush", category: "life",
    text: "朝のラッシュ、ぎゅうぎゅうに押し込まれる感じ？",
    reactYes: "うわあ、都会の朝だね…。メモメモ",
    reactNo: "座れる朝は幸せだよねえ",
    p: (s) => cl(sig(-2.8 + 3.4 * s.metroScore + 1.6 * s.central + 0.8 * s.suburb)),
  },
  {
    id: "commute", category: "life",
    text: "朝は、都心のほうへ向かう人が圧倒的に多い？",
    reactYes: "通勤の流れが見えるね。ベッドタウンの匂いがする",
    reactNo: "人の流れはまちまちなんだね",
    p: (s) => cl(sig(-2.2 + 3.4 * s.suburb + 0.8 * s.densScore)),
  },
  {
    id: "convenience", category: "life",
    text: "駅前にコンビニ、ある？",
    reactYes: "コンビニの明かり、ありがたいよね",
    reactNo: "コンビニなし…！なかなか通な駅だね",
    p: (s) => cl(sig(-1.6 + 3.4 * s.urban + 1.6 * s.scale)),
  },
  {
    id: "shotengai", category: "life",
    text: "改札を出ると、お店が並ぶ商店街がある？",
    reactYes: "商店街のいい匂いがしてきそう",
    reactNo: "商店街はないんだね。ふむふむ",
    p: (s) => cl(sig(-2.6 + 3.6 * s.urban + 1.4 * s.scale)),
  },
  {
    id: "taxi", category: "life",
    text: "駅前でタクシーが待ってるの、よく見る？",
    reactYes: "タクシーが待つ駅…それなりの規模だね",
    reactNo: "タクシーはいないかあ",
    p: (s) => cl(sig(-2.4 + 2.6 * s.scale + 2.2 * s.urban)),
  },
  {
    id: "bicycle", category: "life",
    text: "駐輪場に自転車がぎっしり停まってる？",
    reactYes: "自転車の海だね。生活の匂いがする",
    reactNo: "駐輪場はすかすかなんだね",
    p: (s) => cl(sig(-1.8 + 2.6 * s.suburb + 1.4 * s.densScore - 1.2 * s.central)),
  },
  {
    id: "students", category: "life",
    text: "朝、制服の学生さんがたくさん集まる？",
    reactYes: "学生さんで賑わう朝なんだね",
    reactNo: "学生さんは少なめかあ",
    p: (s) => cl(sig(-1.4 + 2.2 * s.scale + 1.0 * s.urban)),
  },
  {
    id: "quietNight", category: "life",
    text: "夜になると駅前は真っ暗で、しーんとしてる？",
    reactYes: "静かな夜…虫の声が聞こえそう",
    reactNo: "夜も明るい駅前なんだね",
    p: (s) => cl(sig(2.6 - 4.4 * s.urban - 1.2 * s.scale)),
  },
  {
    id: "fields", category: "life",
    text: "電車の窓から、田んぼや畑が見える区間がある？",
    reactYes: "田んぼの緑、いいよねえ",
    reactNo: "窓の外は建物ばかりなんだね",
    p: (s) => cl(sig(1.6 - 3.4 * s.urban - 0.004 * s.elev + (s.coastKm < 3 ? -0.4 : 0))),
  },

  // ---- 風景 ----
  {
    id: "seaSmell", category: "scenery", group: "sea", groupLimit: 5,
    text: "海の匂い、する？",
    reactYes: "潮の香り…！海が近いんだね",
    reactNo: "海の匂いはしないかあ",
    p: (s) => cl(sig((4.5 - s.coastKm) / 1.7)),
  },
  {
    id: "waves", category: "scenery", group: "sea", groupLimit: 5,
    text: "波の音が聞こえるくらい、海が近い？",
    reactYes: "波の音が聞こえる駅、最高だね",
    reactNo: "波の音までは届かないんだね",
    p: (s) => cl(sig((1.0 - s.coastKm) / 0.55)),
  },
  {
    id: "sunsetSea", category: "scenery", group: "sea", groupLimit: 5,
    text: "海に沈む夕日が見える場所が、近くにある？",
    reactYes: "夕日の海かあ…ロマンチックだね",
    reactNo: "夕日の海はないんだね",
    p: (s) => cl((westCoast(s) ? sig((7 - s.coastKm) / 3) * 0.92 : sig((2 - s.coastKm) / 2) * 0.22)),
  },
  {
    id: "sunriseSea", category: "scenery", group: "sea", groupLimit: 5,
    text: "海から昇る朝日が見える場所が、近くにある？",
    reactYes: "朝日の海！早起きが楽しくなりそう",
    reactNo: "朝日の海はないかあ",
    p: (s) => cl((eastCoast(s) ? sig((7 - s.coastKm) / 3) * 0.92 : sig((2 - s.coastKm) / 2) * 0.22)),
  },
  {
    id: "mountain", category: "scenery",
    text: "ホームや駅前から、山がどーんと見える？",
    reactYes: "山が見える駅、空気がおいしそう",
    reactNo: "山は見えないんだね。平らな土地かな",
    p: (s) => cl(sig(-1.9 + s.relief / 140 + s.elev / 450 - 1.3 * s.urban)),
  },
  {
    id: "slope", category: "scenery", group: "slope", groupLimit: 2, noise: 0.16,
    text: "駅のまわり、坂が多い？",
    reactYes: "坂の町かあ。自転車が大変そう",
    reactNo: "平らな町なんだね",
    p: (s) => cl(sig(-2.0 + s.relief / 95 + 0.5 * s.suburb)),
  },
  {
    id: "highland", category: "scenery",
    text: "空気がひんやりして、避暑地みたいな高原の感じ？",
    reactYes: "高原の空気かあ。標高が高そうだね",
    reactNo: "高原の感じはないんだね",
    p: (s) => cl(sig((s.elev - 500) / 200)),
  },
  {
    id: "island", category: "scenery",
    text: "大きな島（本土）に行くには、橋か船が必要？",
    reactYes: "島の駅だ…！これは大きな手がかり",
    reactNo: "本土と地続きなんだね",
    p: (s) => (s.island >= 1 ? 0.95 : 0.02),
  },
  {
    id: "fuji", category: "scenery", group: "fuji", groupLimit: 1, noise: 0.18,
    text: "晴れた日に、富士山が見える？",
    reactYes: "富士山が見える…！範囲がぐっと狭まったよ",
    reactNo: "富士山は見えないかあ",
    p: (s) => cl(sig((100 - s.fujiKm) / 22) * 0.62, 0.02, 0.72),
  },
  {
    id: "snow", category: "scenery", group: "winter", groupLimit: 2,
    text: "冬は雪が積もって、雪かきが大変？",
    reactYes: "雪国だね…！真っ白なホームが浮かぶよ",
    reactNo: "雪かきの苦労はないんだね",
    p: (s) => cl(0.03 + 0.92 * Math.pow(s.snow, 1.6)),
  },
  {
    id: "cold", category: "sense", group: "winter", groupLimit: 2,
    text: "冬の朝は耳が痛いくらい寒くて、吐く息が真っ白？",
    reactYes: "キーンと冷えた朝の空気だね",
    reactNo: "そこまで冷え込まないんだね",
    p: (s) => cl(sig(-2 + 3.4 * s.snow + s.elev / 350 + (s.lat - 36) / 6)),
  },
  {
    id: "cicada", category: "sense",
    text: "夏はセミがうるさくて、蒸し暑い？",
    reactYes: "セミの大合唱だね。夏の匂いがする",
    reactNo: "涼しい夏なんだね。うらやましい",
    p: (s) => cl(sig(-1.8 + 3.6 * s.warm - s.elev / 400)),
  },
  {
    id: "mildWinter", category: "scenery",
    text: "冬でもコートなしで歩ける日があるくらい、暖かい？",
    reactYes: "暖かい土地だね。南の風が吹いてる",
    reactNo: "冬はしっかり寒いんだね",
    p: (s) => cl(sig((33.8 - s.lat) / 1.6 - s.elev / 600)),
  },
  {
    id: "port", category: "scenery", group: "sea", groupLimit: 5,
    text: "港に船が泊まってるのが見える？",
    reactYes: "港町だね。船の汽笛が聞こえそう",
    reactNo: "港は見えないかあ",
    p: (s) => cl(sig((1.4 - s.coastKm) / 0.9 + 0.5 * s.scale - 0.5)),
  },
  {
    id: "stars", category: "scenery",
    text: "夜、星がよく見える？",
    reactYes: "満天の星かあ。空が広いんだね",
    reactNo: "街の明かりで星は見えにくいんだね",
    p: (s) => cl(sig(2.3 - 4.6 * s.urban - 0.8 * s.scale)),
  },

  // ---- 音・匂い・感覚 ----
  {
    id: "melody", category: "sense", group: "sound", groupLimit: 2,
    text: "電車が発車するとき、メロディが流れる？",
    reactYes: "発車メロディ、耳に残るよね",
    reactNo: "メロディはないんだね",
    p: (s) => cl(sig(-1.7 + 2.8 * s.metroScore + 1.3 * (s.flags & 2 ? 1 : 0) + 0.9 * (s.flags & 16 ? 1 : 0) - 0.6 * (s.flags & 1 && s.urban < 0.3 ? 1 : 0))),
  },
  {
    id: "bell", category: "sense", group: "sound", groupLimit: 2,
    text: "発車の合図は、ベルやブザーの音？",
    reactYes: "ベルの音…ローカル線の響きだね",
    reactNo: "ベルじゃないんだね",
    p: (s) => cl(sig(1.4 - 2.6 * s.metroScore - 1.2 * s.urban)),
  },
  {
    id: "announcement", category: "sense",
    text: "アナウンスは自動音声じゃなくて、駅員さんの肉声が多い？",
    reactYes: "肉声のアナウンス、温かみがあるよね",
    reactNo: "自動音声なんだね",
    p: (s) => cl(sig(1.2 - 2.4 * s.scale - 1.6 * s.urban), 0.05, 0.78),
  },
  {
    id: "crossing", category: "sense",
    text: "近くで踏切の「カンカン」いう音が聞こえる？",
    reactYes: "踏切の音、生活に溶け込んでるね",
    reactNo: "踏切の音は聞こえないかあ",
    p: (s) => cl(sig(0.9 - 2.6 * (s.flags & 2 ? 1 : 0) - 1.8 * s.central + 0.4 * s.suburb)),
  },
  {
    id: "shinkSound", category: "sense",
    text: "新幹線が「びゅーん」って通過する音、聞こえる？",
    reactYes: "新幹線の通過音…！近くだね",
    reactNo: "新幹線の音は聞こえないんだね",
    p: (s) => cl(sig((2.2 - s.shinkKm) / 1.1)),
  },
  {
    id: "seaBreeze", category: "sense", group: "sea", groupLimit: 5,
    text: "夏、潮風で肌がベタベタする？",
    reactYes: "潮風のベタベタ、夏の海辺だね",
    reactNo: "潮風は感じないかあ",
    p: (s) => cl(sig((3 - s.coastKm) / 1.8) * (0.35 + 0.65 * s.warm)),
  },
  {
    id: "snowCrunch", category: "sense", group: "winter", groupLimit: 2,
    text: "冬、雪を踏む「キュッキュッ」いう音がする？",
    reactYes: "雪を踏む音…冷たい空気が伝わってくる",
    reactNo: "雪の音はしないんだね",
    p: (s) => cl(0.02 + 0.9 * s.snow),
  },

  // ---- 駅の様子 ----
  {
    id: "freq", category: "station", group: "freq", groupLimit: 1,
    text: "電車は10分も待てば来るくらい、本数が多い？",
    reactYes: "本数が多いと、時刻表いらずだよね",
    reactNo: "時刻表とにらめっこなんだね",
    p: (s) => cl(sig(-3.0 + 4.2 * s.metroScore + 1.8 * s.scale + 1.2 * s.densScore)),
  },
  {
    id: "waitLong", category: "station", group: "freq", groupLimit: 1,
    text: "電車を逃すと、30分以上待つことがある？",
    reactYes: "1本逃すと大変だね…",
    reactNo: "すぐ次が来るんだね",
    p: (s) => cl(sig(2.4 - 3.8 * s.metroScore - 1.6 * s.scale - 1.4 * s.urban)),
  },
  {
    id: "oneMan", category: "station",
    text: "電車はワンマン運転（車掌さんがいない）？",
    reactYes: "ワンマン運転かあ。運転士さんと二人きりだね",
    reactNo: "車掌さんがいるんだね",
    p: (s) => cl(sig(2.3 - 4.2 * s.urban - 1.6 * s.scale), 0.03, 0.92),
  },
  {
    id: "icGate", category: "station",
    text: "改札はICカードをタッチするタイプ？",
    reactYes: "ピッとタッチだね",
    reactNo: "切符を駅員さんに見せるタイプかな",
    p: (s) => cl(sig(-1.8 + 3.6 * s.metroScore + 2.2 * s.urban + 0.8 * s.scale), 0.1, 0.97),
  },
  {
    id: "unmanned", category: "station",
    text: "駅員さんがいない時間が多い、無人駅っぽい感じ？",
    reactYes: "無人駅の静けさ…いいよね",
    reactNo: "駅員さんがいるんだね",
    p: (s) => cl(sig(2.5 - 3.4 * s.scale - 2.6 * s.urban)),
  },
  {
    id: "longTrain", category: "station", group: "trainLen", groupLimit: 2,
    text: "電車は10両くらいの、長い編成？",
    reactYes: "長い電車がホームいっぱいに…！",
    reactNo: "そこまで長くはないんだね",
    p: (s) => cl(sig(-2.8 + 3.8 * s.metroScore + 1.4 * s.central)),
  },
  {
    id: "shortTrain", category: "station", group: "trainLen", groupLimit: 2,
    text: "電車は1両か2両の、短い編成？",
    reactYes: "短い編成、かわいいよね",
    reactNo: "それなりの長さなんだね",
    p: (s) => cl(sig(1.8 - 3.4 * s.urban - 1.8 * s.scale)),
  },
  {
    id: "underground", hard: true, category: "station", noise: 0.12,
    text: "ホームは地下か高架で、地上の景色が見えない？",
    reactYes: "景色の見えないホームかあ",
    reactNo: "地上で景色が見えるんだね",
    p: (s) => cl(sig(-2.4 + 3.2 * (s.flags & 2 ? 1 : 0) + 2.0 * s.central)),
  },
  {
    id: "wooden", category: "station",
    text: "駅舎は木造で、昔ながらの雰囲気？",
    reactYes: "木造駅舎…歴史を感じるね",
    reactNo: "今風の駅舎なんだね",
    p: (s) => cl(sig(0.9 - 2.2 * s.urban - 1.8 * s.scale), 0.04, 0.8),
  },
  {
    id: "terminal", hard: true, category: "station", noise: 0.07,
    text: "ここが終点になる電車がある？（折り返して戻っていく電車）",
    reactYes: "終点になる電車があるんだね。旅の終わりの空気だ",
    reactNo: "終点の電車はないんだね",
    p: (s) => (s.flags & 8 ? 0.85 : 0.14),
  },
  {
    id: "transfer", hard: true, category: "station", noise: 0.14,
    text: "乗り換えの人がたくさん行き交う？",
    reactYes: "乗り換えで賑わう駅なんだね",
    reactNo: "乗り換え客は少なめかあ",
    p: (s) => cl(sig(-2.8 + 2.2 * (s.lines >= 3 ? 1 : 0) + 2.4 * s.urban + 0.5 * s.lines)),
  },
  {
    id: "express", category: "station", group: "expressPass", groupLimit: 2, noise: 0.18,
    text: "急行や特急みたいな、速い電車が止まる？",
    reactYes: "速い電車が止まる駅、便利だね",
    reactNo: "各駅停車だけなんだね",
    p: (s) => cl(sig(-2.2 + 2.0 * s.scale + 2.2 * s.urban + 0.9 * s.metroScore)),
  },
  {
    id: "spacingNear", category: "station", group: "spacing", groupLimit: 4,
    text: "隣の駅まで、歩いても行けそうなくらい近い？",
    reactYes: "駅と駅が近いんだね。都会の密度だ",
    reactNo: "隣駅までは遠いんだね",
    p: (s) => cl(sig((1.05 - s.spacing) / 0.4)),
  },
  {
    id: "spacingFar", category: "station", group: "spacing", groupLimit: 4,
    text: "隣の駅まで、けっこう距離がある？",
    reactYes: "駅間が長いんだね。車窓の景色が楽しめそう",
    reactNo: "駅間は短めなんだね",
    p: (s) => cl(sig((s.spacing - 3.0) / 1.2)),
  },
  {
    id: "passingLoop", category: "station",
    text: "駅で、反対向きの電車と行き違い待ちをすることがある？",
    reactYes: "行き違い待ち…単線のローカル線だね",
    reactNo: "行き違い待ちはないんだね",
    p: (s) => cl(sig(-1.4 + s.spacing / 1.8 - 2.2 * s.urban + 0.7 * (s.flags & 1 ? 1 : 0))),
  },
  {
    id: "singlePlatform", category: "station",
    text: "ホームは1面だけの、小さな駅？",
    reactYes: "小さな駅だね。ほっとする規模だ",
    reactNo: "ホームはいくつかあるんだね",
    p: (s) => cl(sig(1.6 - 2.6 * s.scale - 2.4 * s.urban + s.spacing / 3)),
  },
  {
    id: "platformDoor", hard: true, category: "station", noise: 0.12,
    text: "ホームドアが付いてる？",
    reactYes: "ホームドアのある駅かあ",
    reactNo: "ホームドアはないんだね",
    p: (s) => cl(sig(-2.6 + 3.2 * (s.flags & 2 ? 1 : 0) + 2.4 * s.central + 1.2 * s.metroScore)),
  },
  {
    id: "stationBuilding", category: "station",
    text: "駅ビルやデパートが直結してる？",
    reactYes: "駅ビル直結…大きな駅だね",
    reactNo: "駅ビルはないかあ",
    p: (s) => cl(sig(-3 + 2.6 * s.scale + 2.6 * s.urban + 0.27 * s.lines)),
  },

  // ---- 季節・光・食文化 ----
  {
    id: "sunsetLate", category: "sense", group: "sun", groupLimit: 2,
    text: "夏の夕方、19時を過ぎてもまだ明るい？",
    reactYes: "日が長い夕方だね。西の空の色がする",
    reactNo: "19時には暗くなってるんだね",
    p: (s) => cl(sig((s.summerSunsetMin - 19 * 60) / 16)),
  },
  {
    id: "winterDark", category: "sense", group: "sun", groupLimit: 2,
    text: "冬の朝、7時を過ぎてもまだ暗い？",
    reactYes: "冬の朝が遅い土地だね",
    reactNo: "7時には明るくなってるんだね",
    p: (s) => cl(sig((s.winterSunriseMin - 7 * 60) / 16)),
  },
  {
    id: "sakuraEarly", category: "scenery", group: "sakura", groupLimit: 1,
    text: "桜は3月中に咲くことが多い？",
    reactYes: "桜の早い土地だね。春が早いんだ",
    reactNo: "桜はもっと後なんだね",
    p: (s) => cl(sig((35.6 - s.lat) / 1.1 - s.elev / 700)),
  },
  {
    id: "sakuraLate", category: "scenery", group: "sakura", groupLimit: 1,
    text: "桜はゴールデンウィークの頃に咲く？",
    reactYes: "桜が遅い…北の春だね",
    reactNo: "桜はもっと早いんだね",
    p: (s) => cl(sig((s.lat - 41.5) / 1.2 + s.elev / 600 - 1)),
  },
  {
    id: "udonBroth", category: "life", group: "culture", groupLimit: 2, noise: 0.24,
    text: "地元のうどんやそばのつゆは、濃い色をしてる？",
    reactYes: "濃い色のつゆかあ。東の味だね",
    reactNo: "薄い色のつゆなんだね",
    p: (s) => cl(sig((s.lon - 137.6) / 1.4)),
  },
  {
    id: "natto", category: "life", group: "culture", groupLimit: 2, noise: 0.24,
    text: "納豆は、朝ごはんの定番？",
    reactYes: "納豆が定番かあ",
    reactNo: "納豆はあまり食べないんだね",
    p: (s) => cl(sig((s.lon - 136.8) / 2.2 + (s.lat - 36) / 8)),
  },
  {
    id: "mochiRound", category: "life", group: "culture", groupLimit: 2, noise: 0.24,
    text: "お正月のお餅は、丸い形？",
    reactYes: "丸餅かあ。西のお正月だね",
    reactNo: "四角いお餅なんだね",
    p: (s) => cl(sig((137.2 - s.lon) / 1.4)),
  },
  {
    id: "heat35", category: "sense",
    text: "夏に35度を超える日が、よくある？",
    reactYes: "猛暑の土地だね…。アスファルトが熱そう",
    reactNo: "そこまで暑くはならないんだね",
    p: (s) => cl(sig(-1.6 + 2.4 * sig((38.5 - s.lat) / 1.5) * sig((s.lat - 32.5) / 1.5) + Math.min(s.coastKm, 40) / 22 - s.elev / 220 + 0.7 * s.urban)),
  },
  {
    id: "pipesFreeze", category: "life", group: "winter", groupLimit: 2,
    text: "冬は水道が凍る心配をする？",
    reactYes: "水道が凍る寒さ…！本格的な冬だね",
    reactNo: "凍る心配はないんだね",
    p: (s) => cl(sig(-2.2 + 3 * s.snow + s.elev / 300 + (s.lat - 37) / 5)),
  },
  {
    id: "beach", category: "scenery", group: "sea", groupLimit: 5,
    text: "近くに海水浴場がある？",
    reactYes: "海水浴場が近いんだ。夏は賑わいそう",
    reactNo: "海水浴場はないかあ",
    p: (s) => cl(sig((2.5 - s.coastKm) / 1.4) * (0.3 + 0.7 * s.warm)),
  },
  {
    id: "ski", category: "life",
    text: "冬はスキーやスノボのお客さんが来る？",
    reactYes: "スキー客が来る駅かあ。雪山が近いね",
    reactNo: "スキー客は来ないんだね",
    p: (s) => cl(sig(-2.4 + 2.6 * s.snow + s.relief / 220 + s.elev / 500)),
  },
  {
    id: "planeSound", category: "sense",
    text: "飛行機が低く飛ぶ音が、よく聞こえる？",
    reactYes: "飛行機の音…空港が近いんだね",
    reactNo: "飛行機の音は聞こえないかあ",
    p: (s) => cl(sig((9 - s.airportKm) / 4), 0.02, 0.85),
  },
  {
    id: "frogChorus", category: "sense",
    text: "夏の夜、カエルの合唱が聞こえる？",
    reactYes: "カエルの合唱…田んぼの夜だね",
    reactNo: "カエルの声は聞こえないかあ",
    p: (s) => cl(sig(0.6 - 2.8 * s.urban + 1.2 * s.warm - 0.003 * s.elev)),
  },
  {
    id: "snowMountainView", category: "scenery",
    text: "冬は、山に雪が積もって白く見える？",
    reactYes: "雪化粧の山が見えるんだね",
    reactNo: "山が白くなることはないかあ",
    p: (s) => cl(sig(-1.8 + s.relief / 160 + 2.2 * s.snow + (s.lat - 36) / 6)),
  },

  // ---- 土地の個性 ----
  {
    id: "lake", category: "scenery",
    text: "近くに大きな湖がある？",
    reactYes: "湖のほとりかあ。水面がきらきらしてそう",
    reactNo: "大きな湖はないんだね",
    p: (s) => cl(sig((4 - s.lakeKm) / 2), 0.02, 0.9),
  },
  {
    id: "volcano", category: "scenery",
    text: "近くに火山があって、噴煙が見えることがある？",
    reactYes: "火山の見える土地…！地球の息吹だね",
    reactNo: "火山は近くにないんだね",
    p: (s) => cl(sig((18 - s.volcanoKm) / 7), 0.02, 0.85),
  },
  {
    id: "onsen", category: "life",
    text: "近くに温泉街があって、湯けむりや硫黄の匂いがする？",
    reactYes: "温泉街が近いんだ。いい匂いがしそう",
    reactNo: "温泉街はないかあ",
    p: (s) => cl(sig((6 - s.onsenKm) / 3), 0.02, 0.9),
  },
  {
    id: "bridge", category: "life",
    text: "海を渡る大きな橋が、近くにある？",
    reactYes: "大きな橋…海峡の町だね",
    reactNo: "大きな橋はないんだね",
    p: (s) => cl(sig((14 - s.bridgeKm) / 6), 0.02, 0.85),
  },
  {
    id: "peninsula", category: "scenery", group: "sea", groupLimit: 5,
    text: "海が両側にある、半島の感じ？",
    reactYes: "半島かあ。海に囲まれた空気だね",
    reactNo: "半島の感じはないんだね",
    p: (s) => (s.peninsula >= 2 ? 0.62 : s.peninsula === 1 ? 0.38 : 0.07),
  },
  {
    id: "ria", category: "scenery", group: "sea", groupLimit: 5,
    text: "海沿いに崖や入り江が多くて、険しい海岸？",
    reactYes: "険しい海岸線…波の音が力強そう",
    reactNo: "なだらかな海岸なんだね",
    p: (s) => cl(sig(-2 + (3 - s.coastKm) / 1.5 + s.relief / 180)),
  },
  {
    id: "seaOfJapanSnow", category: "scenery", group: "winter", groupLimit: 2,
    text: "冬は海のほうから雪雲が来て、どんより曇る日が多い？",
    reactYes: "日本海側の冬だね。雪雲の空だ",
    reactNo: "冬も晴れる日が多いんだね",
    p: (s) => cl(0.03 + 0.9 * s.snow * ([0, 5, 6, 7].includes(s.coastDir) ? 1 : 0.15) * sig((45 - s.coastKm) / 18)),
  },
  {
    id: "pacificWinter", category: "scenery",
    text: "冬は晴れる日が多くて、空気がカラカラに乾いてる？",
    reactYes: "太平洋側の冬晴れだね",
    reactNo: "冬は曇りがちなんだね",
    p: (s) => cl(sig(-1.2 + 2.2 * (1 - s.snow) * sig((38 - s.lat) / 2) * sig((s.lat - 32) / 2) + ([2, 3, 4].includes(s.coastDir) ? 0.7 : 0) - s.elev / 400)),
  },
  {
    id: "typhoon", category: "life",
    text: "台風がよく直撃する土地？",
    reactYes: "台風の通り道かあ。大変だね",
    reactNo: "台風はあまり来ないんだね",
    p: (s) => cl(sig(-1.4 + 2.6 * sig((34 - s.lat) / 1.6) * sig((35 - s.coastKm) / 14))),
  },
  {
    id: "ranch", category: "scenery",
    text: "牧場があって、牛や馬が見えることがある？",
    reactYes: "牧場の風景…広い空だね",
    reactNo: "牧場はないかあ",
    p: (s) => cl(sig((s.lat - 41.8) / 1.1 - 2.4 * s.urban) * 0.9 + (s.elev > 450 && s.lat < 34 ? 0.25 : 0)),
  },
  {
    id: "mikan", category: "scenery",
    text: "みかん畑が広がる斜面が見える？",
    reactYes: "みかん色の斜面…暖かい海辺だね",
    reactNo: "みかん畑はないんだね",
    p: (s) => cl(sig(-2.2 + 2.4 * s.warm + s.relief / 200 + (4 - s.coastKm) / 3)),
  },
  {
    id: "apple", category: "scenery",
    text: "りんご畑が広がってる？",
    reactYes: "りんご畑かあ。北の果樹園だね",
    reactNo: "りんご畑はないかあ",
    p: (s) => cl(sig(-2.6 + 2.2 * sig((s.lat - 36.3) / 1.4) + 1.4 * s.snow - 2 * s.urban + (s.elev > 200 ? 0.5 : 0))),
  },
  {
    id: "basin", category: "scenery",
    text: "盆地で、夏は暑くて冬は寒い？",
    reactYes: "盆地の気候かあ。寒暖差が大きそう",
    reactNo: "盆地の感じはないんだね",
    p: (s) => cl(sig(-2.4 + (s.elev > 180 && s.elev < 800 ? 1.6 : 0) + Math.min(s.coastKm, 60) / 24 + s.relief / 260 - 1.2 * s.urban)),
  },
  {
    id: "valley", category: "scenery",
    text: "谷あいの町で、川沿いに家が並んでる？",
    reactYes: "谷あいの町…山に抱かれてるね",
    reactNo: "谷あいの感じはないかあ",
    p: (s) => cl(sig(-2.2 + s.relief / 170 + (s.elev > 120 ? 0.8 : 0) - 2.6 * s.urban)),
  },
  {
    id: "belowSea", category: "scenery",
    text: "海より低い土地で、堤防に囲まれてる感じ？",
    reactYes: "海抜の低い土地かあ",
    reactNo: "堤防の感じはないんだね",
    p: (s) => cl(sig((3 - s.elev) / 1.6) * sig((9 - s.coastKm) / 4)),
  },
  {
    id: "busTerminal", category: "life", group: "bus", groupLimit: 1,
    text: "駅前からバスがたくさん出てる？",
    reactYes: "バスの発着が多い駅なんだね",
    reactNo: "バスは少なめかあ",
    p: (s) => cl(sig(-2.4 + 2.4 * s.scale + 2 * s.suburb + 1.6 * s.urban)),
  },
  {
    id: "noRoof", category: "station",
    text: "ホームに屋根がほとんどない？",
    reactYes: "屋根のないホーム…雨の日は大変だね",
    reactNo: "屋根はあるんだね",
    p: (s) => cl(sig(1.4 - 2.8 * s.scale - 2.6 * s.urban)),
  },
  {
    id: "firefly", category: "sense",
    text: "夏の夜、ホタルが見えることがある？",
    reactYes: "ホタルの光…きれいな水辺だね",
    reactNo: "ホタルは見えないかあ",
    p: (s) => cl(sig(-0.4 - 3 * s.urban + 1.3 * s.warm - 0.002 * s.elev)),
  },
  {
    id: "redMiso", category: "life", group: "culture", groupLimit: 2, noise: 0.24,
    text: "味噌汁は赤味噌（赤だし）が定番？",
    reactYes: "赤だしかあ。東海の味だね",
    reactNo: "赤味噌じゃないんだね",
    p: (s) => cl(sig((1.1 - Math.abs(s.lat - 35.1)) / 0.35) * sig((1.0 - Math.abs(s.lon - 137.1)) / 0.35) * 0.9),
  },

  // ---- 終盤の細かい手がかり ----
  {
    id: "walkSea", category: "scenery", group: "sea", groupLimit: 5,
    text: "駅から海まで、歩いて行ける？",
    reactYes: "歩いて海へ…！海辺の駅だね",
    reactNo: "歩いては行けないんだね",
    p: (s) => cl(sig((1.2 - s.coastKm) / 0.7)),
  },
  {
    id: "fujiBig", category: "scenery", group: "fuji", groupLimit: 1, noise: 0.16,
    text: "富士山が、大きくどーんと見える？",
    reactYes: "大きな富士山…！かなり近いね",
    reactNo: "そこまで大きくは見えないんだね",
    p: (s) => cl(sig((55 - s.fujiKm) / 14) * 0.75, 0.02, 0.8),
  },
  {
    id: "shinkWalk", category: "station",
    text: "新幹線の駅まで、歩いて行ける距離？",
    reactYes: "新幹線の駅が歩ける距離かあ",
    reactNo: "歩いては行けないんだね",
    p: (s) => cl(sig((1.6 - s.shinkKm) / 0.8)),
  },
  {
    id: "gates2", hard: true, category: "station", noise: 0.12,
    text: "改札が2つ以上ある？",
    reactYes: "改札が複数ある大きな駅だね",
    reactNo: "改札は1つなんだね",
    p: (s) => cl(sig(-2.4 + 2.2 * s.scale + 2.2 * s.urban + 0.4 * s.lines)),
  },
  {
    id: "islandPlatform", category: "station",
    text: "ホームの両側に電車が来る、島式ホーム？",
    reactYes: "島式ホームかあ",
    reactNo: "島式じゃないんだね",
    p: (s) => cl(sig(-0.6 + 1.8 * s.scale + 1.6 * s.urban)),
  },

  // ---- 移動の体験 ----
  {
    id: "directHub", category: "travel",
    text: "乗り換えなしで、大きなターミナル駅まで行ける？",
    reactYes: "乗り換えなしでターミナルへ…便利な立地だね",
    reactNo: "ターミナルまでは乗り換えが必要なんだね",
    p: (s) => cl(sig(1.7 - s.hubKm / 26 + 1.1 * s.metroScore + 0.7 * s.suburb - (s.island >= 1 ? 1.4 : 0)), 0.05, 0.94),
  },
  {
    id: "directAirport", category: "travel",
    text: "空港まで乗り換えなしで行ける電車、ある？",
    reactYes: "空港直通…！これは大きな手がかり",
    reactNo: "空港直通はないんだね",
    p: (s) => cl(sig(-3.1 + (45 - s.airportStationKm) / 13 + 1.1 * s.metroScore), 0.02, 0.88),
  },
  {
    id: "seaViewTrain", category: "travel", group: "sea", groupLimit: 5,
    text: "電車に乗ると、海沿いを走る区間がある？",
    reactYes: "車窓に海…！気持ちよさそう",
    reactNo: "海沿いの区間はないんだね",
    p: (s) => cl(sig((6 - s.coastKm) / 3 + 0.2) + 0.18 * sig((32 - s.coastKm) / 16), 0.02, 0.93),
  },
  {
    id: "tunnelTrain", category: "travel",
    text: "電車はトンネルをいくつも通る？",
    reactYes: "トンネルが多い区間かあ。山か地下だね",
    reactNo: "トンネルはあまりないんだね",
    p: (s) => cl(sig(-2.3 + s.relief / 150 + s.elev / 520 - 1.4 * s.urban + 2.4 * subway(s)), 0.03, 0.92),
  },
  {
    id: "riverBridgeTrain", category: "travel", group: "river", groupLimit: 1, noise: 0.22,
    text: "電車で大きな川の橋を渡ることがある？",
    reactYes: "鉄橋を渡る音、いいよねえ",
    reactNo: "大きな川は渡らないんだね",
    p: (s) => cl(0.22 + 0.62 * sig((3.2 - s.riverKm) / 1.9 + 0.3 * s.scale), 0.18, 0.88),
  },
  {
    id: "throughSubway", category: "travel", group: "through", groupLimit: 1, noise: 0.15,
    text: "地下鉄に乗り入れる電車が来る？",
    reactYes: "地下鉄直通かあ。大都市の足だね",
    reactNo: "地下鉄直通はないんだね",
    p: (s) => cl(sig(-3.0 + 2.5 * s.metroScore + 1.5 * priv(s) + 2.6 * subway(s)), 0.02, 0.92),
  },
  {
    id: "shink30", category: "travel",
    text: "新幹線の駅まで、30分くらいで行ける？",
    reactYes: "新幹線が近いんだね。遠出が便利そう",
    reactNo: "新幹線の駅は遠いんだね",
    p: (s) => cl(sig((23 - s.shinkKm) / 9 + 0.7 * s.urban), 0.03, 0.94),
  },
  {
    id: "ferryPort", category: "travel", group: "sea", groupLimit: 5,
    text: "近くにフェリー乗り場がある？",
    reactYes: "フェリー乗り場…港町の空気だね",
    reactNo: "フェリー乗り場はないかあ",
    p: (s) => cl(sig((2.6 - s.coastKm) / 1.4 + 0.9 * s.scale - 1.0), 0.02, 0.85),
  },
  {
    id: "lastTrainEarly", category: "travel", group: "lastTrain", groupLimit: 1, noise: 0.14,
    text: "終電は早くて、夜11時前には終わっちゃう？",
    reactYes: "終電が早いんだね。夜は静かそう",
    reactNo: "遅くまで電車があるんだね",
    p: (s) => cl(sig(1.9 - 3.2 * s.metroScore - 1.6 * s.urban), 0.03, 0.93),
  },
  {
    id: "hourToCity", category: "travel",
    text: "大都市の中心まで、電車で1時間以上かかる？",
    reactYes: "大都市まではちょっと遠いんだね",
    reactNo: "大都市はわりと近いんだね",
    p: (s) => cl(sig((s.bigCityKm - 42) / 16 - 0.8 * s.central), 0.03, 0.95),
  },

  // ---- 駅の設備・規模 ----
  {
    id: "platformFaces", hard: true, category: "station", group: "facility", groupLimit: 6, noise: 0.13,
    text: "ホームは3面以上ある、大きな駅？",
    reactYes: "ホームがたくさんある大きな駅だね",
    reactNo: "ホームは少なめなんだね",
    p: (s) => cl(sig(-3.9 + 0.95 * s.lines + 2.0 * s.scale + 1.5 * s.urban), 0.03, 0.86),
  },
  {
    id: "escalator", category: "station", group: "facility", groupLimit: 6,
    text: "駅にエスカレーターがある？",
    reactYes: "エスカレーターがあるんだね",
    reactNo: "階段だけなんだね",
    p: (s) => cl(sig(-2.7 + 2.7 * s.urban + 1.9 * s.scale + 1.3 * subway(s)), 0.03, 0.95),
  },
  {
    id: "kiosk", category: "station", group: "facility", groupLimit: 6,
    text: "駅の中に売店やコンビニがある？",
    reactYes: "駅ナカにお店があるんだね",
    reactNo: "駅の中にお店はないかあ",
    p: (s) => cl(sig(-3.0 + 2.9 * s.scale + 2.3 * s.urban + 0.3 * s.lines), 0.03, 0.94),
  },
  {
    id: "waitingRoom", category: "station", group: "facility", groupLimit: 6,
    text: "待合室がある？",
    reactYes: "待合室かあ。冬はありがたいよね",
    reactNo: "待合室はないんだね",
    p: (s) => cl(sig(0.7 - 1.7 * s.urban + 0.9 * s.snow - 0.9 * s.central + 0.5 * jr(s)), 0.05, 0.85),
  },
  {
    id: "parking", category: "station", group: "facility", groupLimit: 6,
    text: "駅前に大きな駐車場がある？",
    reactYes: "車で駅まで来る人が多いんだね",
    reactNo: "大きな駐車場はないかあ",
    p: (s) => cl(sig(-1.3 + 1.7 * s.suburb + 1.3 * (1 - s.urban) - 1.7 * s.central + 0.7 * s.scale), 0.04, 0.88),
  },
  {
    id: "rotary", category: "station", group: "facility", groupLimit: 6,
    text: "駅前にロータリーがある？",
    reactYes: "ロータリーのある駅前かあ",
    reactNo: "ロータリーはないんだね",
    p: (s) => cl(sig(-2.3 + 2.2 * s.scale + 1.8 * s.suburb + 1.3 * s.urban - 1.3 * s.central), 0.03, 0.92),
  },
  {
    id: "freePassage", category: "station", group: "facility", groupLimit: 6,
    text: "線路を越える自由通路や歩道橋がある？",
    reactYes: "自由通路があるんだね。反対側にも行きやすい",
    reactNo: "自由通路はないかあ",
    p: (s) => cl(sig(-1.9 + 2.0 * s.scale + 1.6 * s.urban + 0.8 * s.suburb), 0.04, 0.92),
  },
  {
    id: "vending", category: "station", group: "facility", groupLimit: 6,
    text: "ホームに自動販売機がある？",
    reactYes: "自販機があるんだね",
    reactNo: "自販機もない…！なかなか通だね",
    p: (s) => cl(sig(-1.5 + 2.5 * s.urban + 1.6 * s.scale + 0.7 * s.suburb), 0.04, 0.95),
  },
  {
    id: "departureBoard", category: "station", group: "facility", groupLimit: 6,
    text: "電光掲示板で発車時刻が表示される？",
    reactYes: "電光掲示板があるんだね",
    reactNo: "掲示板はないかあ。時刻表が頼りだね",
    p: (s) => cl(sig(-2.5 + 3.0 * s.metroScore + 1.7 * s.urban + 1.1 * s.scale), 0.03, 0.95),
  },
  {
    id: "ticketMachine", category: "station", group: "facility", groupLimit: 6,
    text: "券売機がある？",
    reactYes: "券売機があるんだね",
    reactNo: "券売機がない…！車内精算かな",
    p: (s) => cl(sig(-0.9 + 2.3 * s.scale + 1.9 * s.urban + 0.6 * s.suburb), 0.05, 0.96),
  },

  // ---- 電車の様子 ----
  {
    id: "midTrain", category: "train", group: "trainLen", groupLimit: 2,
    text: "電車は4〜6両くらいの編成？",
    reactYes: "中くらいの編成なんだね",
    reactNo: "そのくらいの長さじゃないんだね",
    p: (s) => cl(0.07 + 0.78 * Math.exp(-Math.pow((s.urban - 0.45) / 0.3, 2)) * (0.45 + 0.55 * s.scale), 0.04, 0.88),
  },
  {
    id: "seatUsually", category: "train",
    text: "朝でも座れることが多い？",
    reactYes: "座れる朝、いいねえ",
    reactNo: "朝は立ってることが多いんだね",
    p: (s) => cl(sig(1.7 - 3.4 * s.metroScore - 1.3 * s.suburb + 0.7 * (1 - s.urban)), 0.04, 0.94),
  },
  {
    id: "silverBody", category: "train", group: "bodyColor", groupLimit: 2,
    text: "電車の車体は銀色（ステンレス）が多い？",
    reactYes: "銀色の車体かあ",
    reactNo: "銀色じゃない車体なんだね",
    p: (s) => cl(sig(-0.7 + 1.9 * s.metroScore + 1.5 * subway(s) + 0.9 * priv(s) - 0.9 * jr(s) * (1 - s.urban)), 0.05, 0.92),
  },
  {
    id: "colorfulBody", category: "train", group: "bodyColor", groupLimit: 2,
    text: "電車は赤や青など、色が付いた車体？",
    reactYes: "色付きの車体…目に浮かぶよ",
    reactNo: "色付きの車体じゃないんだね",
    p: (s) => cl(sig(0.1 + 1.3 * jr(s) * (1 - s.metroScore) + 0.9 * priv(s) * (1 - s.urban) - 1.4 * subway(s) - 0.6 * s.central), 0.04, 0.86),
  },
  {
    id: "boxSeat", category: "train",
    text: "向かい合わせのボックス席がある？",
    reactYes: "ボックス席かあ。旅気分だね",
    reactNo: "ボックス席はないんだね",
    p: (s) => cl(sig(0.3 + 1.7 * jr(s) * (1 - s.urban) + s.spacing / 4.5 - 2.4 * s.metroScore - 1.6 * subway(s)), 0.03, 0.9),
  },
  {
    id: "diesel", category: "train",
    text: "ディーゼル車のエンジン音がする？",
    reactYes: "ディーゼルの音…非電化の区間だね",
    reactNo: "ディーゼルじゃないんだね",
    p: (s) => cl(sig(-2.1 + 2.5 * jr(s) * (1 - s.urban) + s.spacing / 3.2 - 2.0 * s.metroScore), 0.02, 0.86),
  },
  {
    id: "womenOnly", category: "train",
    text: "女性専用車両がある？",
    reactYes: "女性専用車両がある路線かあ",
    reactNo: "女性専用車両はないんだね",
    p: (s) => cl(sig(-3.5 + 4.4 * s.metroScore + 1.5 * s.central), 0.02, 0.86),
  },
  {
    id: "throughOther", category: "train",
    text: "他の会社の電車が乗り入れてくる？",
    reactYes: "他社の電車が来るんだね。色が混ざるホームだ",
    reactNo: "乗り入れはないんだね",
    p: (s) => cl(sig(-2.7 + 2.5 * s.metroScore + 1.3 * priv(s) + 0.7 * (s.lines >= 2 ? 1 : 0)), 0.03, 0.9),
  },
  {
    id: "ledDisplay", category: "train",
    text: "電車の行き先表示はLEDの電光表示？",
    reactYes: "LED表示かあ。今風の車両だね",
    reactNo: "幕式の表示かな",
    p: (s) => cl(sig(-1.7 + 2.7 * s.metroScore + 1.7 * s.urban + 0.6 * priv(s)), 0.04, 0.94),
  },
  {
    id: "passingTrain", category: "train", group: "expressPass", groupLimit: 2, noise: 0.16,
    text: "止まらずに通過する電車が、ビュンと通り過ぎる？",
    reactYes: "通過電車の風圧…！速い電車が走る区間だね",
    reactNo: "通過電車はないんだね",
    p: (s) => cl(sig(-2.7 + 2.3 * s.scale + 2.0 * s.urban + 1.3 * s.metroScore - (s.lines >= 2 ? 0 : 0.7)), 0.03, 0.92),
  },

  // ---- 周辺の目印 ----
  {
    id: "university", category: "landmark", noise: 0.15,
    text: "近くに大学がある？",
    reactYes: "大学が近いんだね。学生さんの町だ",
    reactNo: "大学は近くにないかあ",
    p: (s) => (/大学|医大/.test(s.name) ? 0.96 : cl(sig((2.3 - s.uniKm) / 1.7), 0.03, 0.88)),
  },
  {
    id: "hospital", category: "landmark", noise: 0.15,
    text: "近くに大きな病院がある？",
    reactYes: "大きな病院が近いんだね",
    reactNo: "大きな病院は近くにないかあ",
    p: (s) => (/病院|医大/.test(s.name) ? 0.95 : cl(sig((2.1 - s.hospitalKm) / 1.6), 0.03, 0.86)),
  },
  {
    id: "cityHall", category: "landmark", noise: 0.15,
    text: "市役所や区役所が近くにある？",
    reactYes: "役所が近い…町の中心だね",
    reactNo: "役所は近くにないんだね",
    p: (s) => (/市役所|県庁|区役所/.test(s.name) ? 0.95 : cl(sig((1.9 - s.cityHallKm) / 1.5), 0.03, 0.86)),
  },
  {
    id: "castleTown", category: "landmark", noise: 0.15,
    text: "お城や城下町の雰囲気がある？",
    reactYes: "城下町の空気…歴史を感じるね",
    reactNo: "城下町の感じはないかあ",
    p: (s) => cl(sig((2.6 - s.castleKm) / 2.1) * 0.78, 0.03, 0.78),
  },
  {
    id: "mall", category: "landmark", group: "mall", groupLimit: 2, noise: 0.17,
    text: "大きなショッピングモールが近くにある？",
    reactYes: "モールが近いんだね。週末は賑わいそう",
    reactNo: "大きなモールはないかあ",
    p: (s) => cl(sig(-2.9 + 2.5 * s.suburb + 2.0 * s.urban + 1.3 * s.scale - 1.1 * s.central), 0.03, 0.88),
  },
  {
    id: "supermarket", category: "landmark",
    text: "駅前にスーパーがある？",
    reactYes: "駅前にスーパー、便利だね",
    reactNo: "駅前にスーパーはないかあ",
    p: (s) => cl(sig(-2.1 + 3.1 * s.urban + 1.6 * s.suburb + 1.1 * s.scale), 0.03, 0.94),
  },
  {
    id: "riverWalk", category: "landmark", group: "river", groupLimit: 1, noise: 0.22,
    text: "近くに大きな川が流れてる？",
    reactYes: "大きな川のほとりかあ",
    reactNo: "大きな川は近くにないんだね",
    p: (s) => cl(0.2 + 0.66 * sig((1.3 - s.riverKm) / 0.95), 0.16, 0.88),
  },
  {
    id: "hilltop", category: "landmark", group: "slope", groupLimit: 2, noise: 0.16,
    text: "駅は坂の上や高台にある？",
    reactYes: "高台の駅かあ。見晴らしがよさそう",
    reactNo: "高台ではないんだね",
    p: (s) => cl(sig(-2.2 + s.relief / 130 + s.elev / 55), 0.04, 0.9),
  },
  {
    id: "shrineTemple", category: "landmark", noise: 0.15,
    text: "有名なお寺や神社が近くにある？",
    reactYes: "お寺や神社が近いんだね",
    reactNo: "有名な社寺は近くにないかあ",
    p: (s) => cl(sig((1.6 - s.shrineKm) / 1.3) * 0.85, 0.03, 0.85),
  },
  {
    id: "stadium", category: "landmark", noise: 0.15,
    text: "スタジアムや球場が近くにある？",
    reactYes: "スタジアムが近い…試合の日は大混雑だね",
    reactNo: "スタジアムは近くにないかあ",
    p: (s) => cl(sig((2.2 - s.stadiumKm) / 1.6), 0.02, 0.9),
  },
  {
    id: "bigPark", category: "landmark", noise: 0.15,
    text: "大きな公園が近くにある？",
    reactYes: "大きな公園が近いんだね",
    reactNo: "大きな公園は近くにないかあ",
    p: (s) => cl(sig((1.5 - s.parkKm) / 1.2) * 0.88, 0.03, 0.88),
  },
  // ---- 具体的な手がかり（駅そのものの事実） ----
  {
    id: "jrTrain", hard: true, category: "station", group: "operator", groupLimit: 3,
    text: "JRの電車が止まる駅？",
    reactYes: "JRが止まるんだね。メモメモ",
    reactNo: "JRは止まらないんだね",
    p: (s) => (jr(s) ? 0.97 : 0.08),
  },
  {
    id: "privateTrain", hard: true, category: "station", group: "operator", groupLimit: 3,
    text: "私鉄や地下鉄など、JR以外の電車も止まる？",
    reactYes: "JR以外の電車も来るんだね",
    reactNo: "JR以外の電車は来ないんだね",
    p: (s) => (s.flags & 18 ? 0.96 : 0.08),
  },
  {
    id: "shinkStop", hard: true, category: "station",
    text: "新幹線が止まる駅？",
    reactYes: "新幹線が止まる…！これは大きな手がかり",
    reactNo: "新幹線は止まらないんだね",
    p: (s) => (s.flags & 4 ? 0.98 : 0.02),
  },
  {
    id: "lines2", hard: true, category: "station", group: "lines", groupLimit: 3,
    text: "乗り換えできる路線が、2つ以上ある？",
    reactYes: "2路線以上かあ。乗り換えの駅だね",
    reactNo: "1路線だけなんだね",
    p: (s) => (s.lines >= 2 ? 0.94 : 0.11),
  },
  {
    id: "lines3", hard: true, category: "station", group: "lines", groupLimit: 3,
    text: "乗り入れてる路線は、3つ以上ある？",
    reactYes: "3路線以上…！大きな駅だね",
    reactNo: "そこまでは多くないんだね",
    p: (s) => (s.lines >= 3 ? 0.92 : 0.1),
  },
  {
    id: "lines4", hard: true, category: "station", group: "lines", groupLimit: 3,
    text: "路線が4つ以上集まる、大きなターミナル？",
    reactYes: "4路線以上…！大ターミナルだね",
    reactNo: "大ターミナルではないんだね",
    p: (s) => (s.lines >= 4 ? 0.9 : 0.06),
  },
  {
    id: "spacingMid", category: "station", group: "spacing", groupLimit: 4,
    text: "隣の駅まで、電車で3分以上乗る？",
    reactYes: "隣駅までけっこう乗るんだね",
    reactNo: "隣駅はすぐなんだね",
    p: (s) => cl(sig((s.spacing - 1.9) / 0.55)),
  },
  {
    id: "spacingVeryFar", category: "station", group: "spacing", groupLimit: 4,
    text: "隣の駅まで、電車で10分近く乗ることがある？",
    reactYes: "駅間がすごく長い…！車窓を眺める時間だね",
    reactNo: "そこまでは長くないんだね",
    p: (s) => cl(sig((s.spacing - 5.2) / 1.4)),
  },
  {
    id: "densArea", category: "station", group: "dens", groupLimit: 2, noise: 0.11,
    text: "歩いて行ける範囲に、別の駅もいくつかある？",
    reactYes: "駅が密集してる場所だね。都会の密度だ",
    reactNo: "近くの駅はここだけなんだね",
    p: (s) => cl(sig((s.dens3 - 7) / 3.5)),
  },
  {
    id: "coastBike", category: "scenery", group: "sea", groupLimit: 5, noise: 0.14,
    text: "自転車で海まで行ける距離？",
    reactYes: "自転車で海へ…！海辺の町だね",
    reactNo: "自転車では行けないんだね",
    p: (s) => cl(sig((7.5 - s.coastKm) / 2.6)),
  },
  {
    id: "coastInland", category: "scenery", group: "sea", groupLimit: 5, noise: 0.13,
    text: "海までは車で30分以上かかる、内陸のほう？",
    reactYes: "内陸なんだね。海は遠いかあ",
    reactNo: "海はわりと近いんだね",
    p: (s) => cl(sig((s.coastKm * (s.urban > 0.7 ? 3.0 : 1.7) - 30) / 12)),
  },
  {
    id: "seaSouth", category: "scenery", group: "seaDir", groupLimit: 2, noise: 0.15,
    text: "海は、南の方向にある？",
    reactYes: "海は南かあ。太陽のほうに海があるんだね",
    reactNo: "海は南じゃないんだね",
    p: seaDirP(180),
  },
  {
    id: "seaNorth", category: "scenery", group: "seaDir", groupLimit: 2, noise: 0.15,
    text: "海は、北の方向にある？",
    reactYes: "海は北かあ",
    reactNo: "海は北じゃないんだね",
    p: seaDirP(0),
  },
  {
    id: "seaEast", category: "scenery", group: "seaDir", groupLimit: 2, noise: 0.15,
    text: "海は、東の方向にある？",
    reactYes: "海は東かあ。朝日のほうだね",
    reactNo: "海は東じゃないんだね",
    p: seaDirP(90),
  },
  {
    id: "seaWest", category: "scenery", group: "seaDir", groupLimit: 2, noise: 0.15,
    text: "海は、西の方向にある？",
    reactYes: "海は西かあ。夕日のほうだね",
    reactNo: "海は西じゃないんだね",
    p: seaDirP(270),
  },
  {
    id: "cityNorth", category: "travel", group: "cityDir", groupLimit: 2, noise: 0.14,
    text: "一番近い大都市の中心は、北の方向にある？",
    reactYes: "都心は北かあ。通勤の向きが見えてきた",
    reactNo: "都心は北じゃないんだね",
    p: cityDirP(0),
  },
  {
    id: "citySouth", category: "travel", group: "cityDir", groupLimit: 2, noise: 0.14,
    text: "一番近い大都市の中心は、南の方向にある？",
    reactYes: "都心は南かあ",
    reactNo: "都心は南じゃないんだね",
    p: cityDirP(180),
  },
  {
    id: "cityEast", category: "travel", group: "cityDir", groupLimit: 2, noise: 0.14,
    text: "一番近い大都市の中心は、東の方向にある？",
    reactYes: "都心は東かあ",
    reactNo: "都心は東じゃないんだね",
    p: cityDirP(90),
  },
  {
    id: "cityWest", category: "travel", group: "cityDir", groupLimit: 2, noise: 0.14,
    text: "一番近い大都市の中心は、西の方向にある？",
    reactYes: "都心は西かあ",
    reactNo: "都心は西じゃないんだね",
    p: cityDirP(270),
  },
  {
    id: "hub30", category: "travel",
    text: "大きなターミナル駅まで、電車で30分以内で行ける？",
    reactYes: "ターミナルが近いんだね。便利な立地だ",
    reactNo: "ターミナルまではちょっとかかるんだね",
    p: (s) => cl(sig((19 - s.hubKm) / 6.5 + 0.5 * s.metroScore), 0.04, 0.95),
  },
  {
    id: "cityCenter30", category: "travel",
    text: "大都市の中心まで、30分くらいで行ける？",
    reactYes: "都心が近いんだね",
    reactNo: "都心まではもっとかかるんだね",
    p: (s) => cl(sig((21 - s.bigCityKm) / 7), 0.04, 0.95),
  },
  {
    id: "airport30", category: "travel",
    text: "空港まで、車で30分くらいで行ける？",
    reactYes: "空港が近いんだね",
    reactNo: "空港は遠いんだね",
    p: (s) => cl(sig((26 - s.airportKm) / 9), 0.04, 0.92),
  },
  {
    id: "sunset1915", category: "sense", group: "sun", groupLimit: 2,
    text: "夏至の頃、19時15分を過ぎてもまだ明るい？",
    reactYes: "日がすごく長い夕方だね。西の空だ",
    reactNo: "19時15分には暗くなってるんだね",
    p: (s) => cl(sig((s.summerSunsetMin - (19 * 60 + 15)) / 13), 0.05, 0.93),
  },
  {
    id: "noSnow", category: "scenery", group: "winter", groupLimit: 2,
    text: "雪はほとんど降らない土地？",
    reactYes: "雪の降らない土地かあ",
    reactNo: "雪は降るんだね",
    p: (s) => cl(sig((0.16 - s.snow) / 0.09), 0.04, 0.94),
  },
  {
    id: "noRainySeason", category: "scenery",
    text: "梅雨がほとんどない（ジメジメした梅雨空が続かない）？",
    reactYes: "梅雨がない…！北の土地だね",
    reactNo: "梅雨はあるんだね",
    p: (s) => cl(sig((s.lat - 41.2) / 0.8) * 0.92, 0.03, 0.92),
  },

  // ---- 駅の固有設備 ----
  {
    id: "policeBox", category: "station", group: "facility", groupLimit: 6,
    text: "駅前に交番がある？",
    reactYes: "交番がある駅前かあ。安心感があるね",
    reactNo: "交番はないんだね",
    p: (s) => cl(sig(-2.7 + 2.2 * s.scale + 2.0 * s.urban + 0.8 * s.suburb), 0.03, 0.92),
  },
  {
    id: "elevated", hard: true, category: "station", group: "structure", groupLimit: 3, noise: 0.11,
    text: "ホームは高架の上にある？",
    reactYes: "高架駅かあ。見晴らしがよさそう",
    reactNo: "高架ではないんだね",
    p: (s) => cl(sig(-2.6 + 2.0 * s.central + 1.9 * s.metroScore + 0.9 * priv(s) - 2.6 * subway(s) - 0.8 * jr(s) * (1 - s.urban)), 0.03, 0.93),
  },
  {
    id: "undergroundOnly", hard: true, category: "station", group: "structure", groupLimit: 3, noise: 0.09,
    text: "ホームは地下にある？",
    reactYes: "地下駅かあ。地上の景色は見えないね",
    reactNo: "地下ではないんだね",
    p: (s) => cl(sig(-3.1 + 3.4 * subway(s) + 2.3 * s.central + 0.8 * s.metroScore), 0.02, 0.95),
  },
  {
    id: "platformCurve", category: "station",
    text: "ホームがカーブしていて、電車との隙間が空く場所がある？",
    reactYes: "カーブしたホームかあ。足元注意だね",
    reactNo: "まっすぐなホームなんだね",
    p: (s) => cl(sig(-1.7 + s.relief / 320 + 1.1 * s.urban + (s.spacing < 1 ? 0.5 : 0)), 0.08, 0.75),
  },
  {
    id: "bridgeStation", category: "station", group: "facility", groupLimit: 6,
    text: "改札や駅舎が線路の上にある、橋上駅舎？",
    reactYes: "橋上駅舎かあ。反対側にも出やすいね",
    reactNo: "橋上駅舎ではないんだね",
    p: (s) => cl(sig(-2.5 + 2.0 * s.scale + 1.9 * s.suburb + 1.1 * s.urban - 1.1 * s.central), 0.03, 0.9),
  },
  {
    id: "stationSoba", category: "station", group: "facility", groupLimit: 6,
    text: "駅の中や駅前に、立ち食いそば・うどんの店がある？",
    reactYes: "駅そば…！出汁の匂いがしてきそう",
    reactNo: "駅そばはないかあ",
    p: (s) => cl(sig(-3.1 + 2.6 * s.scale + 2.1 * s.urban + 1.1 * jr(s)), 0.03, 0.9),
  },
  {
    id: "coinLocker", category: "station", group: "facility", groupLimit: 6,
    text: "コインロッカーがある？",
    reactYes: "コインロッカーがあるんだね",
    reactNo: "コインロッカーはないかあ",
    p: (s) => cl(sig(-2.9 + 2.9 * s.scale + 2.2 * s.urban), 0.03, 0.94),
  },
  {
    id: "elevator", category: "station", group: "facility", groupLimit: 6,
    text: "駅にエレベーターがある？",
    reactYes: "エレベーターがあるんだね",
    reactNo: "エレベーターはないんだね",
    p: (s) => cl(sig(-2.5 + 2.4 * s.urban + 1.9 * s.scale + 1.2 * subway(s)), 0.03, 0.95),
  },
  {
    id: "toiletInside", category: "station", group: "facility", groupLimit: 6,
    text: "改札の中にトイレがある？",
    reactYes: "改札内にトイレがあるんだね",
    reactNo: "改札内にはトイレがないかあ",
    p: (s) => cl(sig(-2.1 + 2.6 * s.urban + 1.9 * s.scale), 0.03, 0.94),
  },
  {
    id: "ticketWindow", category: "station", group: "facility", groupLimit: 6,
    text: "駅員さんの窓口（みどりの窓口みたいな有人窓口）がある？",
    reactYes: "有人窓口があるんだね",
    reactNo: "有人窓口はないかあ",
    p: (s) => cl(sig(-2.7 + 2.5 * s.scale + 1.5 * jr(s) + 1.1 * s.urban), 0.03, 0.92),
  },
  {
    id: "postOffice", category: "landmark",
    text: "駅前に郵便局がある？",
    reactYes: "駅前に郵便局かあ。町の中心だね",
    reactNo: "郵便局は近くにないんだね",
    p: (s) => cl(sig(-2.3 + 2.0 * s.urban + 1.4 * s.suburb + 1.0 * s.scale), 0.03, 0.9),
  },
  {
    id: "fastFood", category: "landmark",
    text: "駅前にファストフード店がある？",
    reactYes: "ファストフードがある駅前かあ",
    reactNo: "ファストフードはないんだね",
    p: (s) => cl(sig(-3.1 + 3.1 * s.urban + 1.6 * s.scale), 0.03, 0.93),
  },
  {
    id: "underElevated", category: "station",
    text: "高架下にお店が並んでる？",
    reactYes: "高架下のお店…！都会の匂いがする",
    reactNo: "高架下にお店はないかあ",
    p: (s) => cl(sig(-3.3 + 3.1 * s.central + 1.7 * s.metroScore), 0.02, 0.92),
  },
  {
    id: "waitingStove", category: "station",
    text: "待合室やホームに、ストーブがある？",
    reactYes: "ストーブのある駅…冬の味方だね",
    reactNo: "ストーブはないんだね",
    p: (s) => cl(sig(-2.6 + 3.1 * s.snow + 0.7 * jr(s) - 1.3 * s.urban), 0.02, 0.9),
  },
  {
    id: "footBath", category: "station",
    text: "駅に足湯がある？",
    reactYes: "足湯…！温泉地の駅だね",
    reactNo: "足湯はないかあ",
    p: (s) => cl(sig((3.2 - s.onsenKm) / 1.6) * 0.72, 0.02, 0.72),
  },
  {
    id: "bigClock", category: "station", group: "facility", groupLimit: 6,
    text: "駅前に大きな時計や時計台がある？",
    reactYes: "大きな時計かあ。待ち合わせの目印だね",
    reactNo: "大きな時計はないんだね",
    p: (s) => cl(sig(-2.9 + 2.3 * s.scale + 2.0 * s.urban), 0.03, 0.9),
  },
  {
    id: "siding", category: "station",
    text: "電車が停まってる留置線や引き上げ線が見える？",
    reactYes: "留置線が見えるんだね。電車の寝床だ",
    reactNo: "留置線は見えないかあ",
    p: (s) => cl(sig(-2.7 + 2.1 * (s.flags & 8 ? 1 : 0) + 1.4 * s.scale + 0.9 * jr(s)), 0.03, 0.9),
  },
  {
    id: "narrowPlatform", category: "station",
    text: "ホームの幅が狭くて、すれ違うのが大変な場所がある？",
    reactYes: "狭いホームかあ。ラッシュは大変そう",
    reactNo: "ホームは広々してるんだね",
    p: (s) => cl(sig(-0.9 - 1.7 * s.scale + 1.5 * s.central + 0.9 * subway(s)), 0.05, 0.85),
  },


  // ---- 終盤の対決質問（候補同士を分ける具体的な事実） ----
  {
    id: "subwayTrain", category: "station", hard: true,
    text: "地下鉄の電車が止まる駅？",
    reactYes: "地下鉄が止まるんだね。メモメモ",
    reactNo: "地下鉄は止まらないんだね",
    p: (s) => (subway(s) ? 0.97 : 0.06),
  },
  {
    id: "skyVisible", category: "station", hard: true, group: "structure", groupLimit: 3, noise: 0.1,
    text: "ホームから空が見える？",
    reactYes: "空が見えるホームかあ。地上か高架だね",
    reactNo: "空が見えない…地下のホームだね",
    p: (s) => cl(sig(2.2 - 4.2 * subway(s) - 1.1 * s.central), 0.04, 0.96),
  },
  {
    id: "transferWalk", category: "station", hard: true,
    text: "乗り換えで、別のホームまで歩いて移動することがある？",
    reactYes: "乗り換えでホームを移動するんだね",
    reactNo: "乗り換えの移動はないんだね",
    p: (s) => (s.lines >= 2 ? 0.9 : 0.12),
  },
  {
    id: "groundLevel", category: "station", hard: true, group: "structure", groupLimit: 3, noise: 0.11,
    text: "ホームは地上と同じくらいの高さにある？",
    reactYes: "地上のホームかあ",
    reactNo: "地上じゃないんだね。高架か地下だ",
    p: (s) => cl(sig(1.5 - 3.4 * subway(s) - 1.9 * s.central - 1.2 * s.metroScore * priv(s) + 0.7 * jr(s) * (1 - s.urban)), 0.04, 0.95),
  },

  // ---- 都会の似た駅同士を分ける手がかり ----
  // Hundreds of private-railway stations around a metropolis look alike
  // on scenery alone; what separates them is operator mix, walkable
  // neighbouring stations, station density, elevation, and the scale
  // of the station-front commerce and bus network.
  {
    id: "privateOnly", hard: true, category: "station", group: "operator", groupLimit: 3,
    text: "止まるのは私鉄だけで、JRも地下鉄も止まらない？",
    reactYes: "私鉄だけの駅かあ。メモメモ",
    reactNo: "JRか地下鉄も止まるんだね",
    p: (s) => (s.flags === 16 || s.flags === 24 ? 0.88 : 0.07),
  },
  {
    id: "jrWalk", category: "station", noise: 0.1,
    text: "JRの駅まで、歩いて行ける距離にある？",
    reactYes: "JRの駅が歩ける距離かあ",
    reactNo: "JRの駅は歩いては行けないんだね",
    p: (s) => cl(sig((1.1 - s.jrKm) / 0.5), 0.04, 0.94),
  },
  {
    id: "subwayWalk", category: "station", noise: 0.1,
    text: "地下鉄の駅まで、歩いて行ける距離にある？",
    reactYes: "地下鉄の駅が歩ける距離かあ",
    reactNo: "地下鉄の駅は歩いては行けないんだね",
    p: (s) => cl(sig((1.1 - s.subwayKm) / 0.5), 0.04, 0.94),
  },
  {
    id: "densVeryHigh", category: "station", group: "dens", groupLimit: 2, noise: 0.1,
    text: "歩いて行ける範囲に、別の駅が3つ以上ある？",
    reactYes: "駅が密集してる場所だね。都会の密度だ",
    reactNo: "近くの駅はそんなに多くないんだね",
    p: (s) => cl(sig((s.dens3 - 9) / 3)),
  },
  {
    id: "spacingWalk10", category: "station", group: "spacing", groupLimit: 4, noise: 0.1,
    text: "隣の駅まで、歩いて10分くらいで行ける？",
    reactYes: "隣駅まで歩けるんだね。駅間が短い",
    reactNo: "隣駅までは歩くと遠いんだね",
    p: (s) => cl(sig((0.85 - s.spacing) / 0.3)),
  },
  {
    id: "spacing2min", category: "station", group: "spacing", groupLimit: 4, noise: 0.1,
    text: "隣の駅まで、電車で2分以上乗る？",
    reactYes: "隣駅までけっこう乗るんだね",
    reactNo: "隣駅はすぐなんだね",
    p: (s) => cl(sig((s.spacing - 1.25) / 0.35)),
  },
  {
    id: "elevHigh", category: "scenery", noise: 0.16,
    text: "駅はまわりより高い場所にあって、見晴らしがいい？",
    reactYes: "高い場所の駅かあ。景色がよさそう",
    reactNo: "見晴らしのいい高台ではないんだね",
    p: (s) => cl(sig((s.elev - 32) / 14 + s.relief / 320)),
  },
  {
    id: "busMany", category: "life", group: "bus", groupLimit: 1, noise: 0.17,
    text: "駅前からバスの行き先がたくさんあって、乗り場がいくつもある？",
    reactYes: "バスの乗り場が多い駅前かあ。交通の結節点だね",
    reactNo: "バスの乗り場は少なめなんだね",
    p: (s) => cl(sig(-2.7 + 2.1 * s.scale + 1.9 * s.suburb + 1.5 * s.urban + 0.3 * s.lines), 0.03, 0.92),
  },
  {
    id: "bigCommerce", category: "landmark", group: "mall", groupLimit: 2, noise: 0.17,
    text: "駅前に大きな商業施設（ショッピングセンターや百貨店）がある？",
    reactYes: "駅前に大きな商業施設かあ。賑わう駅前だね",
    reactNo: "大きな商業施設はないんだね",
    p: (s) => cl(sig(-3.3 + 2.3 * s.scale + 2.2 * s.urban + 1.1 * s.suburb + 0.35 * s.lines), 0.03, 0.9),
  },
  {
    id: "throughCenter", category: "travel", group: "through", groupLimit: 1, noise: 0.15,
    text: "電車はそのまま地下鉄に直通して、都心の地下を走る？",
    reactYes: "地下鉄直通で都心へ…！大都市の足だね",
    reactNo: "地下鉄直通はないんだね",
    p: (s) => cl(sig(-3.2 + 2.6 * s.metroScore + 1.6 * priv(s) + 2.2 * subway(s)), 0.02, 0.9),
  },
  {
    id: "lastTrainLate", category: "travel", group: "lastTrain", groupLimit: 1, noise: 0.14,
    text: "終電は0時を過ぎてる？",
    reactYes: "終電が遅いんだね。夜の街の足だ",
    reactNo: "終電は0時前に終わるんだね",
    p: (s) => cl(sig(-2.3 + 3.5 * s.metroScore + 1.4 * s.urban), 0.03, 0.92),
  },
  {
    id: "platforms2", category: "station", group: "facility", groupLimit: 6, noise: 0.14,
    text: "ホームは2面以上ある？",
    reactYes: "ホームが複数あるんだね",
    reactNo: "ホームは1面だけなんだね",
    p: (s) => cl(sig(-2.3 + 1.1 * s.lines + 1.8 * s.scale + 1.2 * s.urban), 0.04, 0.93),
  },

  // ---- 時間のしきい値で位置を三角測量する ----
  // Travel-time thresholds to the metropolis / the sea / a shinkansen
  // station are things the player knows and cut the map in rings;
  // combined with direction questions they triangulate a suburb.
  {
    id: "city15", category: "travel", group: "cityTime", groupLimit: 3, noise: 0.12,
    text: "大都市の中心まで、電車で15分以内で行ける？",
    reactYes: "都心がすぐそこだね",
    reactNo: "15分では着かないんだね",
    p: (s) => cl(sig((15 - (6 + s.bigCityKm * 1.9)) / 7), 0.03, 0.95),
  },
  {
    id: "city45", category: "travel", group: "cityTime", groupLimit: 3, noise: 0.12,
    text: "大都市の中心まで、電車で45分以内で行ける？",
    reactYes: "都心まで45分以内かあ。通勤圏だね",
    reactNo: "都心までは45分以上かかるんだね",
    p: (s) => cl(sig((45 - (6 + s.bigCityKm * 1.9)) / 9), 0.03, 0.96),
  },
  {
    id: "city90", category: "travel", group: "cityTime", groupLimit: 3, noise: 0.12,
    text: "大都市の中心まで、電車で90分以内で行ける？",
    reactYes: "90分以内で都心かあ",
    reactNo: "都心までは90分以上かかるんだね",
    p: (s) => cl(sig((90 - (6 + s.bigCityKm * 1.9)) / 12), 0.03, 0.96),
  },
  {
    id: "coastTrain30", category: "travel", group: "seaTime", groupLimit: 2, noise: 0.13,
    text: "海まで、電車で30分以内で行ける？",
    reactYes: "海が近いんだね。潮の香りがしそう",
    reactNo: "海までは30分以上かかるんだね",
    p: (s) => cl(sig((30 - (6 + s.coastKm * (s.urban > 0.7 ? 2.6 : 2.0))) / 9), 0.03, 0.95),
  },
  {
    id: "coastTrain60", category: "travel", group: "seaTime", groupLimit: 2, noise: 0.13,
    text: "海まで、電車で1時間以内で行ける？",
    reactYes: "1時間以内で海かあ",
    reactNo: "海までは1時間以上かかるんだね",
    p: (s) => cl(sig((60 - (6 + s.coastKm * (s.urban > 0.7 ? 2.6 : 2.0))) / 11), 0.03, 0.96),
  },
  {
    id: "shink15", category: "travel", group: "shinkTime", groupLimit: 2, noise: 0.12,
    text: "新幹線の駅まで、15分以内で行ける？",
    reactYes: "新幹線の駅が近いんだね",
    reactNo: "15分では着かないんだね",
    p: (s) => cl(sig((15 - (5 + s.shinkKm * 2.2)) / 6), 0.03, 0.95),
  },
  {
    id: "densMap", category: "station", group: "dens", groupLimit: 2, noise: 0.11,
    text: "まわりに駅がたくさんあって、路線図がごちゃごちゃしてる場所？",
    reactYes: "駅と路線が入り組んでる場所だね",
    reactNo: "路線図はすっきりしてるんだね",
    p: (s) => cl(sig((Math.log(1 + s.dens10) - 4.6) / 0.5)),
  },
  // ---- 都市部の似た駅を分ける観察可能な特徴 ----
  // Added to separate urban look-alikes: gate/exit counts, platform
  // fences and full-height screens, per-station melodies, train
  // liveries, level crossings right by the station, arcades and
  // under-viaduct shops. p models are probabilities from operator
  // type / scale / urban-ness, never asserted facts, and noise is
  // set so one answer nudges rather than crushes.
  {
    id: "gates3", hard: true, category: "station", group: "gates", groupLimit: 2, noise: 0.12,
    text: "改札口が3つ以上ある？",
    reactYes: "改札が3つ以上…！大きな駅だね",
    reactNo: "改札はそこまで多くないんだね",
    p: (s) => cl(sig(-3.4 + 2.6 * s.scale + 2.4 * s.central + 0.5 * s.lines), 0.02, 0.94),
  },
  {
    id: "exitOne", category: "station", group: "gates", groupLimit: 2, noise: 0.13,
    text: "駅の出口は1つだけ？",
    reactYes: "出口が1つだけの、小さな駅だね",
    reactNo: "出口はいくつかあるんだね",
    p: (s) => cl(sig(1.9 - 2.8 * s.scale - 2.2 * s.urban - 0.4 * s.lines), 0.03, 0.93),
  },
  {
    id: "platformFence", category: "station", group: "platformDoorKind", groupLimit: 2, noise: 0.13,
    text: "ホームに、柵みたいなホームドア（腰くらいの高さ）がある？",
    reactYes: "柵タイプのホームドアかあ",
    reactNo: "柵タイプではないんだね",
    p: (s) => cl(sig(-2.9 + 2.2 * subway(s) + 1.9 * s.central + 1.5 * s.metroScore + 0.7 * priv(s)), 0.02, 0.92),
  },
  {
    id: "platformScreen", category: "station", group: "platformDoorKind", groupLimit: 2, noise: 0.12,
    text: "ホームが、天井まで届く壁やガラスで仕切られてる？",
    reactYes: "フルスクリーンのホームかあ。地下鉄っぽいね",
    reactNo: "壁で仕切られてはいないんだね",
    p: (s) => cl(sig(-3.8 + 3.6 * subway(s) + 1.6 * s.central), 0.01, 0.9),
  },
  {
    id: "melodyUnique", category: "sense", group: "sound", groupLimit: 2, noise: 0.16,
    text: "発車メロディが、駅ごとに違う曲な気がする？",
    reactYes: "駅ごとのメロディ…耳で駅が分かるやつだね",
    reactNo: "メロディは同じか、ないんだね",
    p: (s) => cl(sig(-2.6 + 2.4 * s.metroScore + 1.2 * priv(s) + 0.9 * jr(s) * s.urban), 0.02, 0.9),
  },
  {
    id: "trainStripe", category: "train", group: "bodyColor", groupLimit: 2, noise: 0.15,
    text: "電車の側面に、色のはっきりした帯が入ってる？",
    reactYes: "色の帯が目印の電車かあ",
    reactNo: "帯は目立たないんだね",
    p: (s) => cl(sig(-0.9 + 1.6 * priv(s) + 1.3 * subway(s) + 1.1 * s.metroScore - 0.8 * jr(s) * (1 - s.urban)), 0.04, 0.92),
  },
  {
    id: "trainWrap", category: "train", noise: 0.17,
    text: "広告で全面ラッピングされた電車、たまに見る？",
    reactYes: "ラッピング電車かあ。目立つよね",
    reactNo: "ラッピングは見ないんだね",
    p: (s) => cl(sig(-2.4 + 1.8 * priv(s) + 1.6 * s.metroScore + 0.8 * s.urban), 0.02, 0.88),
  },
  {
    id: "crossingByStation", category: "station", noise: 0.13,
    text: "駅のすぐそばに踏切がある？",
    reactYes: "駅のそばに踏切…！地上駅だね",
    reactNo: "駅のそばに踏切はないんだね",
    p: (s) => cl(sig(0.4 - 2.8 * subway(s) - 1.9 * s.central + 0.9 * s.suburb + 0.5 * priv(s) - 0.5 * s.scale), 0.03, 0.92),
  },
  {
    id: "arcade", category: "life", noise: 0.16,
    text: "駅前に、屋根のあるアーケード商店街がある？",
    reactYes: "アーケード商店街かあ。雨の日も安心だね",
    reactNo: "アーケードはないんだね",
    p: (s) => cl(sig(-3.0 + 2.8 * s.urban + 1.6 * s.scale - 0.8 * s.central), 0.02, 0.9),
  },
  {
    id: "underViaductShops", category: "life", noise: 0.16,
    text: "高架の下に、飲食店やお店が並んでる？",
    reactYes: "高架下のお店…いい匂いがしそう",
    reactNo: "高架下にお店はないんだね",
    p: (s) => cl(sig(-3.2 + 2.2 * s.central + 1.8 * s.metroScore + 0.9 * priv(s) - 1.4 * subway(s)), 0.02, 0.9),
  },
  {
    id: "shopInsideGate", category: "station", group: "facility", groupLimit: 6, noise: 0.14,
    text: "改札の中に、コンビニや売店がある？",
    reactYes: "改札内のお店、便利だよね",
    reactNo: "改札内にお店はないんだね",
    p: (s) => cl(sig(-2.8 + 2.4 * s.scale + 2.0 * s.central + 1.0 * s.metroScore), 0.02, 0.93),
  },
  {
    id: "samePlatformTransfer", category: "station", noise: 0.14,
    text: "同じホームで、反対側の電車に乗り換えできる？",
    reactYes: "対面乗り換えかあ。便利な作りだね",
    reactNo: "対面乗り換えはないんだね",
    p: (s) => cl(sig(-2.9 + 1.5 * (s.lines >= 2 ? 1 : 0) + 1.7 * s.metroScore + 0.9 * priv(s)), 0.02, 0.9),
  },
  {
    id: "queueMarks", category: "station", noise: 0.14,
    text: "ホームの床に、乗車位置の列の表示（足跡や番号）がある？",
    reactYes: "整列乗車の表示がある駅かあ",
    reactNo: "列の表示はないんだね",
    p: (s) => cl(sig(-2.5 + 2.6 * s.metroScore + 1.5 * s.central + 0.8 * s.scale), 0.02, 0.93),
  },
  {
    id: "expressPassBy", category: "train", group: "expressPass", groupLimit: 2, noise: 0.15,
    text: "急行や特急が、止まらずに通過していくのをよく見る？",
    reactYes: "通過する急行…！各駅停車の駅だね",
    reactNo: "急行の通過は見ないんだね",
    p: (s) => cl(sig(-2.6 + 2.2 * s.metroScore + 1.2 * priv(s) + 0.8 * s.suburb - 1.0 * s.scale), 0.02, 0.9),
  },
];

export const QUESTION_BY_ID = new Map(QUESTIONS.map((q) => [q.id, q]));
