// IF世界シミュレーターのコアロジック自己テスト: node self-test.cjs
const assert = require("assert");
const game = require("../../assets/game/if-world.js");

// 全プリセットで世界が作れて50年進む
for (const preset of game.PRESETS) {
  const s = game.newWorld(preset.id, preset.title);
  assert.strictEqual(s.year, 2026);
  assert.ok(s.countries.length >= 12 && s.companies.length >= 12 && s.people.length >= 10);
  for (let i = 0; i < 50; i++) game.tickYear(s);
  assert.strictEqual(s.year, 2076);
  assert.strictEqual(s.history.length, 51);
  for (const c of s.countries) {
    assert.ok(isFinite(c.gdp) && c.gdp > 0, preset.id + " gdp");
    assert.ok(c.happy >= 0 && c.happy <= 100);
  }
  for (const co of s.companies) assert.ok(isFinite(co.cap) && co.cap > 0);
  assert.ok(s.news.length > 0);
}
console.log("presets + 50yr tick: OK");

// 操作ボタン
{
  const s = game.newWorld("oil", "石油");
  const jpBefore = s.countries.find((c) => c.id === "jp").tech;
  assert.ok(game.countryAction(s, "jp", "invest-tech"));
  assert.ok(s.countries.find((c) => c.id === "jp").tech > jpBefore);
  assert.ok(game.countryAction(s, "kr", "ally-jp"));
  assert.ok(s.countries.find((c) => c.id === "jp").allies.includes("kr"));
  const nCo = s.companies.length;
  assert.ok(game.companyAction(s, "nova", "acquire"));
  assert.strictEqual(s.companies.length, nCo - 1);
  assert.ok(game.personAction(s, "p1", "startup"));
  assert.strictEqual(s.companies.length, nCo);
  assert.strictEqual(game.countryAction(s, "xx", "invest-tech"), null);
  console.log("actions: OK");
}

// AI効果の適用（モック）とクランプ
{
  const s = game.newWorld("real", "テスト");
  const applied = game.applyEffects(s, {
    effects: [
      { targetType: "country", targetId: "jp", field: "gdp", delta: 1.5 },
      { targetType: "country", targetId: "jp", field: "happy", delta: 999 }, // クランプされる
      { targetType: "company", targetId: "nova", field: "cap", delta: -999 }, // 下限
      { targetType: "country", targetId: "nope", field: "gdp", delta: 5 }, // 無視
      { targetType: "country", targetId: "jp", field: "evil", delta: 5 }, // 無視
    ],
    relations: [{ a: "us", b: "cn", type: "ally" }],
    events: ["米中が歴史的和解"],
    addCompany: { name: "テスト社", sector: "AI", country: "jp", cap: 0.3, innovation: 90 },
    addPerson: { name: "テスト太郎", role: "革命家", country: "jp", age: 30, influence: 80 },
  });
  assert.ok(applied.length >= 5);
  const jp = s.countries.find((c) => c.id === "jp");
  assert.ok(jp.happy <= 130 && jp.gdp > 4.2);
  assert.ok(s.companies.find((c) => c.id === "nova").cap >= 0.01);
  assert.ok(s.countries.find((c) => c.id === "us").allies.includes("cn"));
  assert.ok(s.companies.some((c) => c.name === "テスト社"));
  assert.ok(s.people.some((p) => p.name === "テスト太郎"));
  assert.ok(s.news.some((n) => n.text.includes("歴史的和解")));
  console.log("applyEffects mock: OK");
}

// 簡易パーサー（AIなしフォールバック）
{
  const s = game.newWorld("real", "テスト");
  const r = game.localParse(s, "日本で石油が発見された");
  assert.ok(r.effects.some((e) => e.targetId === "jp"));
  game.applyEffects(s, r);
  const r2 = game.localParse(s, "アメリカで戦争が始まった");
  assert.ok(r2.effects.some((e) => e.targetId === "us" && e.delta < 0));
  console.log("localParse: OK");
}

// 状態サマリーがWorkerに送れる大きさ
{
  const s = game.newWorld("ai", "AI");
  const summary = JSON.stringify(game.stateSummary(s));
  assert.ok(summary.length < 6000, "summary " + summary.length);
  console.log("stateSummary size:", summary.length);
}
// モチーフ改良: モード/治める国/時代/市民/決断/年代記/スコア/今日のお題
{
  const classic = game.newWorld("real", "クラシック", { mode: "classic", playerCountry: "de", startYear: 2026 });
  assert.strictEqual(classic.mode, "classic");
  assert.strictEqual(classic.playerCountry, "de");
  assert.strictEqual(classic.citizens.length, 4);
  const future = game.newWorld("real", "近未来", { startYear: 2050 });
  assert.strictEqual(future.year, 2050);
  assert.ok(future.countries[0].tech > 88);
  for (let i = 0; i < 60; i++) {
    game.tickYear(classic);
    if (classic.pendingDecision) {
      const msg = game.applyDecision(classic, 0);
      assert.ok(msg && msg.includes("決断"));
      assert.strictEqual(classic.pendingDecision, null);
    }
  }
  assert.ok(classic.chronicle.length >= 5, "chronicle " + classic.chronicle.length);
  assert.ok(classic.births > 0 && classic.deaths > 0);
  assert.strictEqual(classic.citizens.length, 4);
  for (const cz of classic.citizens) assert.ok(cz.age >= 0 && cz.age <= 130);
  const ws = game.worldScore(classic);
  assert.ok(isFinite(ws.score) && ws.score >= 0 && "SABCD".includes(ws.rank));
  assert.ok(game.divergence(classic) >= 0);
  // おまかせ決断は自動で消化される
  const auto = game.newWorld("real", "おまかせ", {});
  auto.autoDecisions = true;
  for (let i = 0; i < 40; i++) game.tickYear(auto);
  assert.strictEqual(auto.pendingDecision, null);
  // 今日のお題は日付で決定的
  assert.strictEqual(game.dailyIf("2026-12-25"), game.dailyIf("2026-12-25"));
  assert.ok(game.DAILY_IFS.includes(game.dailyIf("2027-1-1")));
  // 旧セーブの補完
  const old = game.newWorld("real", "旧");
  delete old.citizens; delete old.goals; delete old.baseline; delete old.mode;
  game.normalizeState(old);
  assert.strictEqual(old.citizens.length, 4);
  assert.ok(old.goals.length >= 5 && old.baseline);
  console.log("motif improvements: OK (score", ws.score, ws.rank, "/ divergence", ws.divergence + ")");
}
console.log("ALL PASS");
