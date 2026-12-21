// Per-play learning: device-local history plus anonymous
// all-player aggregate counts (see the bottom of this file).
//
// When a game ends with a known correct station (a hit, or the player
// tells us after a surrender), the answers and the correct station
// group are stored in localStorage. Later games replay those answers
// at a mild weight as a prior (see Game constructor), so the cat
// gradually learns this player's station and how they describe it.
// The device-local copy stores only question ids, the yes/no
// answers, and the station group id/label. The aggregate copy sent
// to the counting worker is the same answers + group id, kept
// server-side as counts only. No personal or location data either
// way.

import type { Answer } from "./engine";

export interface LearnedPlay {
  /** Correct station group id (see StationGroup). */
  groupId: number;
  /** Correct station label, for the rematch greeting. */
  label: string;
  /** Pool-question answers only; synthesized questions are not stored. */
  answers: Array<{ id: string; ans: Answer }>;
  at: string;
}

const STORAGE_KEY = "blayce.nearest-station.learning.v1";
const MAX_PLAYS = 30;

export function loadLearnedPlays(): LearnedPlay[] {
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    if (!raw) return [];
    const parsed = JSON.parse(raw) as unknown;
    if (!Array.isArray(parsed)) return [];
    return parsed.filter(
      (p): p is LearnedPlay =>
        !!p &&
        typeof p === "object" &&
        typeof (p as LearnedPlay).groupId === "number" &&
        typeof (p as LearnedPlay).label === "string" &&
        Array.isArray((p as LearnedPlay).answers),
    );
  } catch {
    return [];
  }
}

export function saveLearnedPlay(play: LearnedPlay): void {
  try {
    const plays = loadLearnedPlays();
    plays.push(play);
    localStorage.setItem(
      STORAGE_KEY,
      JSON.stringify(plays.slice(-MAX_PLAYS)),
    );
  } catch {
    // Storage full/blocked: learning is best-effort, the game goes on.
  }
}

/** Most recent known correct station label, for the rematch greeting. */
export function lastLearnedLabel(): string | null {
  const plays = loadLearnedPlays();
  return plays.length ? (plays[plays.length - 1]?.label ?? null) : null;
}

// ---- All-player aggregate learning (anonymous counts) ----
//
// When a game ends with a known correct station, the answers and the
// correct station group id are also sent to a small Cloudflare
// Worker that keeps ONLY aggregate counts (per group/question/lean
// totals; no per-play rows, no IP/device identifiers stored). At
// game start the client fetches those counts (cached for hours) and
// the engine tilts likelihoods toward how past players described
// each station. Failure is silent: offline or blocked, the game is
// exactly the model-only game. See worker/src/index.js.

import type { AggregateStats } from "./engine";

const AGGREGATE_BASE = "https://blayce-station-learning.chantesub0729.workers.dev";
const AGGREGATE_CACHE_KEY = "blayce.nearest-station.aggregate.v1";
const AGGREGATE_CACHE_MS = 6 * 60 * 60 * 1000;

let aggregateMemory: AggregateStats | null = null;

/** Kick off a background refresh of the aggregate counts. */
export function refreshAggregateStats(): void {
  try {
    const raw = localStorage.getItem(AGGREGATE_CACHE_KEY);
    if (raw) {
      const parsed = JSON.parse(raw) as { at: number; counts: AggregateStats };
      if (parsed && typeof parsed.at === "number" && parsed.counts) {
        aggregateMemory = parsed.counts;
        if (Date.now() - parsed.at < AGGREGATE_CACHE_MS) return;
      }
    }
  } catch {
    // fall through to fetch
  }
  fetch(`${AGGREGATE_BASE}/stats`)
    .then((r) => (r.ok ? r.json() : null))
    .then((data: { counts?: AggregateStats } | null) => {
      if (!data?.counts || typeof data.counts !== "object") return;
      aggregateMemory = data.counts;
      try {
        localStorage.setItem(
          AGGREGATE_CACHE_KEY,
          JSON.stringify({ at: Date.now(), counts: data.counts }),
        );
      } catch {
        // cache is best-effort
      }
    })
    .catch(() => {
      // aggregate learning is best-effort; the game goes on
    });
}

/** Latest known aggregate counts, if any (never blocks). */
export function loadAggregateStats(): AggregateStats | undefined {
  if (aggregateMemory) return aggregateMemory;
  try {
    const raw = localStorage.getItem(AGGREGATE_CACHE_KEY);
    if (!raw) return undefined;
    const parsed = JSON.parse(raw) as { counts?: AggregateStats };
    if (parsed?.counts) {
      aggregateMemory = parsed.counts;
      return aggregateMemory;
    }
  } catch {
    // ignore
  }
  return undefined;
}

/** Send one finished play's answers + correct group for counting. */
export function submitAggregatePlay(
  groupId: number,
  answers: Array<{ id: string; ans: Answer }>,
): void {
  try {
    void fetch(`${AGGREGATE_BASE}/play`, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ v: 1, groupId, answers }),
      keepalive: true,
    }).catch(() => {
      // best-effort; device-local learning already saved the play
    });
  } catch {
    // ignore
  }
}
