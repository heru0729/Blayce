"use strict";
/* タイピング癖診断の自己テスト: 照合・正規化・診断ロジックをシミュレーション入力で確認する。
   実行: node website/game-src/typing-kuse/self-test.cjs */
const assert = require("node:assert");
const tk = require("../../assets/game/typing-kuse.js");

// 全お題: 代表ローマ字で完了する / かな入力でも完了する
for (const p of tk.PROMPTS) {
  const morae = tk.parseKana(p.kana);
  const romaji = tk.canonicalRomaji(morae);
  assert.ok(romaji.length >= 20, `prompt too short: ${p.kana}`);
  assert.strictEqual(tk.matchInput(morae, romaji).complete, true, `romaji complete: ${p.kana}`);
  assert.strictEqual(tk.matchInput(morae, tk.normalizeInput(p.kana)).complete, true, `kana complete: ${p.kana}`);
  assert.strictEqual(tk.matchInput(morae, romaji.slice(0, 5)).error, false, `prefix ok: ${p.kana}`);
  assert.strictEqual(tk.matchInput(morae, "zzzz").error, true, `error detected: ${p.kana}`);
}

// 表記ゆれ
{
  const morae = tk.parseKana("しちつふじを");
  for (const input of ["shichitsufujiwo", "sitituhuzio", "shichitsuhujiwo"]) {
    assert.strictEqual(tk.matchInput(morae, input).complete, true, `variant: ${input}`);
  }
  const gakkou = tk.parseKana("がっこう");
  assert.strictEqual(tk.canonicalRomaji(gakkou), "gakkou");
  assert.strictEqual(tk.matchInput(gakkou, tk.normalizeInput("ガッコウ")).complete, true);
  const kiiboodo = tk.parseKana("きーぼーど");
  assert.strictEqual(tk.matchInput(kiiboodo, "ki-bo-do").complete, true);
  assert.strictEqual(tk.matchInput(kiiboodo, "kiiboodo").complete, true);
  const den = tk.parseKana("でんしゃ");
  assert.strictEqual(tk.matchInput(den, "densha").complete, true);
  assert.strictEqual(tk.matchInput(den, "dennsya").complete, true);
}

// 診断シミュレーション: 打鍵イベント列を作る
function simulate({ interval, jitter = 0, burstEvery = 0, pauseEvery = 0, pauseMs = 0,
                    errors = 0, backspaces = 0, accel = 1, chars = 40, seed = 1 }) {
  let s = seed;
  const rand = () => { s = (s * 1103515245 + 12345) % 2147483648; return s / 2147483648; };
  const events = [];
  let t = 0;
  const letters = "asdfghjklqwertyuiopzxcvbnm";
  for (let i = 0; i < chars; i++) {
    let gap = interval * (i >= chars / 2 ? 1 / accel : 1);
    gap += (rand() - 0.5) * 2 * jitter;
    if (burstEvery && i % burstEvery >= burstEvery - 4 && i > 0) gap *= 0.35;
    if (pauseEvery && i > 0 && i % pauseEvery === 0) gap += pauseMs;
    t += Math.max(20, gap);
    events.push({ t, kind: "char", key: letters[i % letters.length] });
  }
  for (let i = 0; i < errors; i++) events.push({ t: t + i, kind: "error", key: "x" });
  for (let i = 0; i < backspaces; i++) events.push({ t: t + 100 + i, kind: "backspace" });
  return tk.analyze(events, chars);
}

const cases = [
  ["疾風型", simulate({ interval: 130, jitter: 60, burstEvery: 8 })],
  ["機関車型", simulate({ interval: 150, jitter: 12 })],
  ["職人型", simulate({ interval: 300, jitter: 40 })],
  ["慎重型", simulate({ interval: 380, jitter: 60, pauseEvery: 8, pauseMs: 1200 })],
  ["波乗り型", simulate({ interval: 330, jitter: 90, burstEvery: 7, pauseEvery: 9, pauseMs: 700 })],
  ["探検家型", simulate({ interval: 320, jitter: 110, errors: 8, backspaces: 9 })],
  ["巻き返し型", simulate({ interval: 420, jitter: 50, accel: 1.8 })],
  ["マイペース型", simulate({ interval: 430, jitter: 45 })],
];
for (const [expected, result] of cases) {
  console.log(`${expected}: cpm=${result.cpm} cv=${result.cv.toFixed(2)} burst=${result.burstRatio.toFixed(2)} ` +
    `pauses=${result.pauseCount} accel=${result.accel.toFixed(2)} -> ${result.type.name}`);
  assert.strictEqual(result.type.name, expected, `diagnose ${expected}`);
  for (const v of Object.values(result.scores)) assert.ok(v >= 0 && v <= 100);
}

console.log("typing-kuse self-test: all passed");
