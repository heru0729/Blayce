// 路線当て モードB自己テスト: 路線形状をなぞった入力で当たるか確認
// 使い方: node website/game-src/route-guess/self-test.cjs
const { ROUTES, guessRoute } = require("../../assets/game/route-guess.js");

// 決定的な疑似乱数
let seed = 42;
const rand = () => (seed = (seed * 1103515245 + 12345) % 2147483648) / 2147483648;

function simulate(route, jitter, scale, rotDeg) {
  const a = rotDeg * Math.PI / 180, cos = Math.cos(a), sin = Math.sin(a);
  return route.segs.map(seg => seg.map(p => {
    const x = (p[0] - 0.5) * scale, y = (p[1] - 0.5) * scale;
    return [
      0.5 + x * cos - y * sin + (rand() - 0.5) * jitter,
      0.5 + x * sin + y * cos + (rand() - 0.5) * jitter,
    ];
  }));
}

for (const [label, jitter, scale, rot] of [
  ["なぞり+軽い揺らぎ", 0.01, 0.8, 3],
  ["粗い落書き想定", 0.05, 0.65, -8],
]) {
  let top1 = 0, top3 = 0;
  const misses = [];
  for (const route of ROUTES) {
    const ranked = guessRoute(simulate(route, jitter, scale, rot));
    const rank = ranked.findIndex(r => r.route === route);
    if (rank === 0) top1++;
    if (rank < 3) top3++;
    else misses.push(`${route.name}→${ranked[0].route.name}`);
  }
  console.log(`${label}: 1位 ${top1}/${ROUTES.length}, 3位以内 ${top3}/${ROUTES.length}`);
  if (misses.length) console.log("  外れ:", misses.join(", "));
}
