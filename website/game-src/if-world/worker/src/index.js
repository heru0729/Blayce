// blayce-if-world: IF世界シミュレーターのチャット指示を Workers AI で解釈する。
// 無料枠運用: Workers AI 無料枠は 10,000 Neurons/日（00:00 UTC リセット）。
// モデル @cf/zai-org/glm-4.7-flash は入力 5,500 / 出力 36,400 Neurons per 1M tokens。
// 1指示あたり入力≦約1,000tok・出力≦400tok に制限するので最大でも約20 Neurons。
// 全体上限 450回/日 で最悪でも約9,000 Neurons < 無料枠。超過時は課金されず
// エラーになるだけ（Workers Free）。カウンタは D1 に日次集計のみ保存し、
// IPはハッシュ化した日次カウントだけを持つ（生IPは保存しない）。
const MODEL = "@cf/zai-org/glm-4.7-flash";
const DAILY_LIMIT = 450;
const PER_IP_LIMIT = 60;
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
    if (url.pathname !== "/instruct" || request.method !== "POST") {
      return json({ error: "not-found" }, 404, "https://blayce.f5.si");
    }
    if (!ALLOWED_ORIGINS.has(origin)) return json({ error: "forbidden-origin" }, 403, "https://blayce.f5.si");

    let body;
    try { body = await request.json(); } catch { return json({ error: "bad-json" }, 400, origin); }
    const instruction = String(body.instruction || "").trim().slice(0, 200);
    if (!instruction) return json({ error: "empty-instruction" }, 400, origin);
    const state = body.state && typeof body.state === "object" ? body.state : {};
    // 状態サマリーを安全な大きさに切り詰める
    const summary = JSON.stringify({
      year: Number(state.year) || 2026,
      title: String(state.title || "").slice(0, 60),
      countries: Array.isArray(state.countries) ? state.countries.slice(0, 16) : [],
      companies: Array.isArray(state.companies) ? state.companies.slice(0, 20) : [],
      people: Array.isArray(state.people) ? state.people.slice(0, 20) : [],
    }).slice(0, 6000);

    // 日次カウンタ（全体 + IPハッシュ）
    const day = new Date().toISOString().slice(0, 10);
    const ip = request.headers.get("CF-Connecting-IP") || "unknown";
    const ipHash = (await sha256Hex(day + ":" + ip)).slice(0, 24);
    try {
      await env.DB.prepare(
        "CREATE TABLE IF NOT EXISTS usage (day TEXT NOT NULL, key TEXT NOT NULL, count INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (day, key))"
      ).run();
      const total = await env.DB.prepare("SELECT count FROM usage WHERE day=? AND key='total'").bind(day).first();
      if (total && total.count >= DAILY_LIMIT) return json({ error: "daily-limit" }, 429, origin);
      const mine = await env.DB.prepare("SELECT count FROM usage WHERE day=? AND key=?").bind(day, ipHash).first();
      if (mine && mine.count >= PER_IP_LIMIT) return json({ error: "per-ip-limit" }, 429, origin);
      await env.DB.batch([
        env.DB.prepare("INSERT INTO usage(day,key,count) VALUES(?,'total',1) ON CONFLICT(day,key) DO UPDATE SET count=count+1").bind(day),
        env.DB.prepare("INSERT INTO usage(day,key,count) VALUES(?,?,1) ON CONFLICT(day,key) DO UPDATE SET count=count+1").bind(day, ipHash),
      ]);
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
