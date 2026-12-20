// Per-play learning, kept entirely on the player's device.
//
// When a game ends with a known correct station (a hit, or the player
// tells us after a surrender), the answers and the correct station
// group are stored in localStorage. Later games replay those answers
// at a mild weight as a prior (see Game constructor), so the cat
// gradually learns this player's station and how they describe it.
// Nothing is sent anywhere: the public site is static and has no
// server to send to. No personal or location data is stored — only
// question ids, the yes/no answers, and the station group id/label.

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
