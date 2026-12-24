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
console.log("ALL PASS");
