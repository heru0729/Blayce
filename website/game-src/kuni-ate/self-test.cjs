const {COUNTRIES, guessCountry} =
  require('/home/hatch/workspace/nexus/repo/website/assets/game/kuni-ate.js');
// 本土最大リングをなぞった入力をシミュレーション（揺らぎ＋回転＋移動）
function simulate(pts, seed) {
  let s = seed;
  const rnd = () => { s = (s * 1103515245 + 12345) % 2147483648; return s / 2147483648; };
  const ang = (rnd() - 0.5) * 0.2, c = Math.cos(ang), sn = Math.sin(ang);
  return pts.filter((_, i) => i % 2 === 0).map(([x, y]) => {
    const dx = x - 0.5, dy = y - 0.5;
    return [0.5 + (dx * c - dy * sn) * 0.8 + 0.05 + (rnd() - 0.5) * 0.02,
            0.5 + (dx * sn + dy * c) * 0.8 - 0.03 + (rnd() - 0.5) * 0.02];
  });
}
let hit1 = 0, hit3 = 0;
const misses = [];
for (const c of COUNTRIES) {
  const main = c.rings[c.main || 0];
  const res = guessCountry(simulate(main, c.name.length * 777 + 13));
  const rank = res.findIndex(r => r.name === c.name) + 1;
  if (rank === 1) hit1++;
  if (rank <= 3) hit3++;
  else misses.push(`${c.name} -> ${res[0].name} (rank ${rank})`);
}
console.log(`countries ${COUNTRIES.length} top1 ${hit1} top3 ${hit3}`);
console.log('misses:', misses.join(' / '));
