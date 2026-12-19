// Living scenery diorama: as the player answers, the inferred station's
// landscape paints itself in — sea, mountains, city, fields, snow, stars.

import type { SceneAttrs } from "../game/engine";

// Deterministic scatter for stars / windows / snowflakes.
function scatter(n: number, seed: number): Array<[number, number, number]> {
  const out: Array<[number, number, number]> = [];
  let x = seed;
  const rnd = () => {
    x = (x * 1103515245 + 12345) % 2147483648;
    return x / 2147483648;
  };
  for (let i = 0; i < n; i++) out.push([rnd(), rnd(), rnd()]);
  return out;
}
const STARS = scatter(70, 42);
const FLAKES = scatter(60, 777);
const BUILDINGS: Array<{ x: number; w: number; h: number }> = [
  { x: 8, w: 26, h: 52 }, { x: 38, w: 20, h: 74 }, { x: 62, w: 30, h: 44 },
  { x: 96, w: 22, h: 88 }, { x: 122, w: 34, h: 58 }, { x: 160, w: 20, h: 96 },
  { x: 184, w: 28, h: 64 }, { x: 216, w: 22, h: 80 }, { x: 242, w: 32, h: 50 },
  { x: 278, w: 20, h: 70 }, { x: 302, w: 30, h: 56 }, { x: 336, w: 24, h: 84 },
  { x: 364, w: 28, h: 48 },
];
const WINDOWS = scatter(90, 1234);

const fade = (v: number) => ({ opacity: Math.max(0, Math.min(1, v)), transition: "opacity 1.2s ease" });

export function Diorama({ scene }: { scene: SceneAttrs }) {
  const horizon = 168;
  const seaLevel = Math.max(scene.sea, scene.island * 0.9);
  const trainCars = 1 + Math.round(scene.urban * 5);
  return (
    <svg
      viewBox="0 0 400 240"
      className="h-full w-full"
      role="img"
      aria-label="推定中の駅の風景"
      preserveAspectRatio="xMidYMid slice"
    >
      <defs>
        <linearGradient id="sky" x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stopColor={scene.snow > 0.55 ? "#3a4a6b" : "#1d2a44"} />
          <stop offset="55%" stopColor={scene.warm > 0.6 ? "#7a4a63" : "#4a4468"} />
          <stop offset="100%" stopColor="#f0763a" />
        </linearGradient>
        <linearGradient id="seaGrad" x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stopColor="#e88a4e" />
          <stop offset="35%" stopColor="#3d5a80" />
          <stop offset="100%" stopColor="#22344f" />
        </linearGradient>
        <radialGradient id="lampGlow" cx="50%" cy="50%" r="50%">
          <stop offset="0%" stopColor="#ffc46b" stopOpacity="0.9" />
          <stop offset="100%" stopColor="#ffc46b" stopOpacity="0" />
        </radialGradient>
      </defs>

      <rect x="0" y="0" width="400" height={horizon + 4} fill="url(#sky)" />

      {/* stars */}
      <g style={fade(scene.rural * 0.95)}>
        {STARS.map(([x, y, r], i) => (
          <circle key={i} cx={x * 400} cy={y * 95} r={0.7 + r * 1.1} fill="#fff7e0" opacity={0.35 + r * 0.65} />
        ))}
      </g>

      {/* sun */}
      <circle cx={seaLevel > 0.45 ? 308 : 200} cy={horizon - 16} r="17" fill="#ffd9a0" opacity="0.95" style={{ transition: "cx 1.2s ease" }} />
      <circle cx={seaLevel > 0.45 ? 308 : 200} cy={horizon - 16} r="30" fill="#ffb26b" opacity="0.35" style={{ transition: "cx 1.2s ease" }} />

      {/* mountains */}
      <g style={fade(0.25 + scene.mountain * 0.75)}>
        <path
          d={`M0 ${horizon} L55 ${horizon - 34 - scene.mountain * 38} L110 ${horizon - 12} L165 ${horizon - 48 - scene.mountain * 46} L225 ${horizon - 16} L285 ${horizon - 38 - scene.mountain * 34} L340 ${horizon - 14} L400 ${horizon - 30 - scene.mountain * 26} L400 ${horizon} Z`}
          fill="#2c3a5c"
          style={{ transition: "d 1.2s ease" }}
        />
        {scene.snow > 0.4 && (
          <path d={`M150 ${horizon - 42 - scene.mountain * 46} L165 ${horizon - 48 - scene.mountain * 46} L180 ${horizon - 42 - scene.mountain * 46} L172 ${horizon - 36 - scene.mountain * 46} L165 ${horizon - 40 - scene.mountain * 46} L158 ${horizon - 36 - scene.mountain * 46} Z`} fill="#eef3fb" style={fade(scene.snow)} />
        )}
      </g>

      {/* city skyline */}
      <g style={fade(scene.urban)}>
        {BUILDINGS.map((b, i) => (
          <rect key={i} x={b.x} y={horizon - b.h} width={b.w} height={b.h} fill="#141f33" />
        ))}
        {WINDOWS.map(([x, y, r], i) => (
          <rect key={i} x={10 + x * 380} y={horizon - 88 + y * 80} width="2.6" height="3.4" fill="#ffc46b" opacity={r > 0.35 ? 0.9 : 0.15} />
        ))}
      </g>

      {/* ground: fields or snow or town */}
      <rect x="0" y={horizon} width="400" height={240 - horizon} fill={scene.snow > 0.5 ? "#dfe8f4" : "#33415c"} style={{ transition: "fill 1.2s ease" }} />
      <g style={fade(scene.rural * (1 - seaLevel) * (1 - scene.snow))}>
        <path d={`M0 ${horizon + 8} L150 ${horizon + 8} L120 240 L0 240 Z`} fill="#5a6e46" />
        <path d={`M150 ${horizon + 8} L290 ${horizon + 8} L310 240 L120 240 Z`} fill="#8a7a44" />
        <path d={`M0 ${horizon + 26} L400 ${horizon + 26} L400 ${horizon + 31} L0 ${horizon + 31} Z`} fill="#46543a" opacity="0.7" />
      </g>

      {/* sea */}
      <g style={fade(seaLevel)}>
        <path d={`M235 ${horizon} L400 ${horizon} L400 240 L300 240 Q255 205 235 ${horizon} Z`} fill="url(#seaGrad)" />
        {[0, 1, 2, 3].map((i) => (
          <path
            key={i}
            d={`M${262 + i * 6} ${horizon + 14 + i * 15} q14 -5 28 0 q14 5 28 0 q14 -5 28 0 q14 5 28 0`}
            fill="none" stroke="#ffd9a0" strokeWidth="1.6" opacity={0.55 - i * 0.1}
            className="wave-line"
            style={{ animationDelay: `${i * 0.7}s` }}
          />
        ))}
        <path d={`M296 ${horizon + 2} L320 ${horizon + 2} L326 240 L302 240 Z`} fill="#ffcf8f" opacity="0.28" />
      </g>

      {/* snow ground sparkle + flakes */}
      <g style={fade(scene.snow)}>
        <rect x="0" y={horizon + 4} width="400" height={240 - horizon - 4} fill="#e8eff8" opacity="0.85" />
        {FLAKES.map(([x, y, r], i) => (
          <circle key={i} cx={x * 400} cy={y * 220} r={1 + r * 1.6} fill="#ffffff" opacity={0.5 + r * 0.5} className="snowflake" style={{ animationDelay: `${r * 4}s` }} />
        ))}
      </g>

      {/* platform + rails */}
      <rect x="0" y="208" width="400" height="32" fill="#1a2438" />
      <rect x="0" y="208" width="400" height="3" fill="#f5ead9" opacity="0.55" />
      <rect x="0" y="228" width="400" height="2.4" fill="#8a93a6" />
      <rect x="0" y="234" width="400" height="2.4" fill="#6b7488" />
      {Array.from({ length: 16 }, (_, i) => (
        <rect key={i} x={6 + i * 25} y="227" width="13" height="9" fill="#2a3350" />
      ))}

      {/* train silhouette */}
      <g style={{ transition: "transform 1.2s ease" }}>
        {Array.from({ length: trainCars }, (_, i) => (
          <g key={i}>
            <rect x={18 + i * 46} y="182" width="43" height="25" rx="4" fill="#101a2c" />
            <rect x={18 + i * 46} y="182" width="43" height="5" rx="2.5" fill="#f0763a" opacity="0.85" />
            {[0, 1, 2, 3].map((w) => (
              <rect key={w} x={23 + i * 46 + w * 10} y="190" width="7" height="8" rx="1" fill="#ffd9a0" opacity="0.92" />
            ))}
          </g>
        ))}
      </g>

      {/* platform lamps */}
      {[52, 348].map((x) => (
        <g key={x}>
          <circle cx={x} cy="150" r="26" fill="url(#lampGlow)" />
          <rect x={x - 1.4} y="150" width="2.8" height="58" fill="#101a2c" />
          <circle cx={x} cy="148" r="4.4" fill="#ffe2ae" />
        </g>
      ))}
    </svg>
  );
}
