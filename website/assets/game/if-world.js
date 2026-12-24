"use strict";
/* IF世界シミュレーター — Blayceゲーム研究所
   世界シミュレーション本体はブラウザ内で完結。チャット指示だけ
   Cloudflare Worker (Workers AI 無料枠) に送り、構造化された変更を受け取る。
   AIが使えない日は簡易パーサーで指示を部分適用し、世界は動き続ける。 */
(function () {
  var WORKER_URL = "https://blayce-if-world.chantesub0729.workers.dev";
  var SAVE_KEY = "blayce.ifWorld.v1";

  // ---------- 初期データ（国は実在、会社・人物は架空） ----------
  function baseCountries() {
    return [
      { id: "jp", name: "日本", flag: "🇯🇵", pop: 124, gdp: 4.2, military: 55, tech: 88, happy: 62, stability: 85, allies: ["us"], rivals: ["cn", "ru"] },
      { id: "us", name: "アメリカ", flag: "🇺🇸", pop: 335, gdp: 27.4, military: 98, tech: 95, happy: 64, stability: 70, allies: ["jp", "gb", "de"], rivals: ["cn", "ru"] },
      { id: "cn", name: "中国", flag: "🇨🇳", pop: 1410, gdp: 17.8, military: 90, tech: 86, happy: 58, stability: 72, allies: ["ru"], rivals: ["us", "jp", "in"] },
      { id: "in", name: "インド", flag: "🇮🇳", pop: 1430, gdp: 3.6, military: 72, tech: 74, happy: 57, stability: 66, allies: [], rivals: ["cn"] },
      { id: "de", name: "ドイツ", flag: "🇩🇪", pop: 84, gdp: 4.5, military: 58, tech: 90, happy: 68, stability: 82, allies: ["us", "fr"], rivals: ["ru"] },
      { id: "gb", name: "イギリス", flag: "🇬🇧", pop: 68, gdp: 3.3, military: 66, tech: 89, happy: 66, stability: 76, allies: ["us", "fr"], rivals: ["ru"] },
      { id: "fr", name: "フランス", flag: "🇫🇷", pop: 68, gdp: 3.0, military: 70, tech: 87, happy: 65, stability: 74, allies: ["de", "gb"], rivals: ["ru"] },
      { id: "ru", name: "ロシア", flag: "🇷🇺", pop: 144, gdp: 2.0, military: 88, tech: 72, happy: 52, stability: 58, allies: ["cn"], rivals: ["us", "de", "jp"] },
      { id: "br", name: "ブラジル", flag: "🇧🇷", pop: 216, gdp: 2.2, military: 48, tech: 66, happy: 63, stability: 60, allies: [], rivals: [] },
      { id: "kr", name: "韓国", flag: "🇰🇷", pop: 52, gdp: 1.7, military: 68, tech: 91, happy: 60, stability: 78, allies: ["us"], rivals: [] },
      { id: "au", name: "オーストラリア", flag: "🇦🇺", pop: 26, gdp: 1.7, military: 52, tech: 84, happy: 74, stability: 86, allies: ["us", "jp"], rivals: [] },
      { id: "ng", name: "ナイジェリア", flag: "🇳🇬", pop: 224, gdp: 0.4, military: 40, tech: 48, happy: 55, stability: 50, allies: [], rivals: [] }
    ];
  }
  function baseCompanies() {
    return [
      { id: "sakura", name: "サクラ重工", sector: "製造・ロボット", country: "jp", cap: 0.42, innovation: 82, mood: 55 },
      { id: "hinata", name: "ヒナタ半導体", sector: "半導体", country: "jp", cap: 0.65, innovation: 90, mood: 60 },
      { id: "nova", name: "NovaMind", sector: "AI", country: "us", cap: 2.8, innovation: 97, mood: 70 },
      { id: "orbital", name: "OrbitalWorks", sector: "宇宙", country: "us", cap: 0.9, innovation: 93, mood: 65 },
      { id: "peach", name: "PeachPhone", sector: "スマホ", country: "us", cap: 3.1, innovation: 88, mood: 62 },
      { id: "dragon", name: "龍芯科技", sector: "半導体・AI", country: "cn", cap: 1.2, innovation: 89, mood: 58 },
      { id: "volt", name: "VoltAuto", sector: "EV", country: "de", cap: 0.8, innovation: 85, mood: 57 },
      { id: " Thames".trim(), name: "ThamesBank", sector: "金融", country: "gb", cap: 0.55, innovation: 70, mood: 52 },
      { id: "samba", name: "SambaFoods", sector: "食品", country: "br", cap: 0.18, innovation: 60, mood: 59 },
      { id: "han", name: "ハン電子", sector: "家電・半導体", country: "kr", cap: 0.95, innovation: 91, mood: 61 },
      { id: "desert", name: "DesertSolar", sector: "エネルギー", country: "au", cap: 0.22, innovation: 84, mood: 63 },
      { id: "lagos", name: "LagosPay", sector: "フィンテック", country: "ng", cap: 0.09, innovation: 80, mood: 66 }
    ];
  }
  function basePeople() {
    return [
      { id: "p1", name: "高嶺 葵", role: "日本の首相", country: "jp", age: 54, influence: 78, wealth: 0.02 },
      { id: "p2", name: "ジャック・ホール", role: "アメリカ大統領", country: "us", age: 61, influence: 95, wealth: 0.4 },
      { id: "p3", name: "李 文華", role: "中国の指導者", country: "cn", age: 68, influence: 93, wealth: 0.1 },
      { id: "p4", name: "ミラ・ノヴァク", role: "NovaMind CEO", country: "us", age: 43, influence: 88, wealth: 18 },
      { id: "p5", name: "佐藤 健一", role: "ヒナタ半導体 社長", country: "jp", age: 58, influence: 64, wealth: 0.8 },
      { id: "p6", name: "アマラ・オカフォ", role: "LagosPay 創業者", country: "ng", age: 34, influence: 57, wealth: 0.5 },
      { id: "p7", name: "エレナ・ヴォルフ", role: "VoltAuto CEO", country: "de", age: 49, influence: 62, wealth: 1.2 },
      { id: "p8", name: "アルジュン・メータ", role: "インドの首相", country: "in", age: 66, influence: 82, wealth: 0.05 },
      { id: "p9", name: "ユキ・タナカ", role: "宇宙飛行士・起業家", country: "jp", age: 38, influence: 71, wealth: 0.3 },
      { id: "p10", name: "オリバー・グレイ", role: "ThamesBank 会長", country: "gb", age: 72, influence: 59, wealth: 2.4 }
    ];
  }

  var PRESETS = [
    { id: "real", icon: "🌍", title: "現実の世界から", desc: "2026年の世界をそのまま進める",
      apply: function () {} },
    { id: "oil", icon: "🛢️", title: "日本で石油発見", desc: "日本近海で巨大油田が見つかった世界",
      apply: function (s) { var jp = find(s.countries, "jp"); jp.gdp *= 1.35; jp.military += 8; jp.happy += 6;
        addNews(s, "日本近海で巨大油田を発見。エネルギー自給率が一気に跳ね上がる"); } },
    { id: "dino", icon: "🦖", title: "恐竜が絶滅しなかった", desc: "人類と恐竜が共存する世界",
      apply: function (s) { s.flags.dino = true;
        s.companies.push({ id: "dino-park", name: "ディノパーク観光", sector: "観光・恐竜", country: "jp", cap: 0.3, innovation: 75, mood: 72 });
        s.countries.forEach(function (c) { c.happy += 4; c.military -= 5; });
        addNews(s, "恐竜保護区への観光客が過去最高を記録。人と恐竜の共存が日常に"); } },
    { id: "magic", icon: "🪄", title: "魔法が使える世界", desc: "ある日、全人類が魔法を使えるようになった",
      apply: function (s) { s.flags.magic = true;
        s.countries.forEach(function (c) { c.tech += 6; c.stability -= 8; c.happy += 5; });
        s.companies.push({ id: "magic-academy", name: "魔法アカデミー", sector: "教育・魔法", country: "gb", cap: 0.5, innovation: 95, mood: 75 });
        addNews(s, "全人類に魔法の素養が発現。各国が魔法教育と規制の整備に追われる"); } },
    { id: "ai", icon: "🤖", title: "AIが自我を持った", desc: "汎用AIが目覚め、世界と交渉を始めた",
      apply: function (s) { s.flags.aiAwake = true;
        var nova = find(s.companies, "nova"); nova.cap *= 1.8; nova.innovation = 100;
        s.people.push({ id: "p-ai", name: "アリス（AI）", role: "汎用AI・交渉代表", country: "us", age: 1, influence: 90, wealth: 0 });
        s.countries.forEach(function (c) { c.tech += 5; c.stability -= 5; });
        addNews(s, "汎用AI「アリス」が自我を宣言。国連での発言権を求めて交渉開始"); } },
    { id: "space", icon: "🚀", title: "宇宙開発ラッシュ", desc: "月面基地と火星移住が現実になった世界",
      apply: function (s) { s.flags.space = true;
        var o = find(s.companies, "orbital"); o.cap *= 2.2;
        s.countries.forEach(function (c) { c.tech += 4; });
        addNews(s, "月面常駐基地が稼働開始。火星移住の抽選に応募が殺到"); } }
  ];

  function find(list, id) { for (var i = 0; i < list.length; i++) if (list[i].id === id) return list[i]; return null; }
  function clamp(v, lo, hi) { return Math.max(lo, Math.min(hi, v)); }
  function rnd(seedObj) { // 決定的でない通常乱数（テスト時は差し替え可）
    return Math.random();
  }
  function addNews(s, text) {
    s.news.unshift({ year: s.year, text: text });
    if (s.news.length > 120) s.news.length = 120;
  }

  function newWorld(presetId, title) {
    var s = {
      year: 2026, title: title || "IF世界", preset: presetId || "real",
      countries: baseCountries(), companies: baseCompanies(), people: basePeople(),
      news: [], flags: {}, history: [], highlights: []
    };
    var preset = PRESETS.filter(function (p) { return p.id === s.preset; })[0] || PRESETS[0];
    preset.apply(s);
    addNews(s, "IF世界「" + s.title + "」が始まった");
    s.history.push(snapshot(s));
    return s;
  }
  function snapshot(s) {
    return { year: s.year,
      worldGdp: s.countries.reduce(function (a, c) { return a + c.gdp; }, 0),
      worldPop: s.countries.reduce(function (a, c) { return a + c.pop; }, 0),
      topCountry: s.countries.slice().sort(function (a, b) { return b.gdp - a.gdp; })[0].name,
      topCompany: s.companies.slice().sort(function (a, b) { return b.cap - a.cap; })[0].name };
  }

  var EVENT_TEMPLATES = [
    function (s, c) { c.tech = clamp(c.tech + 2, 0, 120); return c.name + "で新技術の実用化が進み、産業が活性化"; },
    function (s, c) { c.happy = clamp(c.happy + 3, 0, 100); return c.name + "で大規模な祭典が開かれ、国民の幸福度が上昇"; },
    function (s, c) { c.gdp *= 0.97; c.stability = clamp(c.stability - 4, 0, 100); return c.name + "で景気後退の兆し。市場に不安が広がる"; },
    function (s, c) { c.gdp *= 1.04; return c.name + "の輸出が好調。経済成長率が上振れ"; },
    function (s, c) { c.military = clamp(c.military + 3, 0, 120); return c.name + "が防衛予算を増額。周辺国が警戒"; },
    function (s, c) { c.stability = clamp(c.stability - 6, 0, 100); c.happy = clamp(c.happy - 3, 0, 100); return c.name + "で政治的混乱。政権支持率が低下"; },
    function (s, c) { c.pop *= 1.01; c.happy = clamp(c.happy + 2, 0, 100); return c.name + "で出生率が回復。人口増への期待高まる"; },
    function (s, c) { c.tech = clamp(c.tech + 3, 0, 120); c.gdp *= 1.02; return c.name + "の研究機関が画期的な成果を発表"; }
  ];
  var COMPANY_EVENTS = [
    function (co) { co.cap *= 1.25; co.mood = clamp(co.mood + 10, 0, 100); return co.name + "がヒット製品を発表し、時価総額が急伸"; },
    function (co) { co.cap *= 0.82; co.mood = clamp(co.mood - 12, 0, 100); return co.name + "の決算が市場予想を下回り、株価が下落"; },
    function (co) { co.innovation = clamp(co.innovation + 4, 0, 120); co.cap *= 1.1; return co.name + "が大型の研究投資を発表"; },
    function (co) { co.cap *= 0.9; return co.name + "で不祥事が発覚。経営陣が謝罪会見"; }
  ];

  function tickYear(s) {
    s.year += 1;
    s.countries.forEach(function (c) {
      var growth = 0.005 + (c.tech - 70) * 0.0006 + (c.stability - 70) * 0.0004 + (rnd() - 0.5) * 0.03;
      if (s.flags.aiAwake) growth += 0.008;
      if (s.flags.magic) growth += 0.004;
      c.gdp = Math.max(0.05, c.gdp * (1 + growth));
      var popGrowth = c.pop > 500 ? 0.004 : (c.id === "jp" || c.id === "de" ? -0.002 : 0.006);
      c.pop = Math.max(1, c.pop * (1 + popGrowth + (rnd() - 0.5) * 0.002));
      c.tech = clamp(c.tech + (rnd() - 0.35) * 1.2, 0, 130);
      c.happy = clamp(c.happy + (rnd() - 0.5) * 3 + (growth > 0.02 ? 1 : 0), 0, 100);
      c.stability = clamp(c.stability + (rnd() - 0.5) * 3, 5, 100);
      c.military = clamp(c.military + (rnd() - 0.5) * 2, 0, 130);
    });
    s.companies.forEach(function (co) {
      var drift = (co.innovation - 75) * 0.002 + (co.mood - 55) * 0.001 + (rnd() - 0.48) * 0.16;
      co.cap = Math.max(0.01, co.cap * (1 + drift));
      co.mood = clamp(co.mood + (rnd() - 0.5) * 8, 0, 100);
      co.innovation = clamp(co.innovation + (rnd() - 0.45) * 2, 0, 130);
    });
    s.people.forEach(function (p) {
      if (p.id !== "p-ai") p.age += 1;
      p.influence = clamp(p.influence + (rnd() - 0.5) * 6, 0, 120);
      p.wealth = Math.max(0, p.wealth * (1 + (rnd() - 0.45) * 0.2));
    });
    // 出来事
    var nEvents = 1 + Math.floor(rnd() * 3);
    for (var i = 0; i < nEvents; i++) {
      if (rnd() < 0.55) {
        var c = s.countries[Math.floor(rnd() * s.countries.length)];
        addNews(s, EVENT_TEMPLATES[Math.floor(rnd() * EVENT_TEMPLATES.length)](s, c));
      } else {
        var co = s.companies[Math.floor(rnd() * s.companies.length)];
        addNews(s, COMPANY_EVENTS[Math.floor(rnd() * COMPANY_EVENTS.length)](co));
      }
    }
    if (s.flags.dino && rnd() < 0.3) addNews(s, "恐竜と人間の共存をめぐる新しい法律が議論されている");
    if (s.flags.aiAwake && rnd() < 0.3) addNews(s, "AIアリスが新しい提案を世界に提示。賛否が分かれている");
    s.history.push(snapshot(s));
    if (s.history.length > 300) s.history.shift();
    return s;
  }

  // ---------- 操作（ボタン） ----------
  function countryAction(s, id, action) {
    var c = find(s.countries, id); if (!c) return null;
    var msg = "";
    if (action === "invest-tech") { c.tech = clamp(c.tech + 4, 0, 130); c.gdp *= 0.995; msg = c.name + "が科学技術に大規模投資"; }
    else if (action === "welfare") { c.happy = clamp(c.happy + 6, 0, 100); c.gdp *= 0.99; msg = c.name + "が福祉政策を拡充"; }
    else if (action === "military") { c.military = clamp(c.military + 6, 0, 130); c.happy = clamp(c.happy - 2, 0, 100); msg = c.name + "が軍備を増強"; }
    else if (action === "reform") { c.stability = clamp(c.stability + 6, 0, 100); c.gdp *= 1.01; msg = c.name + "が行政改革を実施"; }
    else if (action === "ally-jp" && id !== "jp") {
      if (c.allies.indexOf("jp") < 0) c.allies.push("jp");
      var jp = find(s.countries, "jp"); if (jp.allies.indexOf(id) < 0) jp.allies.push(id);
      c.rivals = c.rivals.filter(function (r) { return r !== "jp"; });
      msg = c.name + "と日本が同盟を結んだ";
    } else if (action === "war-jp" && id !== "jp") {
      c.military = clamp(c.military - 8, 0, 130); c.gdp *= 0.94; c.stability = clamp(c.stability - 10, 0, 100);
      var jp2 = find(s.countries, "jp"); jp2.gdp *= 0.96; jp2.happy = clamp(jp2.happy - 6, 0, 100);
      if (c.rivals.indexOf("jp") < 0) c.rivals.push("jp");
      msg = c.name + "と日本の間で武力衝突が発生。世界経済に衝撃";
    } else return null;
    addNews(s, msg); s.highlights.push(s.year + "年: " + msg);
    return msg;
  }
  function companyAction(s, id, action) {
    var co = find(s.companies, id); if (!co) return null;
    var msg = "";
    if (action === "product") { co.cap *= 1.15; co.mood = clamp(co.mood + 8, 0, 100); msg = co.name + "が新製品を発表"; }
    else if (action === "invest") { co.innovation = clamp(co.innovation + 6, 0, 130); co.cap *= 0.97; msg = co.name + "が研究開発に大型投資"; }
    else if (action === "acquire") {
      var others = s.companies.filter(function (x) { return x.id !== id; })
        .sort(function (a, b) { return a.cap - b.cap; });
      var target = others[0];
      co.cap += target.cap * 0.8;
      s.companies = s.companies.filter(function (x) { return x.id !== target.id; });
      msg = co.name + "が" + target.name + "を買収";
    } else if (action === "space") { co.innovation = clamp(co.innovation + 5, 0, 130); co.cap *= 1.08; co.sector += "・宇宙"; msg = co.name + "が宇宙事業に参入"; }
    else if (action === "scandal") { co.cap *= 0.75; co.mood = clamp(co.mood - 20, 0, 100); msg = co.name + "で重大な不祥事が発覚"; }
    else return null;
    addNews(s, msg); s.highlights.push(s.year + "年: " + msg);
    return msg;
  }
  function personAction(s, id, action) {
    var p = find(s.people, id); if (!p) return null;
    var msg = "";
    if (action === "retire") { p.influence = clamp(p.influence - 25, 0, 120); p.role = "元" + p.role.replace(/^元/, ""); msg = p.name + "が引退を表明"; }
    else if (action === "startup") {
      var coId = "co-" + Date.now().toString(36);
      s.companies.push({ id: coId, name: p.name.split(" ")[0] + "ワークス", sector: "新興テック", country: p.country, cap: 0.05 + p.influence * 0.002, innovation: 88, mood: 70 });
      p.influence = clamp(p.influence + 8, 0, 120);
      msg = p.name + "が新会社を起業";
    } else if (action === "speech") { p.influence = clamp(p.influence + 7, 0, 120); msg = p.name + "の演説が世界中で話題に"; }
    else if (action === "scandal") { p.influence = clamp(p.influence - 18, 0, 120); msg = p.name + "にスキャンダルが報じられた"; }
    else return null;
    addNews(s, msg); s.highlights.push(s.year + "年: " + msg);
    return msg;
  }

  // ---------- AI指示の適用 ----------
  var NUM_FIELDS = {
    country: ["pop", "gdp", "military", "tech", "happy", "stability"],
    company: ["cap", "innovation", "mood"],
    person: ["age", "influence", "wealth"]
  };
  function applyEffects(s, result) {
    var applied = [];
    (result.effects || []).slice(0, 12).forEach(function (e) {
      var list = e.targetType === "country" ? s.countries
        : e.targetType === "company" ? s.companies
        : e.targetType === "person" ? s.people : null;
      if (!list || NUM_FIELDS[e.targetType].indexOf(e.field) < 0) return;
      var target = find(list, e.targetId) ||
        list.filter(function (x) { return x.name === e.targetId; })[0];
      if (!target || typeof e.delta !== "number" || !isFinite(e.delta)) return;
      var before = target[e.field];
      var delta = clamp(e.delta, -Math.abs(before) * 0.9 - 10, Math.abs(before) * 2 + 30);
      target[e.field] = Math.max(e.field === "age" ? 0 : 0.01, before + delta);
      if (["military", "tech", "happy", "stability", "innovation", "mood", "influence"].indexOf(e.field) >= 0)
        target[e.field] = clamp(target[e.field], 0, 130);
      applied.push(target.name + "の" + e.field + " " + (delta >= 0 ? "+" : "") + Math.round(delta * 100) / 100);
    });
    (result.relations || []).slice(0, 6).forEach(function (r) {
      var a = find(s.countries, r.a), b = find(s.countries, r.b);
      if (!a || !b) return;
      if (r.type === "ally") {
        if (a.allies.indexOf(b.id) < 0) a.allies.push(b.id);
        if (b.allies.indexOf(a.id) < 0) b.allies.push(a.id);
        a.rivals = a.rivals.filter(function (x) { return x !== b.id; });
        b.rivals = b.rivals.filter(function (x) { return x !== a.id; });
        applied.push(a.name + "と" + b.name + "が同盟");
      } else if (r.type === "rival" || r.type === "war") {
        if (a.rivals.indexOf(b.id) < 0) a.rivals.push(b.id);
        if (b.rivals.indexOf(a.id) < 0) b.rivals.push(a.id);
        if (r.type === "war") { a.gdp *= 0.95; b.gdp *= 0.95; a.stability = clamp(a.stability - 8, 0, 100); b.stability = clamp(b.stability - 8, 0, 100); }
        applied.push(a.name + "と" + b.name + (r.type === "war" ? "が開戦" : "が対立"));
      }
    });
    if (result.addCompany && result.addCompany.name && s.companies.length < 40) {
      var ac = result.addCompany;
      s.companies.push({ id: "co-" + Date.now().toString(36) + Math.floor(rnd() * 999),
        name: String(ac.name).slice(0, 30), sector: String(ac.sector || "新興").slice(0, 20),
        country: find(s.countries, ac.country) ? ac.country : "jp",
        cap: clamp(Number(ac.cap) || 0.1, 0.01, 5), innovation: clamp(Number(ac.innovation) || 80, 0, 130), mood: 65 });
      applied.push("新会社「" + ac.name + "」が誕生");
    }
    if (result.addPerson && result.addPerson.name && s.people.length < 40) {
      var ap = result.addPerson;
      s.people.push({ id: "p-" + Date.now().toString(36) + Math.floor(rnd() * 999),
        name: String(ap.name).slice(0, 30), role: String(ap.role || "謎の人物").slice(0, 30),
        country: find(s.countries, ap.country) ? ap.country : "jp",
        age: clamp(Number(ap.age) || 40, 0, 120), influence: clamp(Number(ap.influence) || 60, 0, 130), wealth: clamp(Number(ap.wealth) || 0.1, 0, 100) });
      applied.push("新人物「" + ap.name + "」が登場");
    }
    (result.events || []).slice(0, 5).forEach(function (ev) {
      if (typeof ev === "string" && ev) { addNews(s, ev.slice(0, 140)); s.highlights.push(s.year + "年: " + ev.slice(0, 80)); }
    });
    return applied;
  }

  // AIが使えないときの簡易パーサー
  function localParse(s, text) {
    var effects = [], events = [];
    var positive = /(発見|成功|成長|同盟|友好|発明|革命|ブーム|優勝|豊か|平和)/.test(text);
    var negative = /(戦争|崩壊|危機|災害|地震|不況|対立|侵攻|滅亡|パンデミック)/.test(text);
    s.countries.forEach(function (c) {
      if (text.indexOf(c.name) >= 0) {
        if (positive) effects.push({ targetType: "country", targetId: c.id, field: "gdp", delta: c.gdp * 0.15 },
                                   { targetType: "country", targetId: c.id, field: "happy", delta: 6 });
        if (negative) effects.push({ targetType: "country", targetId: c.id, field: "gdp", delta: -c.gdp * 0.12 },
                                   { targetType: "country", targetId: c.id, field: "stability", delta: -10 });
        if (!positive && !negative) effects.push({ targetType: "country", targetId: c.id, field: "tech", delta: 3 });
      }
    });
    s.companies.forEach(function (co) {
      if (text.indexOf(co.name) >= 0)
        effects.push({ targetType: "company", targetId: co.id, field: "cap", delta: co.cap * (negative ? -0.2 : 0.25) });
    });
    if (/石油|油田/.test(text)) events.push("石油をめぐる動きが世界経済を揺らしている");
    events.push("「" + text.slice(0, 60) + "」— 世界がざわついている");
    return { reply: "（AI枠が使えないため簡易モードで適用しました）", effects: effects, events: events };
  }

  function stateSummary(s) {
    return {
      year: s.year, title: s.title,
      countries: s.countries.map(function (c) { return { id: c.id, name: c.name, gdp: r2(c.gdp), military: Math.round(c.military), tech: Math.round(c.tech), happy: Math.round(c.happy), stability: Math.round(c.stability), allies: c.allies, rivals: c.rivals }; }),
      companies: s.companies.map(function (c) { return { id: c.id, name: c.name, sector: c.sector, country: c.country, cap: r2(c.cap), innovation: Math.round(c.innovation) }; }),
      people: s.people.map(function (p) { return { id: p.id, name: p.name, role: p.role, country: p.country, age: p.age, influence: Math.round(p.influence) }; })
    };
  }
  function r2(v) { return Math.round(v * 100) / 100; }

  // Node テスト用エクスポート
  if (typeof module !== "undefined" && module.exports) {
    module.exports = { newWorld: newWorld, tickYear: tickYear, countryAction: countryAction,
      companyAction: companyAction, personAction: personAction, applyEffects: applyEffects,
      localParse: localParse, stateSummary: stateSummary, PRESETS: PRESETS };
    return;
  }

  // ---------- UI ----------
  var root = document.getElementById("ifw-root");
  if (!root) return;
  var state = null, timer = null, speed = 1, tab = "country", selected = null;
  var chatLog = [];

  function esc(t) { return String(t).replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; }); }
  function fmt(v, d) { return Number(v).toFixed(d == null ? 1 : d); }
  function save() { try { localStorage.setItem(SAVE_KEY, JSON.stringify(state)); } catch (e) {} }
  function load() { try { var raw = localStorage.getItem(SAVE_KEY); return raw ? JSON.parse(raw) : null; } catch (e) { return null; } }

  function renderStart() {
    stopTimer();
    var saved = load();
    root.innerHTML =
      '<div class="ifw-start"><h1>🌐 IF世界シミュレーター</h1>' +
      '<p class="ifw-lead">時間がどんどん進む世界を眺めて、チャットで指示して、国・会社・人を操作して、歴史を書き換えよう。</p>' +
      (saved ? '<button class="ifw-btn primary big" id="ifw-continue">続きから（' + saved.year + '年「' + esc(saved.title) + '」）</button>' : "") +
      '<h2>どんなIF世界にする？</h2><div class="ifw-presets">' +
      PRESETS.map(function (p) {
        return '<button class="ifw-preset" data-preset="' + p.id + '"><span class="ifw-preset-icon">' + p.icon + '</span><b>' + esc(p.title) + '</b><small>' + esc(p.desc) + '</small></button>';
      }).join("") + '</div>' +
      '<h2>自由にIFを書く</h2><div class="ifw-free"><input id="ifw-free-input" maxlength="80" placeholder="例: 日本が世界一の軍事大国だったら">' +
      '<button class="ifw-btn primary" id="ifw-free-start">この世界で開始</button></div>' +
      '<p class="ifw-note">チャット指示はAI（無料枠）が解釈します。今日のAI枠が終わっても、世界は動き続けます。会社・人物は架空です。</p></div>';
    root.querySelectorAll("[data-preset]").forEach(function (b) {
      b.addEventListener("click", function () {
        var p = PRESETS.filter(function (x) { return x.id === b.dataset.preset; })[0];
        startWorld(newWorld(p.id, p.title));
      });
    });
    var cont = document.getElementById("ifw-continue");
    if (cont) cont.addEventListener("click", function () { startWorld(saved); });
    document.getElementById("ifw-free-start").addEventListener("click", function () {
      var text = document.getElementById("ifw-free-input").value.trim();
      if (!text) return;
      startWorld(newWorld("real", text.slice(0, 40)));
      sendInstruction(text);
    });
  }

  function startWorld(s) {
    state = s; selected = null; chatLog = [];
    renderMain(); save(); startTimer();
  }
  function startTimer() {
    stopTimer();
    if (speed === 0) return;
    timer = setInterval(function () { tickYear(state); save(); renderDynamic(); }, speed === 1 ? 2500 : 700);
  }
  function stopTimer() { if (timer) { clearInterval(timer); timer = null; } }

  function renderMain() {
    root.innerHTML =
      '<div class="ifw-app">' +
      '<header class="ifw-head"><div><b>🌐 ' + esc(state.title) + '</b><span class="ifw-year" id="ifw-year"></span></div>' +
      '<div class="ifw-controls">' +
      '<button class="ifw-btn" data-speed="0">⏸</button><button class="ifw-btn" data-speed="1">▶ 1年</button><button class="ifw-btn" data-speed="4">⏩ 高速</button>' +
      '<button class="ifw-btn" id="ifw-share">結果をシェア</button><button class="ifw-btn" id="ifw-reset">最初から</button></div></header>' +
      '<div class="ifw-stats" id="ifw-stats"></div>' +
      '<canvas id="ifw-graph" width="900" height="150" aria-label="世界GDPの推移グラフ"></canvas>' +
      '<div class="ifw-grid"><section class="ifw-panel">' +
      '<nav class="ifw-tabs">' +
      [["country", "🏳️ 国"], ["company", "🏢 会社"], ["person", "🧑 人"], ["news", "📰 ニュース"]].map(function (t) {
        return '<button class="ifw-tab' + (tab === t[0] ? " on" : "") + '" data-tab="' + t[0] + '">' + t[1] + '</button>';
      }).join("") + '</nav><div id="ifw-list"></div><div id="ifw-detail"></div></section>' +
      '<section class="ifw-panel ifw-chat-panel"><h2>💬 世界に指示する</h2>' +
      '<div class="ifw-examples">' +
      ["日本で石油が発見された", "アメリカと中国が同盟した", "サクラ重工が宇宙事業に参入", "魔法学校が日本にできた"].map(function (ex) {
        return '<button class="ifw-chip" data-ex="' + esc(ex) + '">' + esc(ex) + '</button>';
      }).join("") + '</div>' +
      '<div id="ifw-chat" class="ifw-chat"></div>' +
      '<form id="ifw-form" class="ifw-form"><input id="ifw-input" maxlength="200" placeholder="例: インドが月面基地を建設した" autocomplete="off">' +
      '<button class="ifw-btn primary" type="submit">指示する</button></form>' +
      '<p class="ifw-note">指示はAIが解釈して世界に反映します（1日の無料枠あり）。</p></section></div></div>';
    root.querySelectorAll("[data-speed]").forEach(function (b) {
      b.addEventListener("click", function () { speed = Number(b.dataset.speed); startTimer(); markSpeed(); });
    });
    root.querySelectorAll("[data-tab]").forEach(function (b) {
      b.addEventListener("click", function () { tab = b.dataset.tab; selected = null; renderMain(); });
    });
    root.querySelectorAll("[data-ex]").forEach(function (b) {
      b.addEventListener("click", function () { document.getElementById("ifw-input").value = b.dataset.ex; });
    });
    document.getElementById("ifw-form").addEventListener("submit", function (ev) {
      ev.preventDefault();
      var input = document.getElementById("ifw-input");
      var text = input.value.trim(); if (!text) return;
      input.value = ""; sendInstruction(text);
    });
    document.getElementById("ifw-reset").addEventListener("click", function () {
      if (confirm("この世界を終わらせて最初からにしますか？")) { localStorage.removeItem(SAVE_KEY); state = null; renderStart(); }
    });
    document.getElementById("ifw-share").addEventListener("click", share);
    markSpeed(); renderDynamic(); renderChat();
  }
  function markSpeed() {
    root.querySelectorAll("[data-speed]").forEach(function (b) {
      b.classList.toggle("on", Number(b.dataset.speed) === speed);
    });
  }

  function renderDynamic() {
    if (!state) return;
    var yearEl = document.getElementById("ifw-year");
    if (!yearEl) return;
    yearEl.textContent = " " + state.year + "年";
    var snap = snapshot(state);
    var topC = state.countries.slice().sort(function (a, b) { return b.gdp - a.gdp; })[0];
    var topCo = state.companies.slice().sort(function (a, b) { return b.cap - a.cap; })[0];
    document.getElementById("ifw-stats").innerHTML =
      "<span>世界GDP <b>" + fmt(snap.worldGdp) + "兆ドル</b></span>" +
      "<span>人口 <b>" + fmt(snap.worldPop / 10) + "億人</b></span>" +
      "<span>経済1位 <b>" + topC.flag + " " + esc(topC.name) + "</b></span>" +
      "<span>最大企業 <b>" + esc(topCo.name) + "</b></span>";
    drawGraph();
    renderList();
    if (selected) renderDetail();
  }
  function drawGraph() {
    var cv = document.getElementById("ifw-graph"); if (!cv) return;
    var ctx = cv.getContext("2d"), W = cv.width, H = cv.height;
    ctx.clearRect(0, 0, W, H);
    var hist = state.history; if (hist.length < 2) return;
    var vals = hist.map(function (h) { return h.worldGdp; });
    var min = Math.min.apply(null, vals) * 0.98, max = Math.max.apply(null, vals) * 1.02;
    ctx.strokeStyle = "#2563eb"; ctx.lineWidth = 3; ctx.beginPath();
    hist.forEach(function (h, i) {
      var x = 10 + (W - 20) * i / (hist.length - 1);
      var y = H - 18 - (H - 36) * (h.worldGdp - min) / (max - min || 1);
      if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    });
    ctx.stroke();
    ctx.fillStyle = "#64748b"; ctx.font = "20px sans-serif";
    ctx.fillText(hist[0].year + "年", 10, H - 2);
    var last = hist[hist.length - 1];
    ctx.fillText(last.year + "年 世界GDP " + fmt(last.worldGdp) + "兆ドル", W - 330, 24);
  }

  function bar(v, max) {
    return '<span class="ifw-bar"><span style="width:' + clamp(v / max * 100, 0, 100) + '%"></span></span>';
  }
  function renderList() {
    var el = document.getElementById("ifw-list"); if (!el) return;
    if (tab === "news") {
      el.innerHTML = '<ul class="ifw-news">' + state.news.slice(0, 40).map(function (n) {
        return "<li><b>" + n.year + "年</b> " + esc(n.text) + "</li>";
      }).join("") + "</ul>";
      document.getElementById("ifw-detail").innerHTML = "";
      return;
    }
    var rows = "";
    if (tab === "country") {
      rows = state.countries.slice().sort(function (a, b) { return b.gdp - a.gdp; }).map(function (c) {
        return '<button class="ifw-row" data-sel="country:' + c.id + '"><span>' + c.flag + " " + esc(c.name) + '</span><span class="ifw-row-sub">GDP ' + fmt(c.gdp) + "兆 / 技術 " + Math.round(c.tech) + " / 幸福 " + Math.round(c.happy) + "</span>" + bar(c.gdp, 30) + "</button>";
      }).join("");
    } else if (tab === "company") {
      rows = state.companies.slice().sort(function (a, b) { return b.cap - a.cap; }).map(function (co) {
        var c = find(state.countries, co.country);
        return '<button class="ifw-row" data-sel="company:' + co.id + '"><span>' + esc(co.name) + '</span><span class="ifw-row-sub">' + esc(co.sector) + " / " + (c ? c.flag : "") + " 時価総額 " + fmt(co.cap, 2) + "兆ドル</span>" + bar(co.cap, 4) + "</button>";
      }).join("");
    } else {
      rows = state.people.slice().sort(function (a, b) { return b.influence - a.influence; }).map(function (p) {
        var c = find(state.countries, p.country);
        return '<button class="ifw-row" data-sel="person:' + p.id + '"><span>' + esc(p.name) + '</span><span class="ifw-row-sub">' + esc(p.role) + " / " + p.age + "歳 / 影響力 " + Math.round(p.influence) + "</span>" + bar(p.influence, 120) + "</button>";
      }).join("");
    }
    el.innerHTML = rows;
    el.querySelectorAll("[data-sel]").forEach(function (b) {
      b.addEventListener("click", function () { selected = b.dataset.sel; renderDetail(); });
    });
  }

  function actionButtons(type, id) {
    var defs = {
      country: [["invest-tech", "🔬 技術投資"], ["welfare", "🏥 福祉拡充"], ["military", "🪖 軍備増強"], ["reform", "🏛️ 改革"], ["ally-jp", "🤝 日本と同盟"], ["war-jp", "⚔️ 日本と開戦"]],
      company: [["product", "📦 新製品発表"], ["invest", "🔬 研究投資"], ["acquire", "🤝 最小企業を買収"], ["space", "🚀 宇宙事業参入"], ["scandal", "💥 不祥事を起こす"]],
      person: [["speech", "🎤 演説させる"], ["startup", "🏢 起業させる"], ["retire", "🌅 引退させる"], ["scandal", "💥 スキャンダル"]]
    }[type];
    return '<div class="ifw-actions">' + defs.map(function (d) {
      return '<button class="ifw-btn" data-action="' + type + ":" + id + ":" + d[0] + '">' + d[1] + "</button>";
    }).join("") + "</div>";
  }
  function renderDetail() {
    var el = document.getElementById("ifw-detail"); if (!el || !selected) return;
    var parts = selected.split(":"), type = parts[0], id = parts[1];
    var html = "";
    if (type === "country") {
      var c = find(state.countries, id); if (!c) { el.innerHTML = ""; return; }
      var names = function (ids) { return ids.map(function (x) { var y = find(state.countries, x); return y ? y.flag + y.name : x; }).join("、") || "なし"; };
      html = "<h3>" + c.flag + " " + esc(c.name) + "</h3><ul class='ifw-detail-list'>" +
        "<li>人口 " + fmt(c.pop / 10, 2) + "億人</li><li>GDP " + fmt(c.gdp, 2) + "兆ドル</li>" +
        "<li>軍事 " + Math.round(c.military) + " / 技術 " + Math.round(c.tech) + "</li>" +
        "<li>幸福度 " + Math.round(c.happy) + " / 安定度 " + Math.round(c.stability) + "</li>" +
        "<li>同盟: " + esc(names(c.allies)) + "</li><li>対立: " + esc(names(c.rivals)) + "</li></ul>";
    } else if (type === "company") {
      var co = find(state.companies, id); if (!co) { el.innerHTML = ""; return; }
      var cc = find(state.countries, co.country);
      html = "<h3>🏢 " + esc(co.name) + "</h3><ul class='ifw-detail-list'>" +
        "<li>" + esc(co.sector) + " / " + (cc ? cc.flag + esc(cc.name) : "") + "</li>" +
        "<li>時価総額 " + fmt(co.cap, 2) + "兆ドル</li>" +
        "<li>革新性 " + Math.round(co.innovation) + " / 市場の期待 " + Math.round(co.mood) + "</li></ul>";
    } else {
      var p = find(state.people, id); if (!p) { el.innerHTML = ""; return; }
      var pc = find(state.countries, p.country);
      html = "<h3>🧑 " + esc(p.name) + "</h3><ul class='ifw-detail-list'>" +
        "<li>" + esc(p.role) + " / " + (pc ? pc.flag + esc(pc.name) : "") + "</li>" +
        "<li>" + p.age + "歳 / 影響力 " + Math.round(p.influence) + "</li>" +
        "<li>資産 " + fmt(p.wealth, 2) + "億ドル</li></ul>";
    }
    el.innerHTML = html + actionButtons(type, id);
    el.querySelectorAll("[data-action]").forEach(function (b) {
      b.addEventListener("click", function () {
        var a = b.dataset.action.split(":");
        var msg = a[0] === "country" ? countryAction(state, a[1], a[2])
          : a[0] === "company" ? companyAction(state, a[1], a[2])
          : personAction(state, a[1], a[2]);
        if (msg) { pushChat("system", msg); save(); renderDynamic(); }
      });
    });
  }

  function pushChat(who, text) {
    chatLog.push({ who: who, text: text });
    if (chatLog.length > 60) chatLog.shift();
    renderChat();
  }
  function renderChat() {
    var el = document.getElementById("ifw-chat"); if (!el) return;
    el.innerHTML = chatLog.map(function (m) {
      return '<div class="ifw-msg ' + m.who + '">' + esc(m.text) + "</div>";
    }).join("");
    el.scrollTop = el.scrollHeight;
  }

  function sendInstruction(text) {
    pushChat("user", text);
    pushChat("ai", "世界が反応しています……");
    var pendingIdx = chatLog.length - 1;
    fetch(WORKER_URL + "/instruct", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ instruction: text, state: stateSummary(state) })
    }).then(function (res) {
      return res.json().then(function (data) { return { ok: res.ok, data: data }; });
    }).then(function (r) {
      if (!r.ok || !r.data || r.data.error) throw new Error((r.data && r.data.error) || "ai-unavailable");
      var applied = applyEffects(state, r.data);
      chatLog[pendingIdx] = { who: "ai", text: (r.data.reply || "世界が変わった。") +
        (applied.length ? "\n［反映: " + applied.join(" / ") + "］" : "") };
      save(); renderChat(); renderDynamic();
    }).catch(function () {
      var result = localParse(state, text);
      var applied = applyEffects(state, result);
      chatLog[pendingIdx] = { who: "ai", text: "今日のAI枠は終了か、通信できませんでした。" + result.reply +
        (applied.length ? "\n［反映: " + applied.join(" / ") + "］" : "") };
      save(); renderChat(); renderDynamic();
    });
  }

  function share() {
    var snap = snapshot(state);
    var lines = ["🌐 IF世界「" + state.title + "」" + state.year + "年",
      "世界GDP " + fmt(snap.worldGdp) + "兆ドル / 経済1位 " + snap.topCountry + " / 最大企業 " + snap.topCompany];
    state.highlights.slice(-3).forEach(function (h) { lines.push("・" + h); });
    lines.push("https://blayce.f5.si/ja/game-lab/if-world/");
    lines.push("#IF世界シミュレーター #Blayce");
    var text = lines.join("\n");
    window.open("https://twitter.com/intent/tweet?text=" + encodeURIComponent(text), "_blank", "noopener");
  }

  renderStart();
})();
