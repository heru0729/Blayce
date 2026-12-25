// blayce-if-world: IF世界シミュレーターのチャット指示を Workers AI で解釈する。
// 無料枠運用: Workers AI 無料枠は 10,000 Neurons/日（00:00 UTC リセット）。
// モデル @cf/zai-org/glm-4.7-flash は入力 5,500 / 出力 36,400 Neurons per 1M tokens。
// 1指示あたり入力≒2,100tok（状態サマリー圧縮済み）・出力は典型約280tok
// （上限500tok）で典型約22 Neurons。全体上限400回/日で約8,800 Neurons
// < 無料枠10,000。万一全件上限まで出ても無料枠で止まるだけで課金されず
// エラーになるだけ（Workers Free）。カウンタは D1 に日次集計のみ保存し、
// IPはハッシュ化した日次カウントだけを持つ（生IPは保存しない）。
const MODEL = "@cf/zai-org/glm-4.7-flash";
const DAILY_LIMIT = 400; // AI指示+AI年代記の合計（全体）
const PER_IP_LIMIT = 60;
const RANKING_DAILY_LIMIT = 2000; // ランキング登録の全体上限/日
const RANKING_PER_IP_LIMIT = 20;
const RANKING_KEEP = 500; // 保存する上位件数
const RECENT_KEEP = 100; // 「最近の世界」に保存する新着件数
const ALLOWED_ORIGINS = new Set(["https://blayce.f5.si"]);

const SYSTEM_PROMPT = `あなたは世界シミュレーションゲームの進行役です。プレイヤーの指示（IFの出来事）を解釈し、世界の状態への変更をJSONだけで返してください。説明文やコードブロックは不要です。

出力JSON形式:
{
  "reply": "何が起きたかを日本語で2文・120字以内、ニュース風に",
  "effects": [{"targetType":"country|company|person|city","targetId":"既存のid","field":"数値フィールド名","delta":数値}],
  "railways": [{"a":"駅ノードid（国idまたは市id）","b":"駅ノードid","name":"路線名","type":"normal|highspeed|maglev"}],
  "relations": [{"a":"国id","b":"国id","type":"ally|rival|war"}],
  "events": ["ニュース見出し風の出来事（最大2件）"],
  "addCompany": {"name":"会社名","sector":"業種","country":"国id","cap":時価総額兆ドル,"innovation":0-120} または null,
  "addPerson": {"name":"名前","role":"役職","country":"国id","age":年齢,"influence":0-120,"wealth":資産億ドル} または null
}

フィールド: country=pop(百万人)/gdp(兆ドル)/military/tech/happy/stability(0-120程度), company=cap(兆ドル)/innovation/mood, person=age/influence/wealth。
countriesは配列形式 [id,名前,gdp,military,tech,happy,stability] で50か国分ある。targetIdにはidを使うこと。
deltaは現実的な大きさにすること（GDPの増減は現在値の±30%以内、指標は±20以内）。
指示に登場する国・会社・人物を中心に、波及効果も含めて3〜6件のeffectsを付けること。JSON全体が長くならないよう簡潔にすること。
同盟・対立・開戦・和平など国同士の関係変化は、replyに書くだけでなく必ずrelationsに入れること（ally=同盟、rival=対立、war=開戦）。
addCompany/addPersonは指示で新しい会社・人物が必要なときだけ入れ、それ以外はnullにすること。
鉄道建設の指示（「○○と△△を鉄道/新幹線/リニアで結んで」等）では、railwaysに区間を入れること（a/bは状態のcountries/citiesのid）。それ以外はrailwaysは空配列。
状態にscopeがある場合、その国の県・州単位モードで、countriesは区画、citiesは主要都市を表す。
実在の人物への名誉毀損的な内容は避け、ゲームとして楽しい展開にすること。`;

function corsHeaders(origin) {
  return {
    "Access-Control-Allow-Origin": origin,
    "Access-Control-Allow-Methods": "POST, GET, OPTIONS",
    "Access-Control-Allow-Headers": "Content-Type",
    "Content-Type": "application/json; charset=utf-8",
  };
}
function json(body, status, origin) {
  return new Response(JSON.stringify(body), { status, headers: corsHeaders(origin) });
}
async function sha256Hex(text) {
  const buf = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(text));
  return [...new Uint8Array(buf)].map((b) => b.toString(16).padStart(2, "0")).join("");
}

// === AI応答パース（self-testが抽出して検証する） ===
// コードフェンス付き・前置き文付き・出力上限で途切れたJSONでも、
// 生JSONを画面に出さず reply と取れた分の effects を救出する。
function unescapeJsonString(s) {
  try { return JSON.parse('"' + s.replace(/\\$/, "") + '"'); }
  catch {
    return s.replace(/\\n/g, "\n").replace(/\\"/g, '"').replace(/\\\\/g, "\\");
  }
}
function extractReplyString(text) {
  const m = text.match(/"reply"\s*:\s*"((?:\\.|[^"\\])*)"/);
  if (m) return unescapeJsonString(m[1]);
  // reply文字列の途中で切れている場合も、読める分だけ取る
  const t = text.match(/"reply"\s*:\s*"((?:\\.|[^"\\])*)$/);
  if (t && t[1]) return unescapeJsonString(t[1]);
  return null;
}
function repairParseJson(text) {
  const start = text.indexOf("{");
  if (start < 0) return null;
  const s = text.slice(start);
  try { return JSON.parse(s); } catch { /* 修復へ */ }
  const lastClose = s.lastIndexOf("}");
  if (lastClose > 0) {
    try { return JSON.parse(s.slice(0, lastClose + 1)); } catch { /* 修復へ */ }
  }
  // 文字列の外で } / ] が閉じた位置を候補にし、長い順に閉じ括弧を補って試す。
  // 途切れた末尾の不完全な要素は候補より後ろにあるので自然に切り捨てられる。
  const snapshots = [];
  const stack = [];
  let inStr = false, esc = false;
  for (let i = 0; i < s.length; i++) {
    const ch = s[i];
    if (inStr) {
      if (esc) esc = false;
      else if (ch === "\\") esc = true;
      else if (ch === '"') inStr = false;
      continue;
    }
    if (ch === '"') inStr = true;
    else if (ch === "{" || ch === "[") stack.push(ch);
    else if (ch === "}" || ch === "]") {
      const open = stack.pop();
      if ((ch === "}" && open !== "{") || (ch === "]" && open !== "[")) break;
      snapshots.push({ end: i + 1, stack: [...stack] });
      if (stack.length === 0) break;
    }
  }
  for (let k = snapshots.length - 1; k >= 0; k--) {
    const snap = snapshots[k];
    const closers = snap.stack.slice().reverse().map((c) => (c === "{" ? "}" : "]")).join("");
    try {
      const parsed = JSON.parse(s.slice(0, snap.end) + closers);
      if (parsed && typeof parsed === "object") return parsed;
    } catch { /* 次の候補へ */ }
  }
  return null;
}
function sanitizeReplyText(value) {
  let text = String(value || "").replace(/```(?:json)?/gi, "").trim();
  if (!text) return null;
  // reply自体がJSON文字列になっている場合は中身のreplyだけ取り出す
  if (text.startsWith("{") || text.includes('"reply"') || text.includes('"effects"')) {
    const inner = extractReplyString(text);
    text = inner ? inner.trim() : "";
    if (!text || text.startsWith("{")) return null;
  }
  return text.slice(0, 500);
}
function parseAiResponse(raw) {
  const fallback = {
    reply: "世界がざわついている。", effects: [], relations: [], railways: [], events: [],
    addCompany: null, addPerson: null,
  };
  if (raw && typeof raw === "object") {
    return normalizeAiResult(raw, fallback);
  }
  const text = String(raw || "").replace(/```(?:json)?/gi, "").trim();
  if (!text) return fallback;
  const parsed = repairParseJson(text);
  if (parsed) return normalizeAiResult(parsed, fallback, text);
  // JSONとして読めなくても reply 文字列だけは救出する。生JSONは返さない。
  const reply = sanitizeReplyText(extractReplyString(text) || "");
  if (reply) return { ...fallback, reply };
  // JSONらしくない素の文章なら、そのまま返答として使う
  if (!text.startsWith("{") && !text.includes('"effects"')) {
    return { ...fallback, reply: text.slice(0, 300) };
  }
  return fallback;
}
function normalizeAiResult(parsed, fallback, rawText) {
  const reply = sanitizeReplyText(parsed.reply) ||
    sanitizeReplyText(rawText ? extractReplyString(rawText) || "" : "") ||
    fallback.reply;
  const effects = (Array.isArray(parsed.effects) ? parsed.effects : [])
    .filter((e) => e && typeof e === "object" &&
      ["country", "company", "person", "city"].includes(e.targetType) &&
      typeof e.targetId === "string" && typeof e.field === "string" &&
      typeof e.delta === "number" && isFinite(e.delta))
    .slice(0, 12);
  const relations = (Array.isArray(parsed.relations) ? parsed.relations : [])
    .filter((r) => r && typeof r.a === "string" && typeof r.b === "string" &&
      ["ally", "rival", "war"].includes(r.type))
    .slice(0, 6);
  const railways = (Array.isArray(parsed.railways) ? parsed.railways : [])
    .filter((r) => r && typeof r.a === "string" && typeof r.b === "string" && r.a !== r.b)
    .map((r) => ({ a: r.a.slice(0, 60), b: r.b.slice(0, 60),
      name: typeof r.name === "string" ? r.name.slice(0, 40) : undefined,
      type: ["normal", "highspeed", "maglev"].includes(r.type) ? r.type : "normal" }))
    .slice(0, 3);
  const events = (Array.isArray(parsed.events) ? parsed.events : [])
    .filter((ev) => typeof ev === "string" && ev.trim())
    .map((ev) => ev.slice(0, 140)).slice(0, 5);
  return {
    reply,
    effects,
    relations,
    railways,
    events,
    addCompany: parsed.addCompany && typeof parsed.addCompany === "object" ? parsed.addCompany : null,
    addPerson: parsed.addPerson && typeof parsed.addPerson === "object" ? parsed.addPerson : null,
  };
}
// === AI応答パースここまで ===


const CHRONICLE_PROMPT = `あなたは世界シミュレーションゲームの年代記作家です。与えられた世界の状態と出来事から、指定された10年間の歴史を日本語で書いてください。
- 3〜5文、250字以内。年代記らしく格調高く、しかし読みやすく。
- 実在の人物への名誉毀損的な内容は避け、ゲームの世界の出来事として書く。
- JSONや見出しは不要。本文だけを返す。`;

async function checkAndCountUsage(env, day, ipHash, totalKey, totalLimit, ipLimit) {
  await env.DB.prepare(
    "CREATE TABLE IF NOT EXISTS usage (day TEXT NOT NULL, key TEXT NOT NULL, count INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (day, key))"
  ).run();
  const total = await env.DB.prepare("SELECT count FROM usage WHERE day=? AND key=?").bind(day, totalKey).first();
  if (total && total.count >= totalLimit) return "daily-limit";
  const mine = await env.DB.prepare("SELECT count FROM usage WHERE day=? AND key=?").bind(day, ipHash).first();
  if (mine && mine.count >= ipLimit) return "per-ip-limit";
  await env.DB.batch([
    env.DB.prepare("INSERT INTO usage(day,key,count) VALUES(?,?,1) ON CONFLICT(day,key) DO UPDATE SET count=count+1").bind(day, totalKey),
    env.DB.prepare("INSERT INTO usage(day,key,count) VALUES(?,?,1) ON CONFLICT(day,key) DO UPDATE SET count=count+1").bind(day, ipHash),
  ]);
  return null;
}

// === みんなのIF（テーマ集計・共有テキスト整形。self-testが抽出して検証する） ===
// チャット指示文そのものは保存しない。固定辞書に一致したテーマ名だけを
// 匿名で数え、「みんなのIF」の人気テーマとして表示する。
const THEME_KEYWORDS = [
  ["石油・資源", ["石油", "油田", "資源", "金鉱", "ダイヤ", "レアメタル"]],
  ["魔法・ファンタジー", ["魔法", "魔女", "ドラゴン", "エルフ", "勇者", "魔王"]],
  ["恐竜", ["恐竜"]],
  ["AI・ロボット", ["AI", "人工知能", "ロボット", "アンドロイド", "自我"]],
  ["宇宙", ["宇宙", "月面", "火星", "銀河", "ロケット", "移住"]],
  ["戦争・軍事", ["戦争", "開戦", "侵攻", "軍事", "核兵器", "軍隊"]],
  ["同盟・外交", ["同盟", "和平", "条約", "外交", "国境", "統合", "合併"]],
  ["動物", ["猫", "犬", "動物", "鳥", "魚", "ペット"]],
  ["海・島", ["海底", "海面", "海洋", "島国", "沈没", "浮島"]],
  ["気候・災害", ["気候", "温暖化", "隕石", "地震", "疫病", "ウイルス", "パンデミック", "洪水"]],
  ["寿命・健康", ["寿命", "不老", "病気", "医療", "健康", "老化"]],
  ["お金・経済", ["お金", "通貨", "経済", "株価", "起業", "会社", "景気"]],
  ["言語・文化", ["言語", "言葉", "文化", "宗教", "祭り", "音楽"]],
  ["技術・発明", ["発明", "技術", "インターネット", "テレパシー", "重力", "睡眠", "光合成", "飛行"]],
  ["日本", ["日本"]],
  ["アメリカ", ["アメリカ", "米国"]],
  ["中国", ["中国"]],
  ["ヨーロッパ", ["ヨーロッパ", "欧州", "イギリス", "フランス", "ドイツ"]],
];
function extractThemes(text) {
  const s = String(text || "");
  const upper = s.toUpperCase();
  const found = [];
  for (const [label, words] of THEME_KEYWORDS) {
    if (words.some((w) => (w === "AI" ? /(^|[^A-Z])AI([^A-Z]|$)/.test(upper) : s.includes(w)))) {
      found.push(label);
      if (found.length >= 3) break; // 1指示あたり最大3テーマ（D1書き込み上限対策）
    }
  }
  return found;
}
const NG_WORDS = ["死ね", "ちんこ", "まんこ", "セックス", "fuck", "shit", "porn"];
function cleanSharedText(value, maxLen) {
  let text = String(value || "").replace(/[<>&"']/g, " ").replace(/\s+/g, " ").trim();
  // URL・メールアドレス・長い数字列（電話番号等）は共有テキストに残さない
  text = text.replace(/https?:\/\/\S+/gi, " ").replace(/[\w.+-]+@[\w-]+(\.[\w-]+)+/g, " ")
    .replace(/\d[\d\- ]{7,}\d/g, " ").replace(/\s+/g, " ").trim();
  for (const ng of NG_WORDS) {
    text = text.split(ng).join("○○");
    text = text.split(ng.toUpperCase()).join("○○");
  }
  return text.slice(0, maxLen).trim();
}
function validateRanking(body) {
  const name = cleanSharedText(body.name || "名無し", 12) || "名無し";
  const score = Math.floor(Number(body.score));
  const years = Math.floor(Number(body.years));
  const divergence = Math.round(Number(body.divergence) * 10) / 10;
  const rank = ["S", "A", "B", "C", "D"].includes(body.rank) ? body.rank : "D";
  // 世界名は登録時に共有を選んだ場合だけ保存・表示する
  const share = body.share === true;
  const god = body.god === true ? 1 : 0; // 神モード使用マーク（公平性のため表示）
  const title = share ? cleanSharedText(body.title || "", 40) : "";
  if (!isFinite(score) || score < 0 || score > 60000) return null;
  if (!isFinite(years) || years < 0 || years > 600) return null;
  if (!isFinite(divergence) || divergence < 0 || divergence > 999) return null;
  // 年数に対してスコアが極端に大きいものは弾く（簡易的な不正対策）
  if (score > 4000 + years * 120) return null;
  return { name, score, years, divergence, rank, title, share, god };
}
// === みんなのIFここまで ===

async function ensureRankingTables(env) {
  await env.DB.batch([
    env.DB.prepare("CREATE TABLE IF NOT EXISTS ranking (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT, score INTEGER, rank TEXT, title TEXT, years INTEGER, divergence REAL, god INTEGER DEFAULT 0, created_at TEXT)"),
    env.DB.prepare("CREATE TABLE IF NOT EXISTS recent_worlds (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT, score INTEGER, rank TEXT, title TEXT, years INTEGER, divergence REAL, god INTEGER DEFAULT 0, created_at TEXT)"),
    env.DB.prepare("CREATE TABLE IF NOT EXISTS if_themes (theme TEXT PRIMARY KEY, count INTEGER NOT NULL DEFAULT 0, updated_at TEXT)"),
  ]);
}
async function ensureGodColumn(env) {
  // 既存テーブルへの後付けカラム（既にあればエラーになるので握りつぶす）
  for (const table of ["ranking", "recent_worlds"]) {
    try { await env.DB.prepare("ALTER TABLE " + table + " ADD COLUMN god INTEGER DEFAULT 0").run(); } catch (e) {}
  }
}
async function countThemes(env, instruction) {
  const themes = extractThemes(instruction);
  if (!themes.length) return;
  await ensureRankingTables(env);
  const now = new Date().toISOString();
  // 最大3件のupsert。AI指示は全体400回/日までなので書き込みは最大1,200行/日
  await env.DB.batch(themes.map((theme) => env.DB.prepare(
    "INSERT INTO if_themes(theme,count,updated_at) VALUES(?,1,?) ON CONFLICT(theme) DO UPDATE SET count=count+1, updated_at=excluded.updated_at"
  ).bind(theme, now)));
}

export default {
  async fetch(request, env) {
    const origin = request.headers.get("Origin") || "";
    const url = new URL(request.url);
    if (request.method === "OPTIONS") {
      if (!ALLOWED_ORIGINS.has(origin)) return new Response(null, { status: 403 });
      return new Response(null, { status: 204, headers: corsHeaders(origin) });
    }
    if (url.pathname === "/health") {
      return json({ ok: true, model: MODEL }, 200, ALLOWED_ORIGINS.has(origin) ? origin : "https://blayce.f5.si");
    }
    if (!["/instruct", "/chronicle", "/ranking"].includes(url.pathname)) {
      return json({ error: "not-found" }, 404, "https://blayce.f5.si");
    }
    if (!ALLOWED_ORIGINS.has(origin)) return json({ error: "forbidden-origin" }, 403, "https://blayce.f5.si");

    const day = new Date().toISOString().slice(0, 10);
    const ip = request.headers.get("CF-Connecting-IP") || "unknown";
    const ipHash = (await sha256Hex(day + ":" + ip)).slice(0, 24);

    if (url.pathname === "/ranking") {
      try {
        await ensureRankingTables(env);
        await ensureGodColumn(env);
        if (request.method === "GET") {
          const [rows, recent, themes, total] = await Promise.all([
            env.DB.prepare(
              "SELECT name, score, rank, title, years, divergence, god FROM ranking ORDER BY score DESC, id ASC LIMIT 50"
            ).all(),
            env.DB.prepare(
              "SELECT name, score, rank, title, years, divergence, god, created_at FROM recent_worlds ORDER BY id DESC LIMIT 20"
            ).all(),
            env.DB.prepare(
              "SELECT theme, count FROM if_themes ORDER BY count DESC, theme ASC LIMIT 12"
            ).all(),
            env.DB.prepare(
              "SELECT (SELECT COUNT(*) FROM ranking) AS ranking_count, (SELECT COALESCE(SUM(count),0) FROM if_themes) AS theme_total"
            ).first(),
          ]);
          return json({
            ranking: rows.results || [],
            recent: recent.results || [],
            themes: themes.results || [],
            rankingCount: total ? total.ranking_count : 0,
            themeTotal: total ? total.theme_total : 0,
          }, 200, origin);
        }
        if (request.method !== "POST") return json({ error: "method" }, 405, origin);
        let rbody;
        try { rbody = await request.json(); } catch { return json({ error: "bad-json" }, 400, origin); }
        const entry = validateRanking(rbody || {});
        if (!entry) return json({ error: "invalid-entry" }, 400, origin);
        const limitError = await checkAndCountUsage(env, day, "rank:" + ipHash, "rank-total", RANKING_DAILY_LIMIT, RANKING_PER_IP_LIMIT);
        if (limitError) return json({ error: limitError }, 429, origin);
        const now = new Date().toISOString();
        await env.DB.prepare(
          "INSERT INTO ranking(name,score,rank,title,years,divergence,god,created_at) VALUES(?,?,?,?,?,?,?,?)"
        ).bind(entry.name, entry.score, entry.rank, entry.title, entry.years, entry.divergence, entry.god, now).run();
        // 上位500件だけ残す（D1無料枠の容量対策）
        await env.DB.prepare(
          "DELETE FROM ranking WHERE id NOT IN (SELECT id FROM ranking ORDER BY score DESC, id ASC LIMIT ?)"
        ).bind(RANKING_KEEP).run();
        // 共有を選んだ世界だけ「最近の世界」に新着として残す（最大100件）
        if (entry.share && entry.title) {
          await env.DB.prepare(
            "INSERT INTO recent_worlds(name,score,rank,title,years,divergence,god,created_at) VALUES(?,?,?,?,?,?,?,?)"
          ).bind(entry.name, entry.score, entry.rank, entry.title, entry.years, entry.divergence, entry.god, now).run();
          await env.DB.prepare(
            "DELETE FROM recent_worlds WHERE id NOT IN (SELECT id FROM recent_worlds ORDER BY id DESC LIMIT ?)"
          ).bind(RECENT_KEEP).run();
        }
        const pos = await env.DB.prepare("SELECT COUNT(*) AS c FROM ranking WHERE score > ?").bind(entry.score).first();
        return json({ ok: true, position: (pos ? pos.c : 0) + 1 }, 200, origin);
      } catch (e) {
        return json({ error: "ranking-unavailable" }, 503, origin);
      }
    }
    if (request.method !== "POST") return json({ error: "method" }, 405, origin);

    let body;
    try { body = await request.json(); } catch { return json({ error: "bad-json" }, 400, origin); }

    if (url.pathname === "/chronicle") {
      const decade = Math.floor(Number(body.decade));
      if (!isFinite(decade) || decade < 1800 || decade > 3000) return json({ error: "bad-decade" }, 400, origin);
      const cstate = body.state && typeof body.state === "object" ? body.state : {};
      const csummary = JSON.stringify({
        year: Number(cstate.year) || decade + 10, title: String(cstate.title || "").slice(0, 60),
        countries: Array.isArray(cstate.countries) ? cstate.countries.slice(0, 50) : [],
        recentNews: Array.isArray(cstate.recentNews) ? cstate.recentNews.slice(0, 8) : [],
        highlights: Array.isArray(cstate.highlights) ? cstate.highlights.slice(-8) : [],
      }).slice(0, 5000);
      try {
        const limitError = await checkAndCountUsage(env, day, ipHash, "total", DAILY_LIMIT, PER_IP_LIMIT);
        if (limitError) return json({ error: limitError }, 429, origin);
      } catch (e) { /* カウンタ故障時もAI無料枠で止まる */ }
      try {
        const aiResult = await env.AI.run(MODEL, {
          messages: [
            { role: "system", content: CHRONICLE_PROMPT },
            { role: "user", content: decade + "年代（" + decade + "〜" + (decade + 9) + "年）の年代記を書いてください。\n世界の状態:\n" + csummary },
          ],
          max_tokens: 300, temperature: 0.85,
          chat_template_kwargs: { enable_thinking: false },
        });
        const choiceText = aiResult && aiResult.choices && aiResult.choices[0] &&
          aiResult.choices[0].message && aiResult.choices[0].message.content;
        const raw = typeof aiResult === "string" ? aiResult : choiceText || (aiResult && (aiResult.response || aiResult.result)) || "";
        // 年代記も生JSONやコードフェンスを画面に出さない
        const text = (sanitizeReplyText(raw) || "").slice(0, 600);
        if (!text) return json({ error: "ai-empty" }, 503, origin);
        return json({ text }, 200, origin);
      } catch (e) {
        return json({ error: "ai-unavailable" }, 503, origin);
      }
    }

    const instruction = String(body.instruction || "").trim().slice(0, 200);
    if (!instruction) return json({ error: "empty-instruction" }, 400, origin);
    const state = body.state && typeof body.state === "object" ? body.state : {};
    // 状態サマリーを安全な大きさに切り詰める
    const summary = JSON.stringify({
      year: Number(state.year) || 2026,
      title: String(state.title || "").slice(0, 60),
      countries: Array.isArray(state.countries) ? state.countries.slice(0, 50) : [],
      companies: Array.isArray(state.companies) ? state.companies.slice(0, 12) : [],
      people: Array.isArray(state.people) ? state.people.slice(0, 12) : [],
      recentNews: Array.isArray(state.recentNews) ? state.recentNews.slice(0, 5) : [],
    }).slice(0, 5000);

    // 日次カウンタ（全体 + IPハッシュ）。AI年代記と共通の枠。
    let usageCounted = false;
    try {
      const limitError = await checkAndCountUsage(env, day, ipHash, "total", DAILY_LIMIT, PER_IP_LIMIT);
      if (limitError) return json({ error: limitError }, 429, origin);
      usageCounted = true;
    } catch (e) {
      // カウンタが壊れてもAI自体は無料枠で止まるので続行する
    }
    // 指示文そのものは保存せず、テーマ名だけ匿名集計する。
    // 上限チェックを通過した分だけ数えるので、書き込みは全体400回/日×最大3件に収まる。
    if (usageCounted) {
      try { await countThemes(env, instruction); } catch (e) { /* 集計失敗でも指示は続行 */ }
    }

    let aiResult;
    try {
      aiResult = await env.AI.run(MODEL, {
        messages: [
          { role: "system", content: SYSTEM_PROMPT },
          { role: "user", content: "現在の世界状態:\n" + summary + "\n\nプレイヤーの指示: " + instruction },
        ],
        // 日本語reply+effectsで400だと途中で切れてJSONが壊れたため500に。
        // プロンプト側でもreply120字・effects6件以内に抑えて収まるようにしている
        max_tokens: 500,
        temperature: 0.8,
        // GLMは推論モデルで、思考がトークンを使い切ると本文が空になるため無効化
        chat_template_kwargs: { enable_thinking: false },
      });
    } catch (e) {
      return json({ error: "ai-unavailable" }, 503, origin);
    }

    const choiceText = aiResult && aiResult.choices && aiResult.choices[0] &&
      aiResult.choices[0].message && aiResult.choices[0].message.content;
    const raw = typeof aiResult === "string" ? aiResult
      : choiceText || (aiResult && (aiResult.response || aiResult.result)) || "";
    // フェンス付き・途切れJSONでも生JSONを返さず、replyと取れた分を救出する
    return json(parseAiResponse(raw), 200, origin);
  },
};
