// All-player aggregate learning for the nearest-station game.
//
// Privacy contract (mirrored in the game's start-screen notes):
// - A finished play whose correct station is known sends ONLY the
//   correct station group id and the pool-question answers
//   (question id + yes/no lean). No name, no location, no device id.
// - The server stores AGGREGATE COUNTS ONLY: per group/question/lean
//   totals in D1. There are no per-play rows, and IP addresses /
//   user agents are never written anywhere by this worker.
// - GET /stats returns those counts (groups/questions with at least
//   2 answers) so the client can tilt its model likelihoods toward
//   how past players actually described each station.
//
// Cost: Workers Free plan (100k requests/day) + D1 free tier.
// Exceeding a free limit returns errors until the daily reset; it
// does not bill. One play is ~30 count upserts; one stats read is
// one query. The client caches stats for hours and posts once per
// finished game, so normal play stays far inside the free tiers.

const ALLOWED_ORIGIN = "https://blayce.f5.si";
const MAX_GROUP_ID = 20000;
const MAX_ANSWERS = 60;
const QID_RE = /^[A-Za-z0-9_-]{1,40}$/;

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

function json(request, body, status = 200, extra = {}) {
  return new Response(JSON.stringify(body), {
    status,
    headers: { "Content-Type": "application/json", ...corsHeaders(request), ...extra },
  });
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (request.method === "OPTIONS") {
      return new Response(null, { status: 204, headers: corsHeaders(request) });
    }

    if (request.method === "GET" && url.pathname === "/stats") {
      const { results } = await env.DB.prepare(
        "SELECT group_id, qid, ans, n FROM counts",
      ).all();
      const counts = {};
      const totals = new Map();
      for (const row of results) {
        const key = `${row.group_id}:${row.qid}`;
        totals.set(key, (totals.get(key) ?? 0) + row.n);
      }
      for (const row of results) {
        if ((totals.get(`${row.group_id}:${row.qid}`) ?? 0) < 2) continue;
        const byQ = (counts[row.group_id] ??= {});
        const pair = (byQ[row.qid] ??= [0, 0]);
        pair[row.ans === "yes" ? 0 : 1] += row.n;
      }
      const meta = await env.DB.prepare(
        "SELECT n FROM meta WHERE key = 'plays'",
      ).first();
      return json(
        request,
        { v: 1, plays: meta?.n ?? 0, counts },
        200,
        { "Cache-Control": "public, max-age=300" },
      );
    }

    if (request.method === "POST" && url.pathname === "/play") {
      const origin = request.headers.get("Origin");
      if (origin !== ALLOWED_ORIGIN) return json(request, { ok: false }, 403);
      const length = Number(request.headers.get("Content-Length") ?? 0);
      if (length > 16384) return json(request, { ok: false }, 413);
      let body;
      try {
        body = await request.json();
      } catch {
        return json(request, { ok: false }, 400);
      }
      const groupId = body?.groupId;
      const answers = body?.answers;
      if (
        !Number.isInteger(groupId) ||
        groupId < 0 ||
        groupId > MAX_GROUP_ID ||
        !Array.isArray(answers) ||
        answers.length === 0 ||
        answers.length > MAX_ANSWERS
      ) {
        return json(request, { ok: false }, 400);
      }
      const seen = new Set();
      const stmts = [];
      for (const a of answers) {
        if (!a || typeof a.id !== "string" || !QID_RE.test(a.id)) continue;
        if (seen.has(a.id)) continue;
        seen.add(a.id);
        // Tentative answers count half; "dunno" carries no signal.
        const lean =
          a.ans === "yes" ? ["yes", 1]
          : a.ans === "probYes" ? ["yes", 0.5]
          : a.ans === "no" ? ["no", 1]
          : a.ans === "probNo" ? ["no", 0.5]
          : null;
        if (!lean) continue;
        stmts.push(
          env.DB.prepare(
            `INSERT INTO counts (group_id, qid, ans, n) VALUES (?, ?, ?, ?)
             ON CONFLICT (group_id, qid, ans) DO UPDATE SET n = n + excluded.n`,
          ).bind(groupId, a.id, lean[0], lean[1]),
        );
      }
      if (stmts.length === 0) return json(request, { ok: false }, 400);
      stmts.push(
        env.DB.prepare(
          `INSERT INTO meta (key, n) VALUES ('plays', 1)
           ON CONFLICT (key) DO UPDATE SET n = n + 1`,
        ),
      );
      await env.DB.batch(stmts);
      return json(request, { ok: true });
    }

    return json(request, { ok: false }, 404);
  },
};
