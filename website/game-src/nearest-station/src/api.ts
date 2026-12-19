// Play-history storage for the BLAYCE-hosted build.
//
// In the original space this talked to server actions (recordGame /
// listGames). The public site is static, so the same records and stats
// are kept in localStorage on the player's device instead. Nothing is
// sent anywhere.

type ResultKind = "hit1" | "hit" | "near" | "miss" | "quit";

interface GameRecord {
  id: number;
  questions: number;
  guesses: number;
  result: ResultKind;
  guessedStation: string;
  correctStation: string | null;
  createdAt: string;
}

const STORAGE_KEY = "blayce.nearest-station.games.v1";

function load(): GameRecord[] {
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    if (!raw) return [];
    const parsed = JSON.parse(raw) as unknown;
    return Array.isArray(parsed) ? (parsed as GameRecord[]) : [];
  } catch {
    return [];
  }
}

function save(games: GameRecord[]) {
  localStorage.setItem(STORAGE_KEY, JSON.stringify(games));
}

export const api = {
  async recordGame(args: {
    questions: number;
    guesses: number;
    result: ResultKind;
    guessedStation: string;
    correctStation: string | null;
  }): Promise<{ id: number }> {
    const games = load();
    const id = games.reduce((max, g) => Math.max(max, g.id), 0) + 1;
    games.push({ id, ...args, createdAt: new Date().toISOString() });
    save(games);
    return { id };
  },

  async listGames(args: { limit: number }) {
    const all = load().sort((a, b) => b.id - a.id);
    const finished = all.filter((g) => g.result !== "quit");
    return {
      games: all.slice(0, args.limit),
      stats: {
        plays: finished.length,
        hit1: all.filter((g) => g.result === "hit1").length,
        hit: all.filter((g) => g.result === "hit").length,
        near: all.filter((g) => g.result === "near").length,
        avgQuestions: finished.length
          ? Math.round(
              (finished.reduce((a, g) => a + g.questions, 0) /
                finished.length) *
                10,
            ) / 10
          : null,
      },
    };
  },
};
