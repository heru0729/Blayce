// "今現在怪しい駅" — the current top suspects with relative likelihood bars.

import type { Candidate } from "../game/engine";

export function formatProb(p: number): string {
  const pct = p * 100;
  if (pct >= 10) return `${Math.round(pct)}%`;
  if (pct >= 1) return `${pct.toFixed(1)}%`;
  if (pct >= 0.1) return `${pct.toFixed(1)}%`;
  return "1%未満";
}

export function SuspectsList({
  top,
  effective,
  selected,
  onSelect,
}: {
  top: Candidate[];
  effective: number;
  selected: number | null;
  onSelect: (index: number) => void;
}) {
  const topProb = top[0]?.prob ?? 0;
  return (
    <div className="flex h-full flex-col overflow-y-auto rounded-3xl bg-[var(--surface)] px-4 py-3 shadow ring-1 ring-[var(--border)]">
      <div className="mb-2 flex items-baseline justify-between gap-2">
        <h2 className="font-maru font-black">今現在怪しい駅</h2>
        <span className="shrink-0 text-xs font-bold text-[var(--dim)]">
          候補は約{effective.toLocaleString()}か所
        </span>
      </div>
      <ol className="flex flex-col gap-1">
        {top.map(({ group, prob }, i) => (
          <li key={group.id}>
            <button
              type="button"
              onClick={() => onSelect(i)}
              aria-pressed={selected === i}
              aria-label={`${i + 1}位 ${group.label}駅 ${group.pref} 怪しさ${formatProb(prob)} 地図で見る`}
              className={`flex w-full items-center gap-2.5 rounded-2xl px-2.5 py-1.5 text-left active:scale-[0.99] ${
                selected === i ? "bg-[var(--surface-2)] ring-1 ring-[var(--amber)]" : ""
              }`}
            >
              <span
                className={`font-maru flex h-6 w-6 shrink-0 items-center justify-center rounded-full text-xs font-black ${
                  i === 0
                    ? "bg-[var(--accent)] text-[var(--on-accent)]"
                    : "bg-[var(--surface-2)] text-[var(--dim)]"
                }`}
              >
                {i + 1}
              </span>
              <span className="min-w-0 flex-1">
                <span className="flex items-baseline gap-1.5">
                  {/* Grouped labels name every member; wrap, never truncate. */}
                  <span className="font-maru min-w-0 font-black leading-snug">{group.label}駅</span>
                  <span className="shrink-0 text-xs font-bold text-[var(--dim)]">{group.pref}</span>
                </span>
                <span className="mt-0.5 block h-1.5 overflow-hidden rounded-full bg-[var(--surface-2)]">
                  <span
                    className="block h-full rounded-full bg-[var(--accent)] transition-all duration-700"
                    style={{ width: `${topProb > 0 ? Math.max(3, (prob / topProb) * 100) : 0}%` }}
                  />
                </span>
              </span>
              <span className="shrink-0 text-sm font-black text-[var(--accent)]">{formatProb(prob)}</span>
            </button>
          </li>
        ))}
      </ol>
      <p className="mt-2 text-xs leading-relaxed text-[var(--dim)]">
        答えるたびに順位が入れ替わるよ。駅をタップすると地図で場所が見られる。
      </p>
    </div>
  );
}
