// blayce-if-world: IF世界シミュレーターのチャット指示を Workers AI で解釈する。
// 無料枠運用: Workers AI 無料枠は 10,000 Neurons/日（00:00 UTC リセット）。
// モデル @cf/zai-org/glm-4.7-flash は入力 5,500 / 出力 36,400 Neurons per 1M tokens。
// 1指示あたり入力≦約1,000tok・出力≦400tok に制限するので最大でも約20 Neurons。
// 全体上限 400回/日 で最悪でも約8,000 Neurons < 無料枠。超過時は課金されず
// エラーになるだけ（Workers Free）。カウンタは D1 に日次集計のみ保存し、
// IPはハッシュ化した日次カウントだけを持つ（生IPは保存しない）。
const MODEL = "@cf/zai-org/glm-4.7-flash";
const DAILY_LIMIT = 400; // AI指示+AI年代記の合計（全体）
const PER_IP_LIMIT = 60;
const RANKING_DAILY_LIMIT = 2000; // ランキング登録の全体上限/日
const RANKING_PER_IP_LIMIT = 20;
const RANKING_KEEP = 500; // 保存する上位件数
const ALLOWED_ORIGINS = new Set(["https://blayce.f5.si"]);

const SYSTEM_PROMPT = `あなたは世界シミュレーションゲームの進行役です。プレイヤーの指示（IFの出来事）を解釈し、世界の状態への変更をJSONだけで返してください。説明文やコードブロックは不要です。

出力JSON形式:
{
  "reply": "何が起きたかを日本語で2〜3文、ニュース風に",
  "effects": [{"targetType":"country|company|person","targetId":"既存のid","field":"数値フィールド名","delta":数値}],
  "relations": [{"a":"国id","b":"国id","type":"ally|rival|war"}],
  "events": ["ニュース見出し風の出来事（最大3件）"],
  "addCompany": {"name":"会社名","sector":"業種","country":"国id","cap":時価総額兆ドル,"innovation":0-120} または null,
  "addPerson": {"name":"名前","role":"役職","country":"国id","age":年齢,"influence":0-120,"wealth":資産億ドル} または null
}

フィールド: country=pop(百万人)/gdp(兆ドル)/military/tech/happy/stability(0-120程度), company=cap(兆ドル)/innovation/mood, person=age/influence/wealth。
countriesは配列形式 [id,名前,gdp,military,tech,happy,stability] で50か国分ある。targetIdにはidを使うこと。
deltaは現実的な大きさにすること（GDPの増減は現在値の±30%以内、指標は±20以内）。
指示に登場する国・会社・人物を中心に、波及効果も含めて3〜8件のeffectsを付けること。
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

function validateRanking(body) {
  const name = String(body.name || "名無し").replace(/[<>&"']/g, "").trim().slice(0, 12) || "名無し";
  const score = Math.floor(Number(body.score));
  const years = Math.floor(Number(body.years));
  const divergence = Math.round(Number(body.divergence) * 10) / 10;
  const rank = ["S", "A", "B", "C", "D"].includes(body.rank) ? body.rank : "D";
  const title = String(body.title || "").replace(/[<>&"']/g, "").trim().slice(0, 40);
  if (!isFinite(score) || score < 0 || score > 60000) return null;
  if (!isFinite(years) || years < 0 || years > 600) return null;
  if (!isFinite(divergence) || divergence < 0 || divergence > 999) return null;
  // 年数に対してスコアが極端に大きいものは弾く（簡易的な不正対策）
  if (score > 4000 + years * 120) return null;
  return { name, score, years, divergence, rank, title };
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
        await env.DB.prepare(
          "CREATE TABLE IF NOT EXISTS ranking (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT, score INTEGER, rank TEXT, title TEXT, years INTEGER, divergence REAL, created_at TEXT)"
        ).run();
        if (request.method === "GET") {
          const rows = await env.DB.prepare(
            "SELECT name, score, rank, title, years, divergence FROM ranking ORDER BY score DESC, id ASC LIMIT 50"
          ).all();
          return json({ ranking: rows.results || [] }, 200, origin);
        }
        if (request.method !== "POST") return json({ error: "method" }, 405, origin);
        let rbody;
        try { rbody = await request.json(); } catch { return json({ error: "bad-json" }, 400, origin); }
        const entry = validateRanking(rbody || {});
        if (!entry) return json({ error: "invalid-entry" }, 400, origin);
        const limitError = await checkAndCountUsage(env, day, "rank:" + ipHash, "rank-total", RANKING_DAILY_LIMIT, RANKING_PER_IP_LIMIT);
        if (limitError) return json({ error: limitError }, 429, origin);
        const inserted = await env.DB.prepare(
          "INSERT INTO ranking(name,score,rank,title,years,divergence,created_at) VALUES(?,?,?,?,?,?,?)"
        ).bind(entry.name, entry.score, entry.rank, entry.title, entry.years, entry.divergence, new Date().toISOString()).run();
        // 上位500件だけ残す（D1無料枠の容量対策）
        await env.DB.prepare(
          "DELETE FROM ranking WHERE id NOT IN (SELECT id FROM ranking ORDER BY score DESC, id ASC LIMIT ?)"
        ).bind(RANKING_KEEP).run();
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
        const text = String(raw).trim().slice(0, 600);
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
      companies: Array.isArray(state.companies) ? state.companies.slice(0, 20) : [],
      people: Array.isArray(state.people) ? state.people.slice(0, 20) : [],
      recentNews: Array.isArray(state.recentNews) ? state.recentNews.slice(0, 8) : [],
    }).slice(0, 7000);

    // 日次カウンタ（全体 + IPハッシュ）。AI年代記と共通の枠。
    try {
      const limitError = await checkAndCountUsage(env, day, ipHash, "total", DAILY_LIMIT, PER_IP_LIMIT);
      if (limitError) return json({ error: limitError }, 429, origin);
    } catch (e) {
      // カウンタが壊れてもAI自体は無料枠で止まるので続行する
    }

    let aiResult;
    try {
      aiResult = await env.AI.run(MODEL, {
        messages: [
          { role: "system", content: SYSTEM_PROMPT },
          { role: "user", content: "現在の世界状態:\n" + summary + "\n\nプレイヤーの指示: " + instruction },
        ],
        max_tokens: 400,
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
    let parsed = null;
    if (typeof raw === "object" && raw !== null) parsed = raw;
    else {
      const m = String(raw).match(/\{[\s\S]*\}/);
      if (m) { try { parsed = JSON.parse(m[0]); } catch { parsed = null; } }
    }
    if (!parsed || typeof parsed !== "object") {
      return json({
        reply: String(raw).slice(0, 300) || "世界がざわついている。",
        effects: [], relations: [], events: [], addCompany: null, addPerson: null,
      }, 200, origin);
    }
    return json({
      reply: String(parsed.reply || "世界が変わった。").slice(0, 500),
      effects: Array.isArray(parsed.effects) ? parsed.effects.slice(0, 12) : [],
      relations: Array.isArray(parsed.relations) ? parsed.relations.slice(0, 6) : [],
      events: Array.isArray(parsed.events) ? parsed.events.slice(0, 5) : [],
      addCompany: parsed.addCompany || null,
      addPerson: parsed.addPerson || null,
    }, 200, origin);
  },
};
