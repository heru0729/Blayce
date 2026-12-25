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
  // 神モードの自動選択は自動で消化される
  const auto = game.newWorld("real", "神モード", {});
  game.setGodMode(auto, true);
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

// --- 8項目追加分 ---
{
  // 7. 50か国
  const s50 = game.newWorld("real", "50か国");
  assert.strictEqual(s50.countries.length, 50);
  assert.strictEqual(new Set(s50.countries.map(c => c.id)).size, 50);
  // 1. 地図データ50か国分 + 領土移転
  global.window = {};
  require("../../assets/game/if-world-map-data.js");
  assert.strictEqual(Object.keys(global.window.IFW_MAP).length, 50);
  for (const c of s50.countries) assert.ok(global.window.IFW_MAP[c.id].length >= 1, c.id);
  // 地図の欠け・飛び散り防止: 背景国があり、全リングが表示範囲内・長い辺なし
  assert.ok(global.window.IFW_MAP_BG.length >= 100, "background countries");
  const allRings = [...Object.values(global.window.IFW_MAP).flat(), ...global.window.IFW_MAP_BG];
  for (const ring of allRings) {
    assert.ok(ring.length >= 3);
    ring.forEach((pt, i) => {
      const q = ring[(i + 1) % ring.length];
      assert.ok(pt[0] >= -180 && pt[0] <= 180 && pt[1] >= -58.2 && pt[1] <= 84, "in world view " + pt);
      assert.ok(Math.hypot(q[0] - pt[0], q[1] - pt[1]) <= 35, "no scattered edge " + pt + "->" + q);
    });
  }
  // アラスカ（アメリカ）とパタゴニア（アルゼンチン）が含まれている
  assert.ok(global.window.IFW_MAP.us.flat().some(p => p[0] < -150 && p[1] > 60), "alaska");
  assert.ok(global.window.IFW_MAP.ar.flat().some(p => p[1] < -50), "patagonia");
  assert.ok(global.window.IFW_MAP.nz.flat().some(p => p[1] < -45), "nz south island");
  game.transferTerritory(s50, "jp", "kr"); // krは自国領のみ→賠償
  s50.territory["tw"] = "kr";
  const tm = game.transferTerritory(s50, "jp", "kr");
  assert.ok(tm.includes("併合") && s50.territory["tw"] === "jp");
  assert.ok(game.countryAction(s50, "us", "invade"));
  // 2. 歴史モード各時代 + 歴史事件
  for (const era of [1900, 1945, 2000, 2026, 2050]) {
    const h = game.newWorld("real", "歴史" + era, { startYear: era, mode: "classic" });
    assert.strictEqual(h.year, era);
    for (let i = 0; i < 60; i++) {
      game.tickYear(h);
      if (h.pendingDecision) game.applyDecision(h, 1);
    }
    assert.strictEqual(h.year, era + 60);
    for (const c of h.countries) assert.ok(isFinite(c.gdp) && c.gdp > 0, era + " " + c.id);
  }
  const h1900 = game.newWorld("real", "1900", { startYear: 1900, mode: "classic" });
  for (let i = 0; i < 20; i++) { game.tickYear(h1900); if (h1900.pendingDecision) game.applyDecision(h1900, 0); }
  assert.ok(h1900.highlights.some(x => x.includes("第一次世界大戦")), "WWI event");
  // 3. 成り代わり: 選択肢を消化しながら人生を進める
  const av = game.newWorld("real", "人生", { avatar: true });
  assert.ok(av.avatar && av.avatar.alive);
  let choices = 0;
  for (let i = 0; i < 120 && av.avatar.alive; i++) {
    game.tickYear(av);
    if (av.pendingDecision) game.applyDecision(av, 0);
    if (av.avatar.pendingChoice) { assert.ok(game.applyAvatarChoice(av, choices % 3)); choices++; }
  }
  assert.ok(choices >= 3, "avatar choices " + choices);
  assert.ok(av.avatar.log.length >= 3);
  // 4. AI年代記フラグ（実AI呼び出しはUI側。ここでは発火条件）
  const ac = game.newWorld("real", "年代記", { aiChronicle: true });
  for (let i = 0; i < 10; i++) { game.tickYear(ac); if (ac.pendingDecision) game.applyDecision(ac, 0); }
  assert.strictEqual(ac.pendingChronicleYear, 2030);
  assert.ok(ac.chronicle.length >= 1);
  // 5. 分岐比較
  const a = game.newWorld("oil", "A");
  const b = JSON.parse(JSON.stringify(a));
  game.normalizeState(b);
  for (let i = 0; i < 30; i++) { game.tickYear(b); if (b.pendingDecision) game.applyDecision(b, 2); }
  const cmp = game.compareStates(a, b);
  assert.strictEqual(cmp.diff.year, 30);
  assert.ok(isFinite(cmp.diff.score) && cmp.b.territories >= 1);
  // 8. 大イベントと復興
  const d = game.newWorld("real", "災害");
  const gdpBefore = d.countries.find(c => c.id === "jp").gdp;
  const dmsg = game.triggerDisaster(d, "meteor", "jp", 1.2);
  assert.ok(dmsg.includes("隕石"));
  assert.ok(d.countries.find(c => c.id === "jp").gdp < gdpBefore);
  assert.strictEqual(d.activeDisasters.length, 1);
  assert.ok(d.pendingDecision && d.pendingDecision.kind === "復興");
  game.applyDecision(d, 0);
  const meteorYear = d.year;
  for (let i = 0; i < 12; i++) { game.tickYear(d); if (d.pendingDecision) game.applyDecision(d, 0); }
  assert.ok(!d.activeDisasters.some(x => x.type === "meteor" && x.year === meteorYear), "recovery done");
  const pmsg = game.triggerDisaster(d, "pandemic", null, 0.8);
  assert.ok(pmsg.includes("疫病"));
  // 旧セーブ（12か国）からの補完
  const old12 = game.newWorld("real", "旧12");
  old12.countries = old12.countries.slice(0, 12);
  delete old12.territory; delete old12.avatar; delete old12.activeDisasters; delete old12.aiChronicle;
  game.normalizeState(old12);
  assert.strictEqual(old12.countries.length, 50);
  assert.ok(old12.territory.jp === "jp" && old12.aiChronicle);
  console.log("8 additions: OK (avatar choices", choices, "/ avatar alive", av.avatar.alive, "age", av.avatar.age + ")");
}
// AI応答パース: フェンス付き・途切れ・前置き文でも生JSONを出さない
{
  const fs = require("fs");
  const workerSrc = fs.readFileSync(__dirname + "/worker/src/index.js", "utf8");
  const start = workerSrc.indexOf("// === AI応答パース");
  const end = workerSrc.indexOf("// === AI応答パースここまで ===");
  assert.ok(start >= 0 && end > start, "parser markers");
  const parseAiResponse = new Function(
    workerSrc.slice(start, end) + "\nreturn parseAiResponse;")();

  // ユーザー報告の再現: コードフェンス付きで effects の途中で切れている
  const truncated = "```json\n{\n  \"reply\": \"2029年、世界は衝撃的な変革を迎える。アメリカと中国が正式に軍事・経済同盟を結んだ。\",\n  \"effects\": [\n    {\"targetType\":\"country\",\"targetId\":\"us\",\"field\":\"military\",\"delta\":5},\n    {\"targetType\":\"country\",\"targetId\":\"cn\",\"field\":\"military\",\"delta\":5},\n    {\"ta";
  const r1 = parseAiResponse(truncated);
  assert.ok(r1.reply.includes("アメリカと中国"), "truncated reply: " + r1.reply);
  assert.ok(!r1.reply.includes("{") && !r1.reply.includes("effects"), "no raw json");
  assert.strictEqual(r1.effects.length, 2, "salvaged effects");
  assert.strictEqual(r1.effects[0].targetId, "us");

  // 正常なJSON
  const r2 = parseAiResponse(JSON.stringify({
    reply: "米中が同盟した。", effects: [{ targetType: "country", targetId: "us", field: "gdp", delta: 1 }],
    relations: [{ a: "us", b: "cn", type: "ally" }], events: ["米中同盟"],
    addCompany: null, addPerson: null,
  }));
  assert.strictEqual(r2.reply, "米中が同盟した。");
  assert.strictEqual(r2.relations[0].type, "ally");

  // 前置き文 + フェンス + 後置き文
  const r3 = parseAiResponse("承知しました。\n```json\n{\"reply\":\"日本で石油発見。\",\"effects\":[{\"targetType\":\"country\",\"targetId\":\"jp\",\"field\":\"gdp\",\"delta\":0.8}],\"relations\":[],\"events\":[\"油田発見\"]}\n```\n以上です。");
  assert.strictEqual(r3.reply, "日本で石油発見。");
  assert.strictEqual(r3.effects.length, 1);

  // reply文字列の途中で切れている
  const r4 = parseAiResponse("{\"reply\":\"世界は大きく変わり始めた。各地で");
  assert.ok(r4.reply.includes("世界は大きく"), "partial reply: " + r4.reply);
  assert.ok(!r4.reply.includes("{"));

  // 素の文章 / 空 / JSONらしくて読めないもの
  assert.strictEqual(parseAiResponse("世界が変わった。").reply, "世界が変わった。");
  assert.ok(parseAiResponse("").reply.length > 0);
  const r5 = parseAiResponse("{\"effects\":[{\"targetType\":");
  assert.ok(!r5.reply.includes("{"), "fallback no raw json");

  // クライアント側サニタイズも生JSONを出さない
  assert.ok(game.sanitizeReply(truncated).includes("アメリカと中国"));
  assert.ok(!game.sanitizeReply("{\"effects\":[]}").includes("{"));
  assert.strictEqual(game.sanitizeReply("普通の返答。"), "普通の返答。");

  // 簡易パーサーでも同盟/開戦が関係に反映される
  const s = game.newWorld("real", "同盟テスト");
  const lp = game.localParse(s, "アメリカと中国が同盟した");
  assert.ok(lp.relations.some((r) => r.type === "ally" && r.a === "us" && r.b === "cn"));
  game.applyEffects(s, lp);
  assert.ok(s.countries.find((c) => c.id === "us").allies.includes("cn"));
  const lp2 = game.localParse(s, "ロシアがウクライナに侵攻して戦争になった");
  assert.ok(lp2.relations.some((r) => r.type === "war"));
  console.log("ai response parse: OK");
}
// みんなのIF: テーマ抽出（指示文は保存せずテーマ名だけ）・共有テキスト整形・共有ON/OFF
{
  const fs = require("fs");
  const workerSrc = fs.readFileSync(__dirname + "/worker/src/index.js", "utf8");
  const start = workerSrc.indexOf("// === みんなのIF");
  const end = workerSrc.indexOf("// === みんなのIFここまで ===");
  assert.ok(start >= 0 && end > start, "everyone markers");
  const { extractThemes, cleanSharedText, validateRanking } = new Function(
    workerSrc.slice(start, end) + "\nreturn { extractThemes, cleanSharedText, validateRanking };")();

  assert.deepStrictEqual(extractThemes("日本で石油が発見された"), ["石油・資源", "日本"]);
  assert.ok(extractThemes("魔法学校でドラゴンと暮らす").includes("魔法・ファンタジー"));
  assert.ok(extractThemes("AIが自我を持って宇宙へ行く").includes("AI・ロボット"));
  assert.ok(extractThemes("AIが自我を持って宇宙へ行く").includes("宇宙"));
  assert.deepStrictEqual(extractThemes("特に何も起きない"), []);
  // 1指示あたり最大3テーマ
  assert.ok(extractThemes("日本で石油と魔法と恐竜と宇宙と猫").length <= 3);
  // 個人情報っぽいものは共有テキストに残らない
  assert.ok(!cleanSharedText("連絡先 test@example.com です", 40).includes("@"));
  assert.ok(!cleanSharedText("https://example.com/secret を見て", 40).includes("http"));
  assert.ok(!cleanSharedText("電話 090-1234-5678", 40).includes("090"));
  assert.ok(!cleanSharedText("<script>alert(1)</script>", 40).includes("<"));
  assert.ok(!cleanSharedText("死ね", 40).includes("死ね"));
  // 世界名は共有を選んだ場合だけ保存される
  const shared = validateRanking({ name: "テスト", score: 100, years: 10, divergence: 5, rank: "B", share: true, title: "魔法の世界" });
  assert.strictEqual(shared.title, "魔法の世界");
  const unshared = validateRanking({ name: "テスト", score: 100, years: 10, divergence: 5, rank: "B", share: false, title: "秘密の世界" });
  assert.strictEqual(unshared.title, "");
  const legacy = validateRanking({ name: "テスト", score: 100, years: 10, divergence: 5, rank: "B", title: "旧形式" });
  assert.strictEqual(legacy.title, "", "share未指定は非共有");
  // スコア上限チェック維持
  assert.strictEqual(validateRanking({ score: 999999, years: 1, divergence: 0 }), null);
  assert.strictEqual(validateRanking({ score: 50000, years: 1, divergence: 0 }), null);
  assert.strictEqual(validateRanking({ score: 100, years: 10, divergence: 5, god: true }).god, 1);
  assert.strictEqual(validateRanking({ score: 100, years: 10, divergence: 5 }).god, 0);
  console.log("everyone IF themes/share: OK");
}
console.log("ALL PASS");

// 機能追加: 世界システム・設定・旧セーブ互換
{
  const s = game.newWorld("space", "世界システム");
  game.normalizeState(s);
  assert.ok(s.settings && s.settings.labels === true && s.settings.palette === "normal");
  assert.ok(s.world && isFinite(s.world.climate) && isFinite(s.world.space));
  for (const c of s.countries) {
    assert.ok(c.language && c.religion && c.resourceType, c.id + " culture");
    assert.ok(Math.abs(c.ageGroups.reduce((a,b)=>a+b,0) - 100) < 0.01, c.id + " ageGroups");
    assert.ok(isFinite(c.resources) && isFinite(c.trade) && isFinite(c.climateRisk));
  }
  const climate0 = s.world.climate;
  for (let i = 0; i < 80; i++) { game.tickYear(s); if (s.pendingDecision) game.applyDecision(s, 0); }
  assert.ok(s.world.climate >= 0 && s.world.climate <= 6 && s.world.space > 18);
  assert.ok(s.world.techUnlocked.length >= 1, "tech tree " + s.world.techUnlocked);
  assert.ok(s.companies.every(co => co.rivalId !== co.id));
  assert.ok(s.people.every(p => Array.isArray(p.relations)));
  // 決断頻度設定が次回決断年に反映される
  const f = game.newWorld("real", "頻度");
  f.settings.decisionFreq = "often"; f.pendingDecision = game.makeDecision(f);
  game.applyDecision(f, 0);
  assert.ok(f.nextDecisionYear - f.year <= 5, "often freq");
  // 旧セーブ（新フィールドなし）補完
  const old = game.newWorld("real", "旧2");
  delete old.settings; delete old.world;
  old.countries.forEach(c => { delete c.language; delete c.ageGroups; delete c.resources; });
  game.normalizeState(old);
  assert.ok(old.settings && old.world && old.countries[0].language && old.countries[0].ageGroups.length === 3);
  console.log("world systems/settings: OK (climate", climate0, "->", s.world.climate.toFixed(2), "/ space", Math.round(s.world.space), "/ tech", s.world.techUnlocked.join(",") + ")");
}
console.log("ALL PASS (extended)");

// 神モード（設定でカスタム）
{
  // 開始時から神モード: 決断も人生の岐路も自動選択され、時間は止まらない
  const g = game.newWorld("real", "神モード", { godMode: true, avatar: true });
  assert.ok(game.isGodMode(g) && game.autoDecisionOn(g) && game.autoAvatarOn(g));
  for (let i = 0; i < 120; i++) {
    game.tickYear(g);
    assert.strictEqual(g.pendingDecision, null, "decision auto-resolved " + g.year);
    assert.ok(!g.avatar || !g.avatar.pendingChoice, "avatar auto-resolved " + g.year);
  }
  assert.strictEqual(g.year, 2146);
  assert.ok(g.autoLog.length >= 5, "auto log " + g.autoLog.length);
  assert.ok(g.news.some(n => n.text.includes("神モード自動選択")), "auto news visible");
  assert.ok(g.autoLog.every(l => l.title && l.label));

  // カスタム: 決断は自分で選ぶ / 人生は自動、のように個別に切れる
  const c = game.newWorld("real", "カスタム", { godMode: true, avatar: true });
  c.god.autoDecision = false;
  game.normalizeState(c);
  assert.ok(game.isGodMode(c) && !game.autoDecisionOn(c) && game.autoAvatarOn(c));
  let sawPending = false;
  for (let i = 0; i < 40 && !sawPending; i++) {
    game.tickYear(c);
    assert.ok(!c.avatar || !c.avatar.pendingChoice, "avatar still auto");
    if (c.pendingDecision) sawPending = true;
  }
  assert.ok(sawPending, "manual decision appears when autoDecision off");
  // 自動選択ONに戻すと待ちが消化される
  c.god.autoDecision = true;
  const msgs = game.resolvePendingAuto(c);
  assert.ok(msgs.length >= 1 && c.pendingDecision === null);

  // 傾向で重みが変わる（平和寄りは同盟・幸福を、カオスは対立を選びやすい）
  const w = game.newWorld("real", "傾向", { godMode: true });
  const pc = w.countries.find(x => x.id === w.playerCountry);
  const fake = { kind: "外交", title: "テスト", choices: [
    { label: "同盟", effects: [{ t: "ally", a: pc.id, b: "us" }, { t: "stat", id: pc.id, field: "happy", delta: 5 }] },
    { label: "対立", effects: [{ t: "rival", a: pc.id, b: "us" }, { t: "stat", id: pc.id, field: "military", delta: 7 }] },
  ] };
  w.god.tendency = "peace";
  const peaceW = game.decisionWeights(w, fake);
  assert.ok(peaceW[0] > peaceW[1] * 3, "peace weights " + peaceW);
  w.god.tendency = "chaos";
  const chaosW = game.decisionWeights(w, fake);
  assert.ok(chaosW[1] > peaceW[1], "chaos rival weight up");
  w.god.tendency = "growth";
  const growthFake = { kind: "経済", title: "テスト", choices: [
    { label: "技術投資", effects: [{ t: "stat", id: pc.id, field: "tech", delta: 6 }, { t: "gdp", id: pc.id, ratio: 0.03 }] },
    { label: "様子見", effects: [{ t: "gdp", id: pc.id, ratio: -0.04 }] },
  ] };
  const growthW = game.decisionWeights(w, growthFake);
  assert.ok(growthW[0] > growthW[1] * 2, "growth weights " + growthW);

  // 神の介入: 指標直接編集
  const jp = g.countries.find(x => x.id === "jp");
  jp.tech = 50; const techBefore = jp.tech, gdpBefore = jp.gdp;
  assert.ok(game.godEditStat(g, "jp", "tech", 10).includes("神の介入"));
  assert.ok(jp.tech > techBefore);
  assert.ok(game.godEditStat(g, "jp", "gdp", 0.25));
  assert.ok(jp.gdp > gdpBefore);
  assert.strictEqual(game.godEditStat(g, "jp", "evil", 10), null);
  assert.strictEqual(game.godEditStat(g, "xx", "tech", 10), null);

  // 災害発動でも復興決断は自動消化される
  const d = game.newWorld("real", "神災害", { godMode: true });
  game.triggerDisaster(d, "meteor", d.playerCountry, 1.0);
  assert.strictEqual(d.pendingDecision, null, "recovery decision auto-resolved");
  assert.ok(d.autoLog.some(l => l.kind === "復興"));

  // 歴史決断も自動消化（1900年開始でWWIを跨ぐ）
  const h = game.newWorld("real", "神歴史", { godMode: true, startYear: 1900, mode: "classic" });
  for (let i = 0; i < 30; i++) { game.tickYear(h); assert.strictEqual(h.pendingDecision, null); }
  assert.ok(h.autoLog.some(l => l.kind === "歴史"), "history decision auto");

  // 旧セーブ: autoDecisions=true は神モードONとして引き継がれる
  const old = game.newWorld("real", "旧おまかせ");
  delete old.god; delete old.autoLog; old.autoDecisions = true;
  game.normalizeState(old);
  assert.ok(game.isGodMode(old) && game.autoDecisionOn(old) && Array.isArray(old.autoLog));
  // 神モードOFFの旧セーブはOFFのまま
  const old2 = game.newWorld("real", "旧通常");
  delete old2.god; old2.autoDecisions = false;
  game.normalizeState(old2);
  assert.ok(!game.isGodMode(old2));
  // setGodMode ONで待ちが消化され、OFFで通常に戻る
  const t = game.newWorld("real", "切替", { avatar: true });
  t.pendingDecision = game.makeDecision(t);
  game.avatarChoice(t);
  assert.ok(t.pendingDecision && t.avatar.pendingChoice);
  const resolved = game.setGodMode(t, true);
  assert.ok(resolved.length === 2 && !t.pendingDecision && !t.avatar.pendingChoice);
  game.setGodMode(t, false);
  assert.ok(!game.isGodMode(t) && !game.autoDecisionOn(t));
  console.log("god mode (unified): OK (autoLog", g.autoLog.length, "/ year", g.year + ")");
}
console.log("ALL PASS (god mode)");
// 神モード（設定カスタム・直接介入）
{
  // OFFでは自動選択も介入も効かない
  const off = game.newWorld("real", "神OFF");
  assert.strictEqual(game.isGodMode(off), false);
  assert.strictEqual(game.godEdit(off, "country", "jp", "gdp", 99), null);
  assert.strictEqual(game.godVoice(off, "聞こえるか"), null);

  // ON + 自動選択: 決断・人生の岐路で時間が止まらない
  const s = game.newWorld("real", "神", { godMode: true, avatar: true });
  assert.strictEqual(game.isGodMode(s), true);
  assert.strictEqual(game.autoDecisionOn(s), true);
  for (let i = 0; i < 60; i++) {
    game.tickYear(s);
    assert.strictEqual(s.pendingDecision, null, "decision auto-resolved " + s.year);
    assert.ok(!s.avatar.pendingChoice, "avatar auto-resolved " + s.year);
  }
  assert.ok(s.autoLog.length >= 3, "auto log " + s.autoLog.length);
  assert.ok(s.news.some((n) => n.text.includes("神モード自動選択")));

  // カスタム: 自動選択OFFなら決断で止まる。編集許可OFFなら介入できない
  const custom = game.newWorld("real", "カスタム", { godMode: true });
  custom.god.autoDecision = false; custom.god.editStats = false;
  game.normalizeState(custom);
  assert.strictEqual(game.autoDecisionOn(custom), false);
  assert.strictEqual(game.godEdit(custom, "country", "jp", "gdp", 99), null);
  let stopped = false;
  for (let i = 0; i < 40 && !stopped; i++) { game.tickYear(custom); stopped = !!custom.pendingDecision; }
  assert.ok(stopped, "manual decision stops time");
  // 傾向が重み付けに効く（平和寄りは対立選択を嫌う）
  const crisis = { choices: [
    { label: "対話", effects: [{ t: "stat", id: "jp", field: "stability", delta: 4 }] },
    { label: "牽制", effects: [{ t: "stat", id: "jp", field: "military", delta: 7 }, { t: "rival", a: "jp", b: "cn" }] },
  ] };
  custom.god.tendency = "peace";
  const wPeace = game.decisionWeights(custom, crisis);
  assert.ok(wPeace[0] > wPeace[1], "peace tendency weights");
  custom.god.tendency = "chaos";
  const wChaos = game.decisionWeights(custom, crisis);
  assert.ok(wChaos[1] > wPeace[1], "chaos tendency weights");

  // 直接編集（国・会社・人物）とクランプ、神マーク
  const jp = s.countries.find((c) => c.id === "jp");
  assert.ok(game.godEdit(s, "country", "jp", "gdp", 50).includes("神の介入"));
  assert.strictEqual(jp.gdp, 50);
  game.godEdit(s, "country", "jp", "happy", 999);
  assert.strictEqual(jp.happy, 100);
  assert.strictEqual(game.godEdit(s, "country", "jp", "evil", 1), null);
  assert.ok(game.godEdit(s, "company", "nova", "cap", 9));
  assert.ok(game.godEdit(s, "person", "p1", "influence", 120));
  assert.strictEqual(s.god.used, true);

  // 会社・人物の作成と削除（最後の1つは消せない）
  const co = game.godAddCompany(s, { name: "神社", sector: "神業", country: "jp" });
  assert.ok(co && s.companies.some((x) => x.id === co.id));
  assert.ok(game.godRemoveCompany(s, co.id));
  assert.ok(!s.companies.some((x) => x.id === co.id));
  const pp = game.godAddPerson(s, { name: "神様", role: "神", country: "jp" });
  assert.ok(pp && game.godRemovePerson(s, pp.id));

  // 関係変更（同盟/対立/戦争/和平）と領土（併合/独立）
  assert.ok(game.godRelation(s, "us", "cn", "ally"));
  assert.ok(s.countries.find((c) => c.id === "us").allies.includes("cn"));
  assert.ok(game.godRelation(s, "us", "cn", "war"));
  assert.ok(s.countries.find((c) => c.id === "us").rivals.includes("cn"));
  assert.ok(!s.countries.find((c) => c.id === "us").allies.includes("cn"));
  assert.ok(game.godRelation(s, "us", "cn", "peace"));
  assert.ok(!s.countries.find((c) => c.id === "us").rivals.includes("cn"));
  assert.strictEqual(game.godRelation(s, "us", "us", "ally"), null);
  assert.ok(game.godTerritory(s, "tw", "jp"));
  assert.strictEqual(s.territory["tw"], "jp");
  assert.ok(game.godTerritory(s, "tw", "tw").includes("独立"));
  assert.strictEqual(s.territory["tw"], "tw");

  // 災害発動と停止（許可OFFでは効かない）
  const dmsg = game.godDisaster(s, "meteor", "jp");
  assert.ok(dmsg.includes("隕石") && s.activeDisasters.length >= 1);
  assert.strictEqual(s.pendingDecision, null, "recovery decision auto-resolved in god mode");
  assert.ok(game.godStopDisasters(s));
  assert.strictEqual(s.activeDisasters.length, 0);
  s.god.disasters = false;
  assert.strictEqual(game.godDisaster(s, "quake", "jp"), null);
  s.god.disasters = true;

  // 世界全体（GDP一括・技術解放・気候・宇宙・貿易）と時間ジャンプ（前後・許可OFF）
  const gdpBefore = s.countries.reduce((a, c) => a + c.gdp, 0);
  assert.ok(game.godWorld(s, "gdp-scale", 1.5));
  assert.ok(Math.abs(s.countries.reduce((a, c) => a + c.gdp, 0) - gdpBefore * 1.5) < 0.01);
  assert.ok(game.godWorld(s, "unlock-tech", "all"));
  assert.strictEqual(s.world.techUnlocked.length, game.TECH_TREE.length);
  assert.strictEqual(game.godWorld(s, "unlock-tech", "all"), null);
  assert.ok(game.godWorld(s, "climate", 0.5));
  assert.strictEqual(s.world.climate, 0.5);
  assert.ok(game.godWorld(s, "space", 100) && s.world.space === 100);
  assert.ok(game.godWorld(s, "trade", 200) && s.world.tradeVolume === 200);
  const yearBefore = s.year;
  assert.ok(game.godWorld(s, "jump-year", yearBefore + 30));
  assert.strictEqual(s.year, yearBefore + 30);
  assert.ok(game.godWorld(s, "jump-year", 2000));
  assert.strictEqual(s.year, 2000);
  s.god.timeJump = false;
  assert.strictEqual(game.godWorld(s, "jump-year", 2100), null);
  s.god.timeJump = true;

  // 神の声
  assert.ok(game.godVoice(s, "平和であれ").includes("神の声"));
  assert.ok(s.news.some((n) => n.text.includes("平和であれ")));

  // 旧セーブ（godなし・決断おまかせON）から神モードへ引き継ぎ
  const legacy = game.newWorld("real", "旧おまかせ");
  delete legacy.god; legacy.autoDecisions = true;
  game.normalizeState(legacy);
  assert.strictEqual(game.isGodMode(legacy), true);
  assert.strictEqual(game.autoDecisionOn(legacy), true);
  const legacy2 = game.newWorld("real", "旧通常");
  delete legacy2.god; legacy2.autoDecisions = false;
  game.normalizeState(legacy2);
  assert.strictEqual(game.isGodMode(legacy2), false);
  assert.ok(legacy2.god.tendency === "balanced" && legacy2.god.editStats === true);
  console.log("god mode: OK (autoLog", s.autoLog.length, "/ year", s.year + ")");
}
console.log("ALL PASS (god)");

// ---- 地方・県/州・市・鉄道 ----
{
  const fs = require("fs");
  const path = require("path");
  function loadAdmin1(scope) {
    const file = path.join(__dirname, "../../assets/game/admin1", scope + ".js");
    const window = {};
    eval(fs.readFileSync(file, "utf8").replace(/^window\./gm, "window."));
    return window.IFW_ADMIN1[scope];
  }
  // 日本モード
  const jpUnits = loadAdmin1("jp");
  assert.strictEqual(jpUnits.length, 47);
  const js = game.newWorld("real", "日本テスト", { scope: "jp", units: jpUnits });
  assert.strictEqual(js.scope, "jp");
  assert.strictEqual(js.countries.length, 47);
  assert.ok(js.cities.length >= 60, "cities " + js.cities.length);
  assert.ok(js.railways.length >= 8, "initial railways");
  assert.ok(js.railways.some((r) => r.name.includes("東海道新幹線")));
  const regions = game.regionAggregates(js);
  assert.strictEqual(regions.length, 8);
  assert.strictEqual(regions.reduce((a, r) => a + r.count, 0), 47);
  assert.ok(game.regionAction(js, "kanto", "invest"));
  assert.ok(game.cityAction(js, "city-東京", "festival"));
  for (let i = 0; i < 60; i++) game.tickYear(js);
  assert.ok(js.countries.every((c) => isFinite(c.gdp) && isFinite(c.pop) && c.pop > 0));
  assert.ok(js.railways[0].users > 0, "rail users after ticks");
  // 鉄道建設（通常: 予算と工期）
  const budgetBefore = js.budget;
  const rail = game.buildRailway(js, "city-東京", "city-大阪", { type: "maglev", name: "リニア中央新幹線" });
  assert.ok(rail && rail.dist > 300 && rail.cost > 0);
  assert.ok(js.budget < budgetBefore);
  assert.strictEqual(game.buildRailway(js, "city-東京", "city-大阪", {}), null, "duplicate rejected");
  for (let i = 0; i < 5 && rail.status === "building"; i++) game.tickYear(js);
  assert.strictEqual(rail.status, "open");
  assert.ok(game.addRailStop(js, rail.id, "city-名古屋"));
  assert.ok(game.railDemand(js, rail).users > 0);
  assert.ok(game.abolishRailway(js, rail.id));
  // 神モード無料即時
  game.setGodMode(js, true);
  const godBudget = js.budget;
  const godRail = game.buildRailway(js, "city-札幌", "city-那覇", { type: "maglev", god: true });
  assert.ok(godRail && godRail.status === "open" && js.budget === godBudget);
  // チャット簡易パース
  const parsed = game.localParse(js, "東京と大阪をリニアで結んで");
  assert.strictEqual(parsed.railways.length, 1);
  assert.strictEqual(parsed.railways[0].type, "maglev");
  // 全50か国の区画データと開始
  const scopes = fs.readdirSync(path.join(__dirname, "../../assets/game/admin1"))
    .filter((f) => f.endsWith(".js")).map((f) => f.replace(".js", ""));
  assert.strictEqual(scopes.length, 50);
  for (const scope of scopes) {
    const units = loadAdmin1(scope);
    assert.ok(units.length >= 3, scope + " units " + units.length);
    const s = game.newWorld("real", scope + "テスト", { scope, units });
    assert.strictEqual(s.scope, scope);
    assert.strictEqual(s.countries.length, units.length);
    assert.ok(s.cities.length >= 3);
    assert.ok(s.railways.length >= 1, scope + " railways");
    for (let i = 0; i < 12; i++) game.tickYear(s);
    assert.ok(s.countries.every((c) => isFinite(c.gdp) && isFinite(c.pop)));
  }
  // 世界モード鉄道 + 旧セーブ互換
  const w = game.newWorld("real", "世界テスト");
  assert.strictEqual(w.scope, "world");
  assert.ok(w.railways.length >= 8);
  const oldSave = JSON.parse(JSON.stringify(w));
  delete oldSave.scope; delete oldSave.cities; delete oldSave.railways; delete oldSave.budget;
  oldSave.countries = oldSave.countries.slice(0, 12); // 旧12か国セーブ
  game.normalizeState(oldSave);
  assert.strictEqual(oldSave.countries.length, 50);
  assert.ok(oldSave.railways.length >= 8 && oldSave.budget != null);
  for (let i = 0; i < 20; i++) game.tickYear(oldSave);
  console.log("scope/railway: OK (jp cities", js.cities.length, "/ scopes", scopes.length + ")");
}
console.log("ALL PASS (scope/railway)");
