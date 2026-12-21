// Regional landmarks for the mid/late game: once the candidates have
// narrowed to roughly one area, the cat asks how long it takes to reach
// a landmark of that area ("東京タワーまで電車で30分以内？"). The answer
// is a yes/no threshold, and each station's model probability comes from
// its straight-line distance to the landmark converted to a rough
// door-to-door travel time. Coordinates are approximate (the landmark's
// neighbourhood); the estimate only needs to be monotonic in distance.

import { distKm, type Station } from "./stations";

export interface Landmark {
  id: string;
  name: string;
  lat: number;
  lon: number;
  /** How the player would plausibly get there, for the question wording. */
  access: "電車" | "電車やバス";
}

const train = (id: string, name: string, lat: number, lon: number): Landmark => ({
  id, name, lat, lon, access: "電車",
});
const bus = (id: string, name: string, lat: number, lon: number): Landmark => ({
  id, name, lat, lon, access: "電車やバス",
});

export const LANDMARKS: Landmark[] = [
  // 北海道
  train("sapporo-clock", "札幌の時計台", 43.062, 141.354),
  train("otaru-canal", "小樽運河", 43.199, 141.003),
  bus("asahiyama-zoo", "旭山動物園", 43.768, 142.48),
  train("goryokaku", "五稜郭", 41.797, 140.757),
  bus("kushiro-marsh", "釧路湿原", 43.05, 144.4),
  bus("lake-toya", "洞爺湖", 42.6, 140.85),
  train("obihiro", "帯広駅前", 42.918, 143.204),
  // 東北
  train("sendai-castle", "仙台城跡", 38.252, 140.856),
  train("matsushima", "松島", 38.37, 141.06),
  train("aomori-nebuta", "青森のねぶたの家", 40.829, 140.735),
  train("akita-kanto", "秋田の竿燈まつりの会場", 39.72, 140.1),
  train("morioka-castle", "盛岡城跡公園", 39.7, 141.15),
  bus("zao", "蔵王の温泉街", 38.166, 140.395),
  train("aizuwakamatsu-castle", "会津若松城", 37.488, 139.93),
  train("yamagata-castle", "山形城跡", 38.255, 140.33),
  bus("lake-inawashiro", "猪苗代湖", 37.47, 140.1),
  // 関東
  train("tokyo-tower", "東京タワー", 35.659, 139.745),
  train("skytree", "東京スカイツリー", 35.71, 139.81),
  train("sensoji", "浅草寺", 35.715, 139.797),
  train("haneda", "羽田空港", 35.549, 139.78),
  train("narita", "成田空港", 35.772, 140.393),
  train("disney", "東京ディズニーランド", 35.632, 139.88),
  train("landmark-tower", "横浜ランドマークタワー", 35.455, 139.632),
  train("kamakura-buddha", "鎌倉の大仏", 35.317, 139.536),
  bus("nikko", "日光東照宮", 36.758, 139.599),
  bus("kusatsu-onsen", "草津温泉", 36.622, 138.597),
  bus("mt-tsukuba", "筑波山", 36.225, 140.107),
  train("utsunomiya-gyoza", "宇都宮の餃子通り", 36.562, 139.885),
  train("maebashi", "前橋駅前", 36.383, 139.072),
  train("mito-kairakuen", "偕楽園", 36.375, 140.454),
  train("chiba-port-tower", "千葉ポートタワー", 35.6, 140.106),
  train("saitama-super-arena", "さいたまスーパーアリーナ", 35.895, 139.63),
  // 中部
  train("nagoya-castle", "名古屋城", 35.185, 136.9),
  train("atsuta", "熱田神宮", 35.127, 136.908),
  train("kenrokuen", "兼六園", 36.562, 136.662),
  train("matsumoto-castle", "松本城", 36.239, 137.969),
  train("zenkoji", "善光寺", 36.661, 138.188),
  bus("shirakawago", "白川郷", 36.257, 136.906),
  train("takayama", "高山陣屋", 36.14, 137.255),
  train("ise-jingu", "伊勢神宮", 34.455, 136.726),
  train("hamamatsu-castle", "浜松城", 34.711, 137.725),
  train("shizuoka-sengen", "静岡浅間神社", 34.982, 138.383),
  bus("fuji-fifth", "富士山の五合目", 35.395, 138.733),
  train("toyama-castle", "富山城", 36.694, 137.211),
  train("fukui-castle", "福井城跡", 36.065, 136.222),
  train("gifu-castle", "岐阜城", 35.434, 136.782),
  // 近畿
  train("osaka-castle", "大阪城", 34.687, 135.526),
  train("tsutenkaku", "通天閣", 34.652, 135.506),
  train("kyoto-tower", "京都タワー", 34.987, 135.759),
  bus("kiyomizu", "清水寺", 34.995, 135.785),
  train("nara-park", "奈良公園", 34.685, 135.843),
  train("kobe-port-tower", "神戸ポートタワー", 34.682, 135.186),
  train("himeji-castle", "姫路城", 34.839, 134.694),
  train("kansai-airport", "関西国際空港", 34.435, 135.244),
  train("lake-biwa-otsu", "大津港（琵琶湖）", 35.009, 135.865),
  train("wakayama-castle", "和歌山城", 34.228, 135.171),
  bus("koyasan", "高野山", 34.213, 135.584),
  // 中国
  train("hiroshima-dome", "原爆ドーム", 34.395, 132.454),
  bus("itsukushima", "宮島の厳島神社", 34.296, 132.32),
  train("okayama-korakuen", "岡山後楽園", 34.665, 133.936),
  bus("tottori-dunes", "鳥取砂丘", 35.54, 134.229),
  bus("izumo-taisha", "出雲大社", 35.402, 132.685),
  train("matsue-castle", "松江城", 35.475, 133.051),
  train("shimonoseki-karato", "唐戸市場", 33.957, 130.945),
  // 四国
  train("matsuyama-castle", "松山城", 33.845, 132.765),
  train("dogo-onsen", "道後温泉", 33.852, 132.786),
  train("kochi-castle", "高知城", 33.561, 133.531),
  bus("katsurahama", "桂浜", 33.497, 133.573),
  train("ritsurin", "栗林公園", 34.33, 134.044),
  train("kotohiragu", "金刀比羅宮", 34.184, 133.81),
  train("tokushima-awaodori", "阿波おどり会館", 34.07, 134.55),
  // 九州・沖縄
  train("fukuoka-tower", "福岡タワー", 33.593, 130.351),
  train("dazaifu", "太宰府天満宮", 33.521, 130.535),
  train("kumamoto-castle", "熊本城", 32.806, 130.706),
  bus("mt-aso", "阿蘇山", 32.884, 131.104),
  train("nagasaki-peace", "長崎平和公園", 32.776, 129.863),
  train("huis-ten-bosch", "ハウステンボス", 33.086, 129.789),
  bus("sakurajima", "桜島", 31.593, 130.657),
  train("aoshima", "青島", 31.804, 131.475),
  train("beppu-onsen", "別府温泉", 33.28, 131.491),
  train("saga-castle", "佐賀城跡", 33.245, 130.302),
  train("shuri-castle", "首里城", 26.217, 127.719),
  bus("churaumi", "美ら海水族館", 26.694, 127.878),
  train("naha-airport", "那覇空港", 26.196, 127.646),
  // 地方の密度を上げる追加分（県庁所在地・地方中核都市の目印）
  train("asahikawa-station", "旭川駅前", 43.763, 142.359),
  train("kitami-station", "北見駅前", 43.807, 143.894),
  bus("muroran-port", "室蘭港", 42.35, 140.97),
  train("hirosaki-castle", "弘前城", 40.607, 140.464),
  train("hachinohe-port", "八戸港", 40.537, 141.51),
  train("fukushima-station", "福島駅前", 37.76, 140.474),
  train("koriyama-station", "郡山駅前", 37.398, 140.388),
  train("iwaki-station", "いわき駅前", 37.05, 140.892),
  train("takasaki-station", "高崎駅前", 36.322, 139.013),
  train("kawagoe-kurazukuri", "川越の蔵造りの町並み", 35.924, 139.483),
  train("yokosuka-port", "横須賀港", 35.283, 139.668),
  train("odawara-castle", "小田原城", 35.251, 139.155),
  train("kofu-station", "甲府駅前", 35.667, 138.568),
  train("niigata-station", "新潟駅前", 37.912, 139.062),
  train("nagaoka-station", "長岡駅前", 37.447, 138.853),
  train("tsu-station", "津駅前", 34.735, 136.511),
  train("yokkaichi-station", "四日市駅前", 34.965, 136.625),
  train("hikone-castle", "彦根城", 35.276, 136.252),
  train("yamaguchi-station", "山口駅前", 34.178, 131.474),
  train("kokura-castle", "小倉城", 33.884, 130.874),
  train("kurume-station", "久留米駅前", 33.32, 130.509),
  train("oita-station", "大分駅前", 33.233, 131.609),
  train("miyazaki-station", "宮崎駅前", 31.916, 131.424),
  train("kagoshima-chuo", "鹿児島中央駅前", 31.584, 130.541),
  train("wakkanai-station", "稚内駅前", 45.417, 141.673),
  bus("shiretoko", "知床のウトロ", 44.07, 144.99),
  train("shimonoseki-station", "下関駅前", 33.95, 130.922),
  bus("tottori-station", "鳥取駅前", 35.494, 134.237),
  train("yonago-station", "米子駅前", 35.43, 133.339),
  train("fukuyama-castle", "福山城", 34.487, 133.362),
  train("kure-port", "呉港", 34.242, 132.562),
  train("imabari-castle", "今治城", 34.063, 132.997),
  train("ube-station", "宇部新川駅前", 33.949, 131.244),
  bus("karatsu-castle", "唐津城", 33.454, 129.979),
];

/**
 * Rough door-to-door minutes from a station to a landmark: a fixed
 * access/wait allowance plus an effective speed over straight-line
 * distance. Deliberately coarse — the question model wraps it in a
 * wide sigmoid so a "30分以内" answer never crushes the true station.
 */
export function landmarkMinutes(lm: Landmark, s: Station): number {
  // Real door-to-door time runs well above straight-line distance,
  // especially in a metropolis where the route detours through
  // terminals and transfers: ~2.6 min/km there, ~2.0 elsewhere.
  const perKm = s.urban > 0.7 ? 2.6 : 2.0;
  return 6 + distKm(s.lat, s.lon, lm.lat, lm.lon) * perKm;
}
