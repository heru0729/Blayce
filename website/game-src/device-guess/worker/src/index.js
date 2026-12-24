// 端末あてゲーム用 Worker。
//
// Privacy contract (mirrored in the game's start-screen notes):
// - GET /info returns the connecting network's organization / region
//   from request.cf for display only. Nothing is stored.
// - POST /result accepts ONLY the guessed model label and hit/total
//   counts, and stores AGGREGATE COUNTS ONLY in D1 (per-model play
//   counts and global totals). No per-play rows, no IP addresses,
//   no user agents are written anywhere by this worker.
//
// Cost: Workers Free plan + D1 free tier. Exceeding a free limit
// returns errors until the daily reset; it does not bill.

const ALLOWED_ORIGIN = "https://blayce.f5.si";

function corsHeaders(request) {
  const origin = request.headers.get("Origin");
  return {
    "Access-Control-Allow-Origin":
      origin === ALLOWED_ORIGIN ? ALLOWED_ORIGIN : "null",
    "Access-Control-Allow-Methods": "GET, POST, OPTIONS",
    "Access-Control-Allow-Headers": "Content-Type",
    "Access-Control-Max-Age": "86400",
    Vary: "Origin",
  };
}

function json(request, body, status = 200) {
  return new Response(JSON.stringify(body), {
    status,
    headers: { "Content-Type": "application/json", ...corsHeaders(request) },
  });
}

async function stats(env) {
  const total = await env.DB.prepare(
    "SELECT plays, hits, cards FROM totals WHERE id = 1").first();
  const top = await env.DB.prepare(
    "SELECT model, count FROM models ORDER BY count DESC LIMIT 3").all();
  const plays = total ? total.plays : 0;
  return {
    plays,
    avgHits: plays ? Math.round((total.hits / plays) * 10) / 10 : null,
    topModels: (top.results || []).map((r) => ({ model: r.model, count: r.count })),
  };
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (request.method === "OPTIONS") {
      return new Response(null, { status: 204, headers: corsHeaders(request) });
    }
    if (request.headers.get("Origin") !== ALLOWED_ORIGIN) {
      return json(request, { error: "forbidden" }, 403);
    }
    if (url.pathname === "/info" && request.method === "GET") {
      const cf = request.cf || {};
      // Only the IP version is derived; the address itself is never
      // returned or stored.
      const ip = request.headers.get("CF-Connecting-IP") || "";
      return json(request, {
        org: cf.asOrganization || null,
        region: cf.region || null,
        country: cf.country || null,
        ipVersion: ip ? (ip.includes(":") ? 6 : 4) : null,
        colo: cf.colo || null,
        httpProtocol: cf.httpProtocol || null,
        tlsVersion: cf.tlsVersion || null,
      });
    }
    if (url.pathname === "/result" && request.method === "POST") {
      let body;
      try { body = await request.json(); } catch { return json(request, { error: "bad json" }, 400); }
      const model = String(body.model || "").slice(0, 60);
      const hits = Number(body.hits), total = Number(body.total);
      if (!model || !Number.isInteger(hits) || !Number.isInteger(total) ||
          hits < 0 || total < 1 || total > 80 || hits > total) {
        return json(request, { error: "bad input" }, 400);
      }
      await env.DB.batch([
        env.DB.prepare(
          "INSERT INTO totals (id, plays, hits, cards) VALUES (1, 1, ?, ?) " +
          "ON CONFLICT(id) DO UPDATE SET plays = plays + 1, hits = hits + excluded.hits, cards = cards + excluded.cards"
        ).bind(hits, total),
        env.DB.prepare(
          "INSERT INTO models (model, count) VALUES (?, 1) " +
          "ON CONFLICT(model) DO UPDATE SET count = count + 1"
        ).bind(model),
      ]);
      return json(request, await stats(env));
    }
    return json(request, { error: "not found" }, 404);
  },
};
