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

  // 今日のお題IF（日付で決まるので全員同じお題になる）
  var DAILY_IFS = [
    "日本が世界一の軍事大国だったら", "人類が睡眠を必要としなくなったら",
    "海面が10メートル下がったら", "全ての国が同じ言語を話したら",
    "石油が明日なくなったら", "猫が人間の言葉を話せるようになったら",
    "月にもう一つの日本があったら", "インターネットが1年間止まったら",
    "人類の平均寿命が150歳になったら", "重力が半分になったら",
    "全員がテレパシーを使えたら", "恐竜がペットとして普及したら",
    "お金が存在しない世界だったら", "空を飛ぶ車が当たり前になったら",
    "日本列島が赤道直下にあったら", "AIが大統領になったら",
    "海底都市が次々に建ったら", "全ての病気が治る薬ができたら",
    "火星に独立国家ができたら", "時間が1日48時間になったら",
    "植物が会話できるようになったら", "世界中の国境がなくなったら",
    "ドラゴンが実在したら", "人類が光合成できるようになったら"
  ];
  function dailyIf(dateStr) {
    var h = 0, str = String(dateStr || "");
    for (var i = 0; i < str.length; i++) h = (h * 31 + str.charCodeAt(i)) >>> 0;
    return DAILY_IFS[h % DAILY_IFS.length];
  }
  // 世界地図（模式図）の国チップ位置 %座標
  var MAP_POS = { us: [16, 34], br: [30, 68], gb: [45, 26], de: [49, 30], fr: [46, 34],
    ng: [48, 58], ru: [66, 20], cn: [72, 38], in: [64, 46], jp: [84, 36], kr: [80, 40], au: [82, 76] };

  var CITIZEN_NAMES = ["ハル", "ソラ", "ミオ", "レン", "ユナ", "カイ", "アオイ", "シュン", "リン", "タク", "メイ", "ジン", "サキ", "ルイ", "ノア", "ヒカリ"];
  var CITIZEN_JOBS = ["農家", "教師", "エンジニア", "漁師", "医師", "商店主", "運転手", "研究者", "料理人", "公務員", "芸術家", "学生"];
  function makeCitizen(s, newborn) {
    var totalPop = s.countries.reduce(function (a, c) { return a + c.pop; }, 0);
    var r = rnd() * totalPop, country = s.countries[0];
    for (var i = 0; i < s.countries.length; i++) { r -= s.countries[i].pop; if (r <= 0) { country = s.countries[i]; break; } }
    return { name: CITIZEN_NAMES[Math.floor(rnd() * CITIZEN_NAMES.length)],
      country: country.id, age: newborn ? 0 : Math.floor(rnd() * 60),
      job: newborn ? "赤ちゃん" : CITIZEN_JOBS[Math.floor(rnd() * CITIZEN_JOBS.length)],
      happy: 45 + Math.floor(rnd() * 40), log: newborn ? country.name + "で生まれた" : country.name + "で暮らしている" };
  }
  function makeGoals(playerId) {
    return [
      { id: "gdp-top", label: "治める国を経済世界1位にする", done: false },
      { id: "happy80", label: "治める国の幸福度80到達", done: false },
      { id: "tech100", label: "治める国の技術100到達", done: false },
      { id: "allies5", label: "同盟国を5か国にする", done: false },
      { id: "years50", label: "世界を50年進める", done: false }
    ];
  }
  function normalizeState(s) {
    if (!s) return s;
    s.mode = s.mode || "alternative";
    s.playerCountry = s.playerCountry || "jp";
    s.startYear = s.startYear || 2026;
    s.births = s.births || 0; s.deaths = s.deaths || 0;
    s.chronicle = s.chronicle || []; s.highlights = s.highlights || [];
    s.flags = s.flags || {}; s.autoDecisions = !!s.autoDecisions;
    s.nextDecisionYear = s.nextDecisionYear || (s.year + 8);
    s.pendingDecision = s.pendingDecision || null;
    if (!s.citizens || !s.citizens.length) { s.citizens = []; for (var i = 0; i < 4; i++) s.citizens.push(makeCitizen(s, false)); }
    if (!s.goals) s.goals = makeGoals(s.playerCountry);
    if (!s.baseline) s.baseline = { year: s.year, worldGdp: snapshot(s).worldGdp,
      countries: s.countries.map(function (c) { return { id: c.id, gdp: c.gdp, happy: c.happy, tech: c.tech }; }) };
    return s;
  }

  function newWorld(presetId, title, opts) {
    opts = opts || {};
    var s = {
      year: opts.startYear === 2050 ? 2050 : 2026, title: title || "IF世界", preset: presetId || "real",
      mode: opts.mode === "classic" ? "classic" : "alternative",
      playerCountry: opts.playerCountry || "jp",
      startYear: opts.startYear === 2050 ? 2050 : 2026,
      countries: baseCountries(), companies: baseCompanies(), people: basePeople(),
      news: [], flags: {}, history: [], highlights: [], chronicle: [],
      births: 0, deaths: 0, autoDecisions: false, pendingDecision: null
    };
    if (s.startYear === 2050) { // 近未来スタート: 24年分の変化を先に適用
      s.countries.forEach(function (c) { c.gdp *= 1.9; c.tech = clamp(c.tech + 12, 0, 130); c.pop *= (c.id === "jp" || c.id === "de" ? 0.92 : 1.15); });
      s.companies.forEach(function (co) { co.cap *= 2.4; co.innovation = clamp(co.innovation + 8, 0, 130); });
      s.people.forEach(function (p) { p.age += 24; if (p.age > 85) { p.role = "元" + p.role.replace(/^元/, ""); p.influence = clamp(p.influence - 30, 0, 120); } });
    }
    var preset = PRESETS.filter(function (p) { return p.id === s.preset; })[0] || PRESETS[0];
    preset.apply(s);
    var pc = find(s.countries, s.playerCountry) || s.countries[0];
    s.playerCountry = pc.id;
    addNews(s, "IF世界「" + s.title + "」が始まった。あなたは" + pc.flag + pc.name + "を治める");
    s.nextDecisionYear = s.year + 6 + Math.floor(rnd() * 5);
    s.history.push(snapshot(s));
    s.baseline = { year: s.year, worldGdp: snapshot(s).worldGdp,
      countries: s.countries.map(function (c) { return { id: c.id, gdp: c.gdp, happy: c.happy, tech: c.tech }; }) };
    s.citizens = []; for (var i = 0; i < 4; i++) s.citizens.push(makeCitizen(s, i === 0));
    s.goals = makeGoals(s.playerCountry);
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

  var CLASSIC_MILESTONES = {
    2030: "各国が気候目標の達成状況を公表。再生可能エネルギーの比率が過去最高に",
    2035: "自動運転が主要都市で日常化。交通事故が大幅に減少",
    2040: "月面基地への定期便が就航。宇宙旅行が富裕層の定番に",
    2050: "世界人口がピークに近づく。高齢化社会への対応が各国の課題に",
    2060: "核融合発電の商用化が始まり、エネルギー価格が安定",
    2075: "火星への有人探査が成功。人類の活動圏が広がる"
  };
  function tickYear(s) {
    normalizeState(s);
    s.year += 1;
    var variance = s.mode === "classic" ? 0.55 : 1.7; // クラシック=現実寄り / オルタナティブ=毎回違う展開
    var totalPop = s.countries.reduce(function (a, c) { return a + c.pop; }, 0); // 百万人単位
    s.births += totalPop * 0.012 * (0.9 + rnd() * 0.2);
    s.deaths += totalPop * 0.008 * (0.9 + rnd() * 0.2);
    s.countries.forEach(function (c) {
      var growth = 0.005 + (c.tech - 70) * 0.0006 + (c.stability - 70) * 0.0004 + (rnd() - 0.5) * 0.03 * variance;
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
    // 同じ時代を生きる市民4人の人生が並行して進む
    s.citizens = s.citizens.map(function (cz) {
      cz.age += 1;
      var home = find(s.countries, cz.country);
      cz.happy = clamp(cz.happy + (rnd() - 0.5) * 10 + ((home ? home.happy : 60) - 60) * 0.05, 0, 100);
      if (cz.age === 6) cz.log = "小学校に入学した";
      else if (cz.age === 18) { cz.job = CITIZEN_JOBS[Math.floor(rnd() * CITIZEN_JOBS.length)]; cz.log = cz.job + "の道を歩み始めた"; }
      else if (cz.age === 30 && rnd() < 0.6) cz.log = "家族が増えた";
      else if (cz.age === 65) cz.log = "仕事を引退し、穏やかな日々を送っている";
      else if (rnd() < 0.18) cz.log = ["新しい趣味を見つけた", "引っ越しをした", "仕事で表彰された", "旧友と再会した", "旅行に出かけた"][Math.floor(rnd() * 5)];
      var deathChance = cz.age > 100 ? 0.6 : cz.age > 85 ? 0.12 : cz.age > 70 ? 0.04 : 0.001;
      if (rnd() < deathChance) {
        addNews(s, (home ? home.name : "") + "の" + cz.name + "さん（" + cz.age + "歳）が静かに生涯を閉じた");
        return makeCitizen(s, true);
      }
      return cz;
    });
    // 出来事
    var nEvents = 1 + Math.floor(rnd() * (s.mode === "classic" ? 2 : 4));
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
    if (s.mode === "classic" && CLASSIC_MILESTONES[s.year]) addNews(s, CLASSIC_MILESTONES[s.year]);
    s.history.push(snapshot(s));
    if (s.history.length > 300) s.history.shift();
    // 10年ごとの年代記（ルールベース生成、AI枠を使わない）
    if (s.year % 10 === 0) {
      var snap = snapshot(s);
      var decadeNews = s.news.filter(function (n) { return n.year > s.year - 10; }).length;
      var text = (s.year - 10) + "年代: 世界GDPは" + fmtNum(snap.worldGdp) + "兆ドル、経済1位は" + snap.topCountry +
        "、最大企業は" + snap.topCompany + "。この10年で" + decadeNews + "件の出来事が記録された。";
      s.chronicle.push({ year: s.year, text: text });
      addNews(s, "📜 年代記 — " + text);
    }
    checkGoals(s);
    // 決断イベントの発生（UIが時間を止めて選択肢を出す。おまかせ時は自動で選ぶ）
    if (!s.pendingDecision && s.year >= s.nextDecisionYear) {
      s.pendingDecision = makeDecision(s);
      if (s.autoDecisions) applyDecision(s, Math.floor(rnd() * s.pendingDecision.choices.length));
    }
    return s;
  }
  function fmtNum(v) { return Math.round(v * 10) / 10; }
  function checkGoals(s) {
    var pc = find(s.countries, s.playerCountry); if (!pc) return;
    var top = s.countries.slice().sort(function (a, b) { return b.gdp - a.gdp; })[0];
    var cond = { "gdp-top": top.id === pc.id, "happy80": pc.happy >= 80, "tech100": pc.tech >= 100,
      "allies5": pc.allies.length >= 5, "years50": s.year - s.startYear >= 50 };
    s.goals.forEach(function (g) {
      if (!g.done && cond[g.id]) { g.done = true; addNews(s, "🏆 目標達成: " + g.label); s.highlights.push(s.year + "年: 目標達成「" + g.label + "」"); }
    });
  }
  // 現実（開始時点の延長）との乖離と、世界のおもしろさスコア
  function divergence(s) {
    normalizeState(s);
    var years = Math.max(0, s.year - s.baseline.year);
    var realGdp = s.baseline.worldGdp * Math.pow(1.03, years);
    var nowGdp = snapshot(s).worldGdp;
    var gdpDiff = Math.abs(nowGdp - realGdp) / realGdp;
    var statDiff = 0;
    s.baseline.countries.forEach(function (b) {
      var c = find(s.countries, b.id); if (!c) return;
      statDiff += Math.abs(c.happy - b.happy) / 100 + Math.abs(c.tech - b.tech) / 100;
    });
    return clamp(Math.round((gdpDiff * 120 + statDiff * 4 + s.highlights.length * 1.5) * 10) / 10, 0, 999);
  }
  function worldScore(s) {
    var div = divergence(s);
    var goalsDone = s.goals.filter(function (g) { return g.done; }).length;
    var score = Math.round(div * 10 + s.highlights.length * 25 + goalsDone * 200 + (s.year - s.startYear) * 5);
    var rank = score >= 3000 ? "S" : score >= 2000 ? "A" : score >= 1200 ? "B" : score >= 600 ? "C" : "D";
    return { score: score, rank: rank, divergence: div };
  }

  // ---------- 決断イベント ----------
  function makeDecision(s) {
    var pc = find(s.countries, s.playerCountry) || s.countries[0];
    var others = s.countries.filter(function (c) { return c.id !== pc.id; });
    var other = others[Math.floor(rnd() * others.length)];
    var co = s.companies[Math.floor(rnd() * s.companies.length)];
    var templates = [
      { kind: "外交", title: other.name + "から同盟の申し出",
        body: other.flag + other.name + "が" + pc.name + "に軍事・経済同盟を持ちかけてきた。受け入れれば安全保障は強まるが、対立国を刺激するかもしれない。",
        choices: [
          { label: "同盟を受け入れる", effects: [{ t: "ally", a: pc.id, b: other.id }, { t: "stat", id: pc.id, field: "stability", delta: 5 }] },
          { label: "経済協定だけ結ぶ", effects: [{ t: "gdp", id: pc.id, ratio: 0.03 }, { t: "gdp", id: other.id, ratio: 0.03 }] },
          { label: "丁重に断る", effects: [{ t: "stat", id: pc.id, field: "stability", delta: -3 }] } ] },
      { kind: "経済", title: "景気後退の兆し",
        body: pc.name + "の市場に不安が広がっている。大規模な財政出動か、緊縮か、技術投資で乗り切るか。",
        choices: [
          { label: "大規模な財政出動", effects: [{ t: "gdp", id: pc.id, ratio: 0.05 }, { t: "stat", id: pc.id, field: "happy", delta: 4 }, { t: "stat", id: pc.id, field: "stability", delta: -4 }] },
          { label: "技術投資に集中", effects: [{ t: "stat", id: pc.id, field: "tech", delta: 6 }, { t: "gdp", id: pc.id, ratio: -0.02 }] },
          { label: "様子を見る", effects: [{ t: "gdp", id: pc.id, ratio: -0.04 }] } ] },
      { kind: "内政", title: "改革を求める声",
        body: pc.name + "で政治改革を求める運動が広がっている。応えれば支持は上がるが、既得権益との衝突は避けられない。",
        choices: [
          { label: "大胆な改革を実行", effects: [{ t: "stat", id: pc.id, field: "stability", delta: 8 }, { t: "stat", id: pc.id, field: "happy", delta: 6 }, { t: "gdp", id: pc.id, ratio: -0.02 }] },
          { label: "段階的に進める", effects: [{ t: "stat", id: pc.id, field: "stability", delta: 3 }, { t: "stat", id: pc.id, field: "happy", delta: 2 }] },
          { label: "現状維持", effects: [{ t: "stat", id: pc.id, field: "happy", delta: -5 }, { t: "stat", id: pc.id, field: "stability", delta: -5 }] } ] },
      { kind: "産業", title: co.name + "への支援要請",
        body: co.name + "（" + co.sector + "）が国家プロジェクトへの参画を打診してきた。成功すれば産業が跳ねるが、失敗すれば批判は必至だ。",
        choices: [
          { label: "国家プロジェクト化する", effects: [{ t: "cap", id: co.id, ratio: 0.5 }, { t: "stat", id: pc.id, field: "tech", delta: 4 }] },
          { label: "補助金だけ出す", effects: [{ t: "cap", id: co.id, ratio: 0.15 }] },
          { label: "民間に任せる", effects: [{ t: "cap", id: co.id, ratio: -0.1 }] } ] },
      { kind: "危機", title: other.name + "との緊張",
        body: other.flag + other.name + "との間で国境・海域をめぐる緊張が高まっている。強硬姿勢か、対話か。",
        choices: [
          { label: "対話で解決を目指す", effects: [{ t: "stat", id: pc.id, field: "stability", delta: 4 }, { t: "stat", id: pc.id, field: "happy", delta: 2 }] },
          { label: "軍備を増強して牽制", effects: [{ t: "stat", id: pc.id, field: "military", delta: 7 }, { t: "stat", id: pc.id, field: "happy", delta: -3 }, { t: "rival", a: pc.id, b: other.id }] },
          { label: "国際会議に委ねる", effects: [{ t: "stat", id: pc.id, field: "stability", delta: 1 }] } ] }
    ];
    var t = templates[Math.floor(rnd() * templates.length)];
    return { year: s.year, kind: t.kind, title: t.title, body: t.body, choices: t.choices };
  }
  function applyDecision(s, choiceIdx) {
    var d = s.pendingDecision; if (!d) return null;
    var choice = d.choices[clamp(choiceIdx, 0, d.choices.length - 1)];
    choice.effects.forEach(function (e) {
      if (e.t === "stat") { var c = find(s.countries, e.id); if (c) c[e.field] = clamp(c[e.field] + e.delta, 0, 130); }
      else if (e.t === "gdp") { var c2 = find(s.countries, e.id); if (c2) c2.gdp = Math.max(0.05, c2.gdp * (1 + e.ratio)); }
      else if (e.t === "cap") { var co = find(s.companies, e.id); if (co) co.cap = Math.max(0.01, co.cap * (1 + e.ratio)); }
      else if (e.t === "ally" || e.t === "rival") {
        applyEffects(s, { relations: [{ a: e.a, b: e.b, type: e.t === "ally" ? "ally" : "rival" }] });
      }
    });
    var msg = "決断「" + d.title + "」→ " + choice.label;
    addNews(s, msg); s.highlights.push(s.year + "年: " + msg);
    s.pendingDecision = null;
    s.nextDecisionYear = s.year + 6 + Math.floor(rnd() * 6);
    checkGoals(s);
    return msg;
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
      localParse: localParse, stateSummary: stateSummary, PRESETS: PRESETS,
      dailyIf: dailyIf, DAILY_IFS: DAILY_IFS, divergence: divergence, worldScore: worldScore,
      makeDecision: makeDecision, applyDecision: applyDecision, normalizeState: normalizeState,
      MAP_POS: MAP_POS };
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

  var startOpts = { mode: "alternative", playerCountry: "jp", startYear: 2026 };
  function renderStart() {
    stopTimer();
    var saved = load();
    var today = new Date();
    var dateStr = today.getFullYear() + "-" + (today.getMonth() + 1) + "-" + today.getDate();
    var daily = dailyIf(dateStr);
    root.innerHTML =
      '<div class="ifw-start"><h1>🌐 IF世界シミュレーター</h1>' +
      '<p class="ifw-lead">時間がどんどん進む世界を眺めて、チャットで指示して、国・会社・人を操作して、歴史を書き換えよう。治める国を決めて、決断を下しながら世界を見届ける。</p>' +
      (saved ? '<button class="ifw-btn primary big" id="ifw-continue">続きから（' + saved.year + '年「' + esc(saved.title) + '」）</button>' : "") +
      '<div class="ifw-daily"><span>📅 今日のお題IF（全員同じ）</span><b>「' + esc(daily) + '」</b>' +
      '<button class="ifw-btn primary" id="ifw-daily-start">今日の世界で開始</button></div>' +
      '<h2>世界の進み方</h2><div class="ifw-optrow" id="ifw-mode-row">' +
      '<button class="ifw-opt" data-mode="classic"><b>📚 クラシック</b><small>現実に近い展開。歴史の節目も起きる</small></button>' +
      '<button class="ifw-opt" data-mode="alternative"><b>🌀 オルタナティブ</b><small>毎回違う展開。波乱万丈</small></button></div>' +
      '<h2>治める国と時代</h2><div class="ifw-optrow">' +
      '<select id="ifw-player-country" aria-label="治める国">' +
      baseCountries().map(function (c) { return '<option value="' + c.id + '">' + c.flag + " " + esc(c.name) + "</option>"; }).join("") +
      '</select><span class="ifw-optrow" id="ifw-era-row">' +
      '<button class="ifw-opt small" data-era="2026"><b>現代 2026年</b></button>' +
      '<button class="ifw-opt small" data-era="2050"><b>近未来 2050年</b></button></span></div>' +
      '<h2>どんなIF世界にする？</h2><div class="ifw-presets">' +
      PRESETS.map(function (p) {
        return '<button class="ifw-preset" data-preset="' + p.id + '"><span class="ifw-preset-icon">' + p.icon + '</span><b>' + esc(p.title) + '</b><small>' + esc(p.desc) + '</small></button>';
      }).join("") + '</div>' +
      '<h2>自由にIFを書く</h2><div class="ifw-examples ifw-gallery">' +
      ["猫が言葉を話せるようになったら", "人類の平均寿命が150歳になったら", "海底都市が次々に建ったら", "お金が存在しない世界だったら"].map(function (ex) {
        return '<button class="ifw-chip" data-gallery="' + esc(ex) + '">' + esc(ex) + '</button>';
      }).join("") + '</div>' +
      '<div class="ifw-free"><input id="ifw-free-input" maxlength="80" placeholder="例: 日本が世界一の軍事大国だったら">' +
      '<button class="ifw-btn primary" id="ifw-free-start">この世界で開始</button></div>' +
      '<p class="ifw-note">チャット指示はAI（無料枠）が解釈します。今日のAI枠が終わっても、世界は動き続けます。会社・人物は架空です。</p></div>';
    function markOpts() {
      root.querySelectorAll("[data-mode]").forEach(function (b) { b.classList.toggle("on", b.dataset.mode === startOpts.mode); });
      root.querySelectorAll("[data-era]").forEach(function (b) { b.classList.toggle("on", Number(b.dataset.era) === startOpts.startYear); });
      document.getElementById("ifw-player-country").value = startOpts.playerCountry;
    }
    root.querySelectorAll("[data-mode]").forEach(function (b) {
      b.addEventListener("click", function () { startOpts.mode = b.dataset.mode; markOpts(); });
    });
    root.querySelectorAll("[data-era]").forEach(function (b) {
      b.addEventListener("click", function () { startOpts.startYear = Number(b.dataset.era); markOpts(); });
    });
    document.getElementById("ifw-player-country").addEventListener("change", function (ev) { startOpts.playerCountry = ev.target.value; });
    markOpts();
    root.querySelectorAll("[data-preset]").forEach(function (b) {
      b.addEventListener("click", function () {
        var p = PRESETS.filter(function (x) { return x.id === b.dataset.preset; })[0];
        startWorld(newWorld(p.id, p.title, startOpts));
      });
    });
    var cont = document.getElementById("ifw-continue");
    if (cont) cont.addEventListener("click", function () { startWorld(normalizeState(saved)); });
    function startFree(text) {
      startWorld(newWorld("real", text.slice(0, 40), startOpts));
      sendInstruction(text);
    }
    document.getElementById("ifw-daily-start").addEventListener("click", function () { startFree(daily); });
    root.querySelectorAll("[data-gallery]").forEach(function (b) {
      b.addEventListener("click", function () { document.getElementById("ifw-free-input").value = b.dataset.gallery; });
    });
    document.getElementById("ifw-free-start").addEventListener("click", function () {
      var text = document.getElementById("ifw-free-input").value.trim();
      if (!text) return;
      startFree(text);
    });
  }

  function startWorld(s) {
    state = s; selected = null; chatLog = [];
    renderMain(); save(); startTimer();
  }
  function startTimer() {
    stopTimer();
    if (speed === 0) return;
    var interval = speed === 0.2 ? 8000 : speed === 1 ? 2500 : 700;
    timer = setInterval(function () {
      if (state.pendingDecision) return; // 決断待ちのあいだ時間は止まる（ひと息）
      tickYear(state); save(); renderDynamic();
    }, interval);
  }
  function stopTimer() { if (timer) { clearInterval(timer); timer = null; } }

  function renderMain() {
    root.innerHTML =
      '<div class="ifw-app">' +
      '<header class="ifw-head"><div><b>🌐 ' + esc(state.title) + '</b><span class="ifw-year" id="ifw-year"></span></div>' +
      '<div class="ifw-controls">' +
      '<button class="ifw-btn" data-speed="0">⏸</button><button class="ifw-btn" data-speed="0.2">🐢 ゆっくり</button><button class="ifw-btn" data-speed="1">▶ 1年</button><button class="ifw-btn" data-speed="4">⏩ 高速</button>' +
      '<button class="ifw-btn" id="ifw-auto">🤖 決断おまかせ</button>' +
      '<button class="ifw-btn" id="ifw-record">📜 この世界の記録</button>' +
      '<button class="ifw-btn" id="ifw-share">結果をシェア</button><button class="ifw-btn" id="ifw-reset">最初から</button></div></header>' +
      '<div class="ifw-stats" id="ifw-stats"></div>' +
      '<div id="ifw-decision"></div><div id="ifw-record-box"></div>' +
      '<div class="ifw-map" id="ifw-map" aria-label="世界地図（模式図）"></div>' +
      '<canvas id="ifw-graph" width="900" height="150" aria-label="世界GDPの推移グラフ"></canvas>' +
      '<div class="ifw-citizens" id="ifw-citizens"></div>' +
      '<div class="ifw-grid"><section class="ifw-panel">' +
      '<nav class="ifw-tabs">' +
      [["country", "🏳️ 国"], ["company", "🏢 会社"], ["person", "🧑 人"], ["news", "📰 ニュース"], ["chronicle", "📜 年表・目標"]].map(function (t) {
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
    var autoBtn = document.getElementById("ifw-auto");
    function markAuto() { autoBtn.classList.toggle("on", !!state.autoDecisions); autoBtn.textContent = state.autoDecisions ? "🤖 決断おまかせ中" : "🤖 決断おまかせ"; }
    autoBtn.addEventListener("click", function () {
      state.autoDecisions = !state.autoDecisions;
      if (state.autoDecisions && state.pendingDecision) { applyDecision(state, Math.floor(Math.random() * state.pendingDecision.choices.length)); }
      markAuto(); save(); renderDynamic();
    });
    markAuto();
    document.getElementById("ifw-record").addEventListener("click", renderRecord);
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
    var ws = worldScore(state);
    var pc = find(state.countries, state.playerCountry);
    document.getElementById("ifw-stats").innerHTML =
      "<span>世界GDP <b>" + fmt(snap.worldGdp) + "兆ドル</b></span>" +
      "<span>人口 <b>" + fmt(snap.worldPop / 10) + "億人</b></span>" +
      "<span>経済1位 <b>" + topC.flag + " " + esc(topC.name) + "</b></span>" +
      "<span>最大企業 <b>" + esc(topCo.name) + "</b></span>" +
      "<span>治める国 <b>" + (pc ? pc.flag + " " + esc(pc.name) : "-") + "</b>（" + (state.mode === "classic" ? "クラシック" : "オルタナティブ") + "）</span>" +
      "<span>現実との乖離 <b>" + ws.divergence + "</b></span>" +
      "<span>世界スコア <b>" + ws.score + "（" + ws.rank + "）</b></span>" +
      "<span>この世界で生まれた人 <b>" + fmt(state.births / 10) + "億人</b> / 去った人 <b>" + fmt(state.deaths / 10) + "億人</b></span>";
    drawGraph();
    renderMap(); renderCitizens(); renderDecision();
    renderList();
    if (selected) renderDetail();
  }
  function renderMap() {
    var el = document.getElementById("ifw-map"); if (!el) return;
    var maxGdp = Math.max.apply(null, state.countries.map(function (c) { return c.gdp; }));
    el.innerHTML = state.countries.map(function (c) {
      var pos = MAP_POS[c.id] || [50, 50];
      var size = 34 + Math.round(30 * Math.sqrt(c.gdp / maxGdp));
      var hue = Math.round(clamp(c.happy, 0, 100) * 1.2); // 幸福度で色が変わる
      return '<button class="ifw-map-chip' + (c.id === state.playerCountry ? " player" : "") + '" data-map="' + c.id + '"' +
        ' style="left:' + pos[0] + "%;top:" + pos[1] + "%;width:" + size + "px;height:" + size + "px;background:hsl(" + hue + ',65%,82%)"' +
        ' title="' + esc(c.name) + " GDP " + fmt(c.gdp) + '兆ドル">' + c.flag + "<small>" + esc(c.name) + "</small></button>";
    }).join("");
    el.querySelectorAll("[data-map]").forEach(function (b) {
      b.addEventListener("click", function () { tab = "country"; selected = "country:" + b.dataset.map; renderMain(); });
    });
  }
  function renderCitizens() {
    var el = document.getElementById("ifw-citizens"); if (!el) return;
    el.innerHTML = "<h2>🧑‍🤝‍🧑 同じ時代を生きる4人</h2><div class='ifw-citizen-grid'>" +
      state.citizens.map(function (cz) {
        var c = find(state.countries, cz.country);
        return "<div class='ifw-citizen'><b>" + esc(cz.name) + "</b>（" + cz.age + "歳・" + esc(cz.job) + "）<br>" +
          "<span>" + (c ? c.flag + esc(c.name) : "") + " / 幸福度 " + Math.round(cz.happy) + "</span><br><small>" + esc(cz.log) + "</small></div>";
      }).join("") + "</div>";
  }
  function renderDecision() {
    var el = document.getElementById("ifw-decision"); if (!el) return;
    var d = state.pendingDecision;
    if (!d) { el.innerHTML = ""; return; }
    el.innerHTML = "<div class='ifw-decision'><span class='ifw-decision-kind'>⏸ 決断の時（" + esc(d.kind) + "）— 時間が止まっています</span>" +
      "<h2>" + esc(d.title) + "</h2><p>" + esc(d.body) + "</p><div class='ifw-actions'>" +
      d.choices.map(function (ch, i) { return '<button class="ifw-btn primary" data-decision="' + i + '">' + esc(ch.label) + "</button>"; }).join("") +
      "</div></div>";
    el.querySelectorAll("[data-decision]").forEach(function (b) {
      b.addEventListener("click", function () {
        var msg = applyDecision(state, Number(b.dataset.decision));
        if (msg) pushChat("system", msg);
        save(); renderDynamic();
      });
    });
  }
  function renderRecord() {
    var el = document.getElementById("ifw-record-box"); if (!el) return;
    if (el.innerHTML) { el.innerHTML = ""; return; }
    var ws = worldScore(state);
    var snap = snapshot(state);
    el.innerHTML = "<div class='ifw-record'><h2>📜 この世界の記録</h2>" +
      "<p>「" + esc(state.title) + "」" + state.startYear + "年〜" + state.year + "年（" + (state.year - state.startYear) + "年）" +
      " / 世界GDP " + fmt(snap.worldGdp) + "兆ドル / 経済1位 " + esc(snap.topCountry) + " / 最大企業 " + esc(snap.topCompany) +
      "<br>現実との乖離 " + ws.divergence + " / 世界スコア " + ws.score + "（ランク" + ws.rank + "）" +
      " / 目標達成 " + state.goals.filter(function (g) { return g.done; }).length + "/" + state.goals.length + "</p>" +
      (state.chronicle.length ? "<h3>年代記</h3><ul class='ifw-news'>" + state.chronicle.map(function (ch) { return "<li><b>" + ch.year + "年</b> " + esc(ch.text) + "</li>"; }).join("") + "</ul>" : "") +
      (state.highlights.length ? "<h3>ハイライト</h3><ul class='ifw-news'>" + state.highlights.slice(-15).map(function (h) { return "<li>" + esc(h) + "</li>"; }).join("") + "</ul>" : "") +
      "<p class='ifw-note'>この世界にひとこと残すなら、シェアボタンからどうぞ。</p></div>";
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
    if (tab === "chronicle") {
      el.innerHTML = "<h3>🎯 目標</h3><ul class='ifw-news'>" +
        state.goals.map(function (g) { return "<li>" + (g.done ? "✅" : "⬜") + " " + esc(g.label) + "</li>"; }).join("") + "</ul>" +
        "<h3>📜 年代記</h3>" + (state.chronicle.length
          ? "<ul class='ifw-news'>" + state.chronicle.slice().reverse().map(function (ch) { return "<li><b>" + ch.year + "年</b> " + esc(ch.text) + "</li>"; }).join("") + "</ul>"
          : "<p class='ifw-note'>10年ごとに年代記が刻まれます。</p>") +
        "<h3>⭐ ハイライト年表</h3>" + (state.highlights.length
          ? "<ul class='ifw-news'>" + state.highlights.slice().reverse().slice(0, 30).map(function (h) { return "<li>" + esc(h) + "</li>"; }).join("") + "</ul>"
          : "<p class='ifw-note'>操作や決断、AI指示の結果がここに残ります。</p>");
      document.getElementById("ifw-detail").innerHTML = "";
      return;
    }
    var rows = "";
    if (tab === "country") {
      rows = state.countries.slice().sort(function (a, b) { return b.gdp - a.gdp; }).map(function (c) {
        return '<button class="ifw-row" data-sel="country:' + c.id + '"><span>' + c.flag + " " + esc(c.name) + (c.id === state.playerCountry ? " 👑治める国" : "") + '</span><span class="ifw-row-sub">GDP ' + fmt(c.gdp) + "兆 / 技術 " + Math.round(c.tech) + " / 幸福 " + Math.round(c.happy) + "</span>" + bar(c.gdp, 30) + "</button>";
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
    var ws = worldScore(state);
    var lines = ["🌐 IF世界「" + state.title + "」" + state.year + "年",
      "世界GDP " + fmt(snap.worldGdp) + "兆ドル / 経済1位 " + snap.topCountry + " / 最大企業 " + snap.topCompany,
      "現実との乖離 " + ws.divergence + " / 世界スコア " + ws.score + "（ランク" + ws.rank + "）"];
    state.highlights.slice(-3).forEach(function (h) { lines.push("・" + h); });
    lines.push("https://blayce.f5.si/ja/game-lab/if-world/");
    lines.push("#IF世界シミュレーター #Blayce");
    var text = lines.join("\n");
    window.open("https://twitter.com/intent/tweet?text=" + encodeURIComponent(text), "_blank", "noopener");
  }

  renderStart();
})();
