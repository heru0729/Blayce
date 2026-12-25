"use strict";
/* IF世界シミュレーター — Blayceゲーム研究所
   世界シミュレーション本体はブラウザ内で完結。チャット指示だけ
   Cloudflare Worker (Workers AI 無料枠) に送り、構造化された変更を受け取る。
   AIが使えない日は簡易パーサーで指示を部分適用し、世界は動き続ける。 */
(function () {
  var WORKER_URL = "https://blayce-if-world.chantesub0729.workers.dev";
  var SAVE_KEY = "blayce.ifWorld.v1";

  // ---------- 初期データ（国は実在、会社・人物は架空） ----------
  // 初期値は2024年頃の概算（人口=百万人、GDP=兆ドル）。指標0-100はゲーム用の概算。
  function baseCountries() {
    return [
      { id: "jp", iso: "JPN", name: "日本", flag: "🇯🇵", pop: 124, gdp: 4.2, military: 55, tech: 88, happy: 62, stability: 85, allies: ["us", "au"], rivals: ["cn", "ru"] },
      { id: "us", iso: "USA", name: "アメリカ", flag: "🇺🇸", pop: 335, gdp: 27.4, military: 98, tech: 95, happy: 64, stability: 70, allies: ["jp", "gb", "de", "kr", "au", "ca"], rivals: ["cn", "ru"] },
      { id: "cn", iso: "CHN", name: "中国", flag: "🇨🇳", pop: 1410, gdp: 17.8, military: 90, tech: 86, happy: 58, stability: 72, allies: ["ru", "pk"], rivals: ["us", "jp", "in", "tw"] },
      { id: "in", iso: "IND", name: "インド", flag: "🇮🇳", pop: 1430, gdp: 3.6, military: 72, tech: 74, happy: 57, stability: 66, allies: ["jp", "au"], rivals: ["cn", "pk"] },
      { id: "de", iso: "DEU", name: "ドイツ", flag: "🇩🇪", pop: 84, gdp: 4.5, military: 58, tech: 90, happy: 68, stability: 82, allies: ["us", "fr", "pl", "nl"], rivals: ["ru"] },
      { id: "gb", iso: "GBR", name: "イギリス", flag: "🇬🇧", pop: 68, gdp: 3.3, military: 66, tech: 89, happy: 66, stability: 76, allies: ["us", "fr"], rivals: ["ru"] },
      { id: "fr", iso: "FRA", name: "フランス", flag: "🇫🇷", pop: 68, gdp: 3.0, military: 70, tech: 87, happy: 65, stability: 74, allies: ["de", "gb"], rivals: ["ru"] },
      { id: "ru", iso: "RUS", name: "ロシア", flag: "🇷🇺", pop: 144, gdp: 2.0, military: 88, tech: 72, happy: 52, stability: 58, allies: ["cn"], rivals: ["us", "de", "jp", "ua", "pl"] },
      { id: "br", iso: "BRA", name: "ブラジル", flag: "🇧🇷", pop: 216, gdp: 2.2, military: 48, tech: 66, happy: 63, stability: 60, allies: [], rivals: [] },
      { id: "kr", iso: "KOR", name: "韓国", flag: "🇰🇷", pop: 52, gdp: 1.7, military: 68, tech: 91, happy: 60, stability: 78, allies: ["us", "jp"], rivals: [] },
      { id: "au", iso: "AUS", name: "オーストラリア", flag: "🇦🇺", pop: 26, gdp: 1.7, military: 52, tech: 84, happy: 74, stability: 86, allies: ["us", "jp", "nz"], rivals: ["cn"] },
      { id: "ng", iso: "NGA", name: "ナイジェリア", flag: "🇳🇬", pop: 224, gdp: 0.4, military: 40, tech: 48, happy: 55, stability: 50, allies: [], rivals: [] },
      { id: "it", iso: "ITA", name: "イタリア", flag: "🇮🇹", pop: 59, gdp: 2.3, military: 56, tech: 82, happy: 64, stability: 72, allies: ["de", "fr"], rivals: [] },
      { id: "es", iso: "ESP", name: "スペイン", flag: "🇪🇸", pop: 48, gdp: 1.6, military: 52, tech: 80, happy: 66, stability: 74, allies: ["fr", "de"], rivals: [] },
      { id: "nl", iso: "NLD", name: "オランダ", flag: "🇳🇱", pop: 18, gdp: 1.1, military: 50, tech: 88, happy: 76, stability: 84, allies: ["de", "gb"], rivals: [] },
      { id: "ch", iso: "CHE", name: "スイス", flag: "🇨🇭", pop: 9, gdp: 0.9, military: 44, tech: 90, happy: 74, stability: 90, allies: [], rivals: [] },
      { id: "se", iso: "SWE", name: "スウェーデン", flag: "🇸🇪", pop: 10, gdp: 0.6, military: 52, tech: 89, happy: 75, stability: 86, allies: ["fi", "no", "dk"], rivals: ["ru"] },
      { id: "no", iso: "NOR", name: "ノルウェー", flag: "🇳🇴", pop: 5.5, gdp: 0.5, military: 50, tech: 87, happy: 78, stability: 88, allies: ["se", "dk", "gb"], rivals: ["ru"] },
      { id: "dk", iso: "DNK", name: "デンマーク", flag: "🇩🇰", pop: 5.9, gdp: 0.4, military: 48, tech: 87, happy: 79, stability: 88, allies: ["se", "no", "de"], rivals: [] },
      { id: "fi", iso: "FIN", name: "フィンランド", flag: "🇫🇮", pop: 5.6, gdp: 0.3, military: 54, tech: 88, happy: 80, stability: 87, allies: ["se"], rivals: ["ru"] },
      { id: "pl", iso: "POL", name: "ポーランド", flag: "🇵🇱", pop: 37, gdp: 0.8, military: 62, tech: 76, happy: 63, stability: 74, allies: ["de", "us", "ua"], rivals: ["ru"] },
      { id: "ua", iso: "UKR", name: "ウクライナ", flag: "🇺🇦", pop: 38, gdp: 0.2, military: 66, tech: 70, happy: 50, stability: 48, allies: ["pl", "gb", "us"], rivals: ["ru"] },
      { id: "gr", iso: "GRC", name: "ギリシャ", flag: "🇬🇷", pop: 10, gdp: 0.26, military: 50, tech: 72, happy: 62, stability: 68, allies: ["it"], rivals: [] },
      { id: "pt", iso: "PRT", name: "ポルトガル", flag: "🇵🇹", pop: 10, gdp: 0.29, military: 42, tech: 78, happy: 65, stability: 78, allies: ["es"], rivals: [] },
      { id: "tr", iso: "TUR", name: "トルコ", flag: "🇹🇷", pop: 85, gdp: 1.1, military: 74, tech: 74, happy: 58, stability: 62, allies: [], rivals: ["gr"] },
      { id: "sa", iso: "SAU", name: "サウジアラビア", flag: "🇸🇦", pop: 32, gdp: 1.1, military: 66, tech: 72, happy: 62, stability: 70, allies: ["ae", "us"], rivals: ["ir"] },
      { id: "ae", iso: "ARE", name: "アラブ首長国連邦", flag: "🇦🇪", pop: 9.5, gdp: 0.5, military: 58, tech: 80, happy: 68, stability: 80, allies: ["sa"], rivals: [] },
      { id: "ir", iso: "IRN", name: "イラン", flag: "🇮🇷", pop: 89, gdp: 0.4, military: 68, tech: 66, happy: 52, stability: 55, allies: ["ru"], rivals: ["us", "il", "sa"] },
      { id: "iq", iso: "IRQ", name: "イラク", flag: "🇮🇶", pop: 45, gdp: 0.25, military: 48, tech: 52, happy: 50, stability: 45, allies: [], rivals: [] },
      { id: "il", iso: "ISR", name: "イスラエル", flag: "🇮🇱", pop: 10, gdp: 0.5, military: 72, tech: 92, happy: 66, stability: 66, allies: ["us"], rivals: ["ir"] },
      { id: "pk", iso: "PAK", name: "パキスタン", flag: "🇵🇰", pop: 240, gdp: 0.34, military: 64, tech: 58, happy: 52, stability: 50, allies: ["cn"], rivals: ["in"] },
      { id: "bd", iso: "BGD", name: "バングラデシュ", flag: "🇧🇩", pop: 173, gdp: 0.45, military: 42, tech: 55, happy: 56, stability: 54, allies: ["in"], rivals: [] },
      { id: "id", iso: "IDN", name: "インドネシア", flag: "🇮🇩", pop: 278, gdp: 1.4, military: 54, tech: 68, happy: 62, stability: 64, allies: ["au", "sg", "my"], rivals: [] },
      { id: "th", iso: "THA", name: "タイ", flag: "🇹🇭", pop: 72, gdp: 0.51, military: 52, tech: 70, happy: 64, stability: 62, allies: ["jp"], rivals: [] },
      { id: "vn", iso: "VNM", name: "ベトナム", flag: "🇻🇳", pop: 99, gdp: 0.43, military: 58, tech: 68, happy: 63, stability: 70, allies: ["jp"], rivals: [] },
      { id: "ph", iso: "PHL", name: "フィリピン", flag: "🇵🇭", pop: 117, gdp: 0.44, military: 46, tech: 62, happy: 62, stability: 58, allies: ["us", "jp"], rivals: ["cn"] },
      { id: "my", iso: "MYS", name: "マレーシア", flag: "🇲🇾", pop: 34, gdp: 0.4, military: 46, tech: 72, happy: 64, stability: 68, allies: ["sg", "id"], rivals: [] },
      { id: "sg", iso: "SGP", name: "シンガポール", flag: "🇸🇬", pop: 6, gdp: 0.5, military: 56, tech: 93, happy: 70, stability: 88, allies: ["my", "jp", "us"], rivals: [] },
      { id: "tw", iso: "TWN", name: "台湾", flag: "🇹🇼", pop: 24, gdp: 0.76, military: 60, tech: 92, happy: 68, stability: 80, allies: ["us", "jp"], rivals: ["cn"] },
      { id: "nz", iso: "NZL", name: "ニュージーランド", flag: "🇳🇿", pop: 5.2, gdp: 0.25, military: 40, tech: 82, happy: 75, stability: 88, allies: ["au"], rivals: [] },
      { id: "za", iso: "ZAF", name: "南アフリカ", flag: "🇿🇦", pop: 60, gdp: 0.38, military: 44, tech: 62, happy: 54, stability: 52, allies: [], rivals: [] },
      { id: "eg", iso: "EGY", name: "エジプト", flag: "🇪🇬", pop: 113, gdp: 0.4, military: 60, tech: 56, happy: 54, stability: 56, allies: ["sa"], rivals: [] },
      { id: "ke", iso: "KEN", name: "ケニア", flag: "🇰🇪", pop: 55, gdp: 0.11, military: 38, tech: 56, happy: 56, stability: 54, allies: [], rivals: [] },
      { id: "et", iso: "ETH", name: "エチオピア", flag: "🇪🇹", pop: 127, gdp: 0.16, military: 44, tech: 46, happy: 52, stability: 46, allies: [], rivals: [] },
      { id: "ar", iso: "ARG", name: "アルゼンチン", flag: "🇦🇷", pop: 46, gdp: 0.64, military: 42, tech: 68, happy: 60, stability: 56, allies: ["br", "cl"], rivals: [] },
      { id: "cl", iso: "CHL", name: "チリ", flag: "🇨🇱", pop: 20, gdp: 0.34, military: 44, tech: 72, happy: 63, stability: 70, allies: ["ar"], rivals: [] },
      { id: "pe", iso: "PER", name: "ペルー", flag: "🇵🇪", pop: 34, gdp: 0.27, military: 40, tech: 58, happy: 57, stability: 54, allies: ["cl"], rivals: [] },
      { id: "co", iso: "COL", name: "コロンビア", flag: "🇨🇴", pop: 52, gdp: 0.36, military: 46, tech: 60, happy: 59, stability: 52, allies: [], rivals: [] },
      { id: "mx", iso: "MEX", name: "メキシコ", flag: "🇲🇽", pop: 129, gdp: 1.8, military: 48, tech: 70, happy: 62, stability: 58, allies: ["us", "ca"], rivals: [] },
      { id: "ca", iso: "CAN", name: "カナダ", flag: "🇨🇦", pop: 40, gdp: 2.1, military: 56, tech: 88, happy: 72, stability: 84, allies: ["us", "gb", "fr"], rivals: [] }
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


  // ---------- 歴史モード（時代） ----------
  var ERAS = [
    { year: 1900, label: "1900年 明治・列強の時代" },
    { year: 1945, label: "1945年 戦後のはじまり" },
    { year: 2000, label: "2000年 インターネット前夜" },
    { year: 2026, label: "現代 2026年" },
    { year: 2050, label: "近未来 2050年" }
  ];
  // 時代ごとの概算スケールと国別補正（歴史の雰囲気を出すための概算）
  function applyEra(s, eraYear) {
    if (isCountryScope(s)) {
      var f = { 1900: [0.05, 0.45, 34], 1945: [0.12, 0.6, 48], 2000: [0.62, 0.92, 76],
        2026: [1, 1, 130], 2050: [1.5, 0.9, 130] }[eraYear] || [1, 1, 130];
      s.countries.forEach(function (c) {
        c.gdp = Math.max(0.001, c.gdp * f[0]);
        c.pop = Math.max(1, c.pop * f[1]);
        c.tech = clamp(Math.min(c.tech, f[2]) + (eraYear === 2050 ? 12 : 0), 3, 130);
        if (eraYear <= 1945) { c.happy = clamp(c.happy - 12, 5, 100); c.stability = clamp(c.stability - 10, 5, 100); }
      });
      (s.cities || []).forEach(function (city) { city.gdp *= f[0]; city.pop *= f[1]; });
      s.companies.forEach(function (co) { co.cap = Math.max(0.001, co.cap * f[0]); });
      return;
    }
    var conf = {
      1900: { gdp: 0.035, pop: 0.24, techCap: 34, mil: 0.8,
        mod: { gb: [1.9, 30], de: [1.5, 26], fr: [1.3, 22], ru: [1.1, 18], us: [1.5, 16], jp: [0.75, 14], cn: [0.4, -6], in: [0.4, -6], it: [0.9, 14], ua: [0.5, 0] } },
      1945: { gdp: 0.09, pop: 0.31, techCap: 48, mil: 1.0,
        mod: { us: [2.6, 34], ru: [1.3, 30], gb: [1.2, 24], fr: [0.8, 12], de: [0.35, -18], jp: [0.3, -20], it: [0.5, -8], cn: [0.35, -4], in: [0.4, -4], kr: [0.25, -14], ua: [0.4, 6] } },
      2000: { gdp: 0.42, pop: 0.76, techCap: 76, mil: 0.92,
        mod: { us: [1.25, 14], jp: [1.15, 8], cn: [0.28, -8], in: [0.3, -8], ru: [0.5, 4], kr: [0.7, 4] } },
      2026: { gdp: 1, pop: 1, techCap: 130, mil: 1, mod: {} },
      2050: { gdp: 1.9, pop: 1.12, techCap: 130, mil: 1.05, mod: { jp: [0.95, 4], de: [0.95, 4], in: [1.5, 6], ng: [1.3, 2] } }
    }[eraYear] || { gdp: 1, pop: 1, techCap: 130, mil: 1, mod: {} };
    s.countries.forEach(function (c) {
      var m = conf.mod[c.id] || [1, 0];
      c.gdp = Math.max(0.005, c.gdp * conf.gdp * m[0]);
      c.pop = Math.max(0.4, c.pop * conf.pop * (eraYear === 2050 && (c.id === "jp" || c.id === "de") ? 0.82 : 1));
      c.tech = clamp(Math.min(c.tech, conf.techCap) + (eraYear < 2026 ? m[1] * 0.4 : eraYear === 2050 ? 12 : 0), 3, 130);
      c.military = clamp(c.military * conf.mil + m[1], 3, 130);
      if (eraYear <= 1945) { c.happy = clamp(c.happy - 12, 5, 100); c.stability = clamp(c.stability - 10, 5, 100); }
    });
    var capScale = eraYear === 1900 ? 0.004 : eraYear === 1945 ? 0.01 : eraYear === 2000 ? 0.16 : eraYear === 2050 ? 2.4 : 1;
    s.companies.forEach(function (co) {
      co.cap = Math.max(0.001, co.cap * capScale);
      co.innovation = clamp(Math.min(co.innovation, conf.techCap + 8), 5, 130);
      if (eraYear <= 1945) co.sector = co.sector.replace("AI", "計算機").replace("スマホ", "通信機器").replace("半導体", "電気機器").replace("EV", "自動車").replace("フィンテック", "金融").replace("宇宙", "航空");
    });
    s.people.forEach(function (pp) {
      if (eraYear < 2026) { pp.age = 24 + Math.floor(rnd() * 36); pp.wealth *= capScale; }
      if (eraYear === 2050) { pp.age += 24; if (pp.age > 85) { pp.role = "元" + pp.role.replace(/^元/, ""); pp.influence = clamp(pp.influence - 30, 0, 120); } }
    });
  }
  // 実在の歴史事件（節目ニュース＋効果）。クラシックはフル効果、オルタナティブは半分。
  // effects: [国id or "*", field, delta or ratio(gdp/pop/capは倍率)]
  var HIST_EVENTS = {
    1905: { text: "日露戦争が終結。日本が列強の一角に", fx: [["jp","military",10],["jp","happy",6],["ru","stability",-8]] },
    1912: { text: "中華民国が成立。清朝が倒れた", fx: [["cn","stability",-8],["cn","tech",4]] },
    1914: { text: "第一次世界大戦が勃発。ヨーロッパが戦火に包まれる", fx: [["de","gdp",0.92],["fr","gdp",0.9],["gb","gdp",0.94],["ru","stability",-10],["us","gdp",1.05]], decision: true },
    1918: { text: "第一次世界大戦が終結。新しい国際秩序が模索される", fx: [["de","stability",-14],["de","gdp",0.85],["us","military",8]] },
    1923: { text: "関東大震災。東京が壊滅的な被害を受けた", fx: [["jp","gdp",0.94],["jp","happy",-8],["jp","stability",-6]] },
    1929: { text: "世界恐慌が始まる。株価暴落が世界に波及", fx: [["*","gdp",0.9],["*","happy",-6],["us","stability",-10]] },
    1939: { text: "第二次世界大戦が勃発", fx: [["de","military",12],["pl","gdp",0.8],["gb","gdp",0.94],["fr","gdp",0.9]], decision: true },
    1945: { text: "第二次世界大戦が終結。国連が設立された", fx: [["jp","stability",-8],["de","stability",-8],["us","military",10],["*","happy",5]] },
    1950: { text: "朝鮮戦争が勃発。冷戦の最前線に", fx: [["kr","gdp",0.8],["kr","stability",-14],["us","military",6],["cn","military",6]] },
    1961: { text: "人類初の有人宇宙飛行が成功", fx: [["ru","tech",6],["us","tech",5],["*","happy",3]] },
    1962: { text: "キューバ危機。核戦争寸前まで緊張が高まった", fx: [["us","stability",-6],["ru","stability",-6]], decision: true },
    1969: { text: "人類が初めて月面に降り立った", fx: [["us","tech",7],["*","happy",4],["*","tech",2]] },
    1973: { text: "石油危機。エネルギー価格が急騰", fx: [["sa","gdp",1.25],["jp","gdp",0.94],["de","gdp",0.95],["us","gdp",0.96]] },
    1989: { text: "ベルリンの壁が崩壊。冷戦が終わりに向かう", fx: [["de","happy",10],["ru","stability",-10],["*","happy",4]] },
    1991: { text: "ソ連が崩壊。世界は一極化へ", fx: [["ru","gdp",0.8],["ru","military",-16],["us","military",6],["ua","stability",-6]] },
    2001: { text: "アメリカで同時多発テロが発生。安全保障が世界の焦点に", fx: [["us","stability",-10],["us","military",8],["*","happy",-4]] },
    2008: { text: "リーマン・ショック。世界金融危機が広がる", fx: [["*","gdp",0.93],["us","gdp",0.94],["cn","gdp",0.97]] },
    2011: { text: "東日本大震災と原発事故。日本に大きな爪痕", fx: [["jp","gdp",0.97],["jp","happy",-7],["de","tech",3]] },
    2016: { text: "イギリスがEU離脱を国民投票で決定", fx: [["gb","stability",-7],["gb","gdp",0.97],["de","stability",-3]] },
    2020: { text: "新型コロナウイルスが世界的に大流行", fx: [["*","gdp",0.95],["*","happy",-7],["*","tech",3]] },
    2022: { text: "ロシアがウクライナに侵攻。エネルギーと食料価格が急騰", fx: [["ua","gdp",0.7],["ua","stability",-20],["ru","gdp",0.94],["de","gdp",0.97],["*","happy",-3]] },
    2030: { text: "各国が気候目標の達成状況を公表。再生可能エネルギーが過去最高に", fx: [["*","tech",3],["*","happy",2]] },
    2040: { text: "月面基地への定期便が就航。宇宙旅行が富裕層の定番に", fx: [["us","tech",5],["cn","tech",5],["jp","tech",4]] },
    2050: { text: "世界人口がピークに近づく。高齢化対応が各国の課題に", fx: [["jp","pop",0.97],["de","pop",0.98],["in","gdp",1.05]] },
    2060: { text: "核融合発電の商用化が始まり、エネルギー価格が安定", fx: [["*","gdp",1.05],["*","happy",4]] },
    2075: { text: "火星への有人探査が成功。人類の活動圏が広がる", fx: [["*","tech",5],["*","happy",5]] }
  };
  function applyHistEvent(s, ev) {
    var scale = s.mode === "classic" ? 1 : 0.5;
    addNews(s, "📚 歴史の節目: " + ev.text);
    s.highlights.push(s.year + "年: " + ev.text);
    (ev.fx || []).forEach(function (f) {
      var targets = f[0] === "*" ? s.countries : [find(s.countries, f[0])].filter(Boolean);
      targets.forEach(function (c) {
        if (f[1] === "gdp" || f[1] === "pop") c[f[1]] = Math.max(0.005, c[f[1]] * (1 + (f[2] - 1) * scale));
        else c[f[1]] = clamp(c[f[1]] + f[2] * scale, 0, 130);
      });
    });
    if (ev.decision && !s.pendingDecision) {
      var pc = find(s.countries, s.playerCountry) || s.countries[0];
      s.pendingDecision = { year: s.year, kind: "歴史", title: ev.text,
        body: pc.name + "はどう動く？ この決断で歴史が変わるかもしれない。",
        choices: [
          { label: "積極的に関与する", effects: [{ t: "stat", id: pc.id, field: "military", delta: 6 }, { t: "gdp", id: pc.id, ratio: -0.03 }, { t: "stat", id: pc.id, field: "stability", delta: -4 }] },
          { label: "中立を保ち内政に集中", effects: [{ t: "stat", id: pc.id, field: "stability", delta: 5 }, { t: "stat", id: pc.id, field: "happy", delta: 3 }] },
          { label: "国際協調の先頭に立つ", effects: [{ t: "stat", id: pc.id, field: "happy", delta: 5 }, { t: "stat", id: pc.id, field: "tech", delta: 3 }, { t: "gdp", id: pc.id, ratio: 0.02 }] } ] };
      if (autoDecisionOn(s)) autoApplyDecision(s);
    }
  }

  // ---------- 大イベント（災害・疫病・隕石） ----------
  var DISASTER_TYPES = [
    { id: "quake", icon: "🌋", name: "大地震", weight: 30, sev: [0.4, 1], scope: "one" },
    { id: "flood", icon: "🌊", name: "大洪水", weight: 24, sev: [0.3, 0.8], scope: "one" },
    { id: "volcano", icon: "🌋", name: "火山の大噴火", weight: 12, sev: [0.4, 1], scope: "one" },
    { id: "pandemic", icon: "🦠", name: "疫病の大流行", weight: 16, sev: [0.4, 1], scope: "world" },
    { id: "solar", icon: "☀️", name: "太陽嵐による大停電", weight: 10, sev: [0.3, 0.7], scope: "world" },
    { id: "meteor", icon: "☄️", name: "隕石の落下", weight: 8, sev: [0.7, 1.6], scope: "one" }
  ];
  function triggerDisaster(s, typeId, countryId, severity) {
    var type = DISASTER_TYPES.filter(function (t) { return t.id === typeId; })[0] || DISASTER_TYPES[0];
    var sev = severity == null ? type.sev[0] + rnd() * (type.sev[1] - type.sev[0]) : severity;
    var targets = type.scope === "world" ? s.countries.slice()
      : [find(s.countries, countryId) || s.countries[Math.floor(rnd() * s.countries.length)]];
    targets.forEach(function (c) {
      var k = type.scope === "world" ? sev * (0.5 + rnd() * 0.7) : sev;
      c.gdp = Math.max(0.005, c.gdp * (1 - 0.10 * k));
      c.pop = Math.max(0.4, c.pop * (1 - 0.012 * k));
      c.happy = clamp(c.happy - 9 * k, 0, 100);
      c.stability = clamp(c.stability - 8 * k, 0, 100);
    });
    var where = type.scope === "world" ? "世界各地" : targets[0].flag + targets[0].name;
    var msg = type.icon + " 大イベント: " + where + "で" + type.name + "が発生（深刻度 " + Math.round(sev * 100) + "）";
    addNews(s, msg); s.highlights.push(s.year + "年: " + msg);
    s.activeDisasters = s.activeDisasters || [];
    s.activeDisasters.push({ type: type.id, name: type.name, icon: type.icon,
      country: type.scope === "world" ? "*" : targets[0].id, year: s.year,
      severity: Math.round(sev * 100) / 100, recoveryYears: 3 + Math.round(sev * 4) });
    // 治める国が被災したら復興の決断
    var pc = find(s.countries, s.playerCountry);
    if (pc && (type.scope === "world" || targets[0].id === pc.id) && !s.pendingDecision) {
      s.pendingDecision = { year: s.year, kind: "復興", title: type.name + "からの復興",
        body: pc.name + "が" + type.name + "の被害を受けた。復興の方針を決めよう。",
        choices: [
          { label: "大規模な復興予算を投じる", effects: [{ t: "gdp", id: pc.id, ratio: -0.02 }, { t: "stat", id: pc.id, field: "happy", delta: 8 }, { t: "stat", id: pc.id, field: "stability", delta: 6 }] },
          { label: "最新技術で街を作り直す", effects: [{ t: "stat", id: pc.id, field: "tech", delta: 6 }, { t: "gdp", id: pc.id, ratio: 0.02 }, { t: "stat", id: pc.id, field: "happy", delta: 3 }] },
          { label: "国際支援を受け入れる", effects: [{ t: "gdp", id: pc.id, ratio: 0.03 }, { t: "stat", id: pc.id, field: "stability", delta: 3 }] } ] };
      if (autoDecisionOn(s)) autoApplyDecision(s);
    }
    return msg;
  }
  function maybeDisaster(s) {
    if (rnd() >= 0.09) return null; // 年9%程度で大イベント
    var total = DISASTER_TYPES.reduce(function (a, t) { return a + t.weight; }, 0);
    var r = rnd() * total, type = DISASTER_TYPES[0];
    for (var i = 0; i < DISASTER_TYPES.length; i++) { r -= DISASTER_TYPES[i].weight; if (r <= 0) { type = DISASTER_TYPES[i]; break; } }
    // 人口の多い国ほど被災ニュースになりやすい
    var totalPop = s.countries.reduce(function (a, c) { return a + c.pop; }, 0);
    var rr = rnd() * totalPop, target = s.countries[0];
    for (var j = 0; j < s.countries.length; j++) { rr -= s.countries[j].pop; if (rr <= 0) { target = s.countries[j]; break; } }
    return triggerDisaster(s, type.id, target.id);
  }
  function tickDisasters(s) {
    s.activeDisasters = (s.activeDisasters || []).filter(function (d) {
      var age = s.year - d.year;
      if (age <= 0) return true;
      if (age > d.recoveryYears) {
        addNews(s, d.icon + " " + d.name + "（" + d.year + "年）の復興がほぼ完了した");
        return false;
      }
      // 復興需要で少しずつ回復
      var targets = d.country === "*" ? s.countries : [find(s.countries, d.country)].filter(Boolean);
      targets.forEach(function (c) {
        c.gdp *= 1 + 0.012 * d.severity;
        c.happy = clamp(c.happy + 1.2, 0, 100);
        c.stability = clamp(c.stability + 1, 0, 100);
      });
      if (age === 1) addNews(s, d.icon + " " + d.name + "の復興が進んでいる（" + (d.country === "*" ? "世界各地" : (find(s.countries, d.country) || {}).name || "") + "）");
      return true;
    });
  }

  // ---------- 領土（地図の塗り分け） ----------
  function ensureTerritory(s) {
    if (!s.territory) s.territory = {};
    s.countries.forEach(function (c) { if (!s.territory[c.id]) s.territory[c.id] = c.id; });
    return s.territory;
  }
  function territoryOf(s, ownerId) {
    ensureTerritory(s);
    return Object.keys(s.territory).filter(function (k) { return s.territory[k] === ownerId; });
  }
  // 戦争の結果、勝者が敗者の領土を1つ得る（本国は最後まで残す）
  function transferTerritory(s, winnerId, loserId) {
    ensureTerritory(s);
    var owned = territoryOf(s, loserId).filter(function (k) { return k !== loserId; });
    var winner = find(s.countries, winnerId), loser = find(s.countries, loserId);
    if (!winner || !loser) return null;
    if (!owned.length) {
      // 奪える領土がない場合は賠償・影響圏として処理
      loser.gdp *= 0.97; winner.gdp *= 1.01;
      return winner.name + "が" + loser.name + "から賠償と影響圏を獲得";
    }
    var taken = owned[owned.length - 1];
    s.territory[taken] = winnerId;
    var takenCountry = find(s.countries, taken);
    var gain = takenCountry ? takenCountry.gdp * 0.15 : 0;
    winner.gdp += gain; loser.gdp = Math.max(0.005, loser.gdp - gain);
    winner.pop += takenCountry ? takenCountry.pop * 0.1 : 0;
    var msg = winner.name + "が" + (takenCountry ? takenCountry.name : taken) + "の領土を併合した";
    addNews(s, "🗺️ " + msg); s.highlights.push(s.year + "年: " + msg);
    return msg;
  }

  // ---------- 人物に成り代わる（アバター） ----------
  function makeAvatar(s, src) {
    src = src || {};
    var country = find(s.countries, src.country) || find(s.countries, s.playerCountry) || s.countries[0];
    return { name: src.name || CITIZEN_NAMES[Math.floor(rnd() * CITIZEN_NAMES.length)],
      country: country.id, age: src.age == null ? 18 : src.age,
      job: src.job || "学生", wealth: src.wealth == null ? 30 : src.wealth, // 万円
      influence: src.influence == null ? 10 : src.influence,
      happy: src.happy == null ? 60 : src.happy, alive: true, retired: false,
      log: [s.year + "年: " + country.name + "で" + (src.name || "あなた") + "の人生が始まった"],
      pendingChoice: null, nextChoiceYear: s.year + 2 + Math.floor(rnd() * 3), endYear: null };
  }
  var AVATAR_CHOICES = [
    { title: "進路の岐路", body: "安定した仕事か、夢を追うか。人生の分かれ道だ。",
      choices: [
        { label: "安定した仕事に就く", fx: { wealth: 120, happy: 3, influence: 2, job: "会社員" } },
        { label: "夢を追って起業する", fx: { wealth: -80, happy: 8, influence: 12, job: "起業家", gamble: 0.45 } },
        { label: "学び直して専門職へ", fx: { wealth: -30, happy: 4, influence: 6, job: "専門職" } } ] },
    { title: "大きな投資の話", body: "知人から「絶対儲かる」投資話が来た。どうする？",
      choices: [
        { label: "全財産を賭ける", fx: { gambleWealth: 0.4, happy: -4 } },
        { label: "少しだけ投資する", fx: { gambleWealth: 0.75, happy: 2 } },
        { label: "きっぱり断る", fx: { happy: 3, influence: 2 } } ] },
    { title: "社会への関わり", body: "地域の課題に取り組む団体から誘いが来た。",
      choices: [
        { label: "中心メンバーになる", fx: { influence: 14, happy: 7, wealth: -20 } },
        { label: "寄付だけする", fx: { influence: 4, happy: 4, wealth: -50 } },
        { label: "自分の生活を優先する", fx: { wealth: 60, happy: 1 } } ] },
    { title: "移住の誘い", body: "海外で働くチャンスが巡ってきた。",
      choices: [
        { label: "思い切って移住する", fx: { wealth: 200, happy: 6, influence: 6, move: true } },
        { label: "今の国で頑張る", fx: { wealth: 80, happy: 4, influence: 3 } } ] },
    { title: "健康の岐路", body: "健康診断で注意を受けた。生活を見直すか。",
      choices: [
        { label: "生活を徹底的に見直す", fx: { happy: 6, wealth: -40, longevity: 6 } },
        { label: "ほどほどに気をつける", fx: { happy: 2, longevity: 2 } },
        { label: "気にしない", fx: { happy: 4, longevity: -5 } } ] },
    { title: "名声のチャンス", body: "メディアから取材の依頼が来た。有名になるかもしれない。",
      choices: [
        { label: "積極的に発信する", fx: { influence: 18, happy: 3, wealth: 100 } },
        { label: "静かに暮らす", fx: { happy: 7, influence: -2 } } ] }
  ];
  function avatarChoice(s) {
    var a = s.avatar; if (!a || !a.alive) return null;
    var t = AVATAR_CHOICES[Math.floor(rnd() * AVATAR_CHOICES.length)];
    a.pendingChoice = { year: s.year, title: t.title, body: t.body,
      choices: t.choices.map(function (c) { return { label: c.label, fx: c.fx }; }) };
    return a.pendingChoice;
  }
  function applyAvatarChoice(s, idx, opts) {
    var a = s.avatar; if (!a || !a.pendingChoice) return null;
    var choice = a.pendingChoice.choices[clamp(idx, 0, a.pendingChoice.choices.length - 1)];
    var fx = choice.fx || {}, notes = [];
    if (fx.wealth) { a.wealth += fx.wealth; notes.push("資産" + (fx.wealth > 0 ? "+" : "") + fx.wealth + "万円"); }
    if (fx.gambleWealth != null) {
      var win = rnd() < fx.gambleWealth;
      var delta = Math.round(Math.abs(a.wealth) * (win ? 0.9 : -0.6)) + (win ? 100 : -50);
      a.wealth += delta; notes.push(win ? "投資が大当たり！ 資産+" + delta + "万円" : "投資が外れた… 資産" + delta + "万円");
    }
    if (fx.gamble != null && rnd() < fx.gamble) { a.wealth += 600; a.influence += 10; notes.push("事業が軌道に乗った！ 資産+600万円"); }
    if (fx.happy) a.happy = clamp(a.happy + fx.happy, 0, 100);
    if (fx.influence) a.influence = clamp(a.influence + fx.influence, 0, 130);
    if (fx.job) a.job = fx.job;
    if (fx.longevity) a.longevity = (a.longevity || 0) + fx.longevity;
    if (fx.move) {
      var dest = s.countries[Math.floor(rnd() * s.countries.length)];
      a.country = dest.id; notes.push(dest.name + "へ移住した");
    }
    var auto = !!(opts && opts.auto);
    var msg = s.year + "年: 「" + a.pendingChoice.title + "」で" + choice.label + (notes.length ? "（" + notes.join("、") + "）" : "");
    if (auto) {
      msg = "⚡ 神モード自動選択（人生）: 「" + a.pendingChoice.title + "」→ " + choice.label + (notes.length ? "（" + notes.join("、") + "）" : "");
      addNews(s, msg); logAuto(s, "人生", a.pendingChoice.title, choice.label);
      a.log.push(s.year + "年: " + msg);
    } else a.log.push(msg);
    a.pendingChoice = null;
    a.nextChoiceYear = s.year + 3 + Math.floor(rnd() * 4);
    return msg;
  }
  function tickAvatar(s) {
    var a = s.avatar; if (!a || !a.alive) return;
    a.age += 1;
    var home = find(s.countries, a.country);
    var economy = home ? clamp(home.gdp / Math.max(0.1, home.pop) * 2, 0.4, 2.2) : 1;
    if (!a.retired && a.age >= 18 && a.age < 65) a.wealth += Math.round((40 + a.influence * 1.5) * economy);
    if (a.age === 65 && !a.retired) { a.retired = true; a.job = "引退"; a.log.push(s.year + "年: 仕事を引退した"); }
    if (home) a.happy = clamp(a.happy + (home.happy - 60) * 0.04 + (rnd() - 0.5) * 4, 0, 100);
    // 戦争・大イベントの巻き添え
    var atWar = home && home.rivals.length && rnd() < 0.05;
    if (atWar) { a.happy = clamp(a.happy - 8, 0, 100); a.wealth -= 50; a.log.push(s.year + "年: 国際情勢の緊張で生活が苦しくなった"); }
    var disaster = (s.activeDisasters || []).some(function (d) { return d.country === "*" || d.country === a.country; });
    if (disaster && rnd() < 0.5) { a.happy = clamp(a.happy - 6, 0, 100); a.wealth -= 80; a.log.push(s.year + "年: 大イベントの被害を受けた"); }
    if (a.age === 30 && rnd() < 0.6) { a.happy = clamp(a.happy + 6, 0, 100); a.log.push(s.year + "年: 家族が増えた"); }
    var deathChance = a.age > 100 ? 0.6 : a.age > 88 ? 0.16 : a.age > 75 ? 0.05 : a.age > 60 ? 0.012 : 0.0015;
    deathChance *= clamp(1 - (a.longevity || 0) * 0.06, 0.4, 1.6);
    if (rnd() < deathChance) {
      a.alive = false; a.endYear = s.year;
      a.log.push(s.year + "年: " + a.age + "歳で生涯を閉じた");
      addNews(s, "🕯️ " + a.name + "さん（" + a.age + "歳）が生涯を閉じた");
      s.highlights.push(s.year + "年: " + a.name + "の人生が終わった（資産" + Math.round(a.wealth) + "万円・影響力" + Math.round(a.influence) + "）");
      return;
    }
    if (!a.pendingChoice && s.year >= a.nextChoiceYear) {
      avatarChoice(s);
      if (autoAvatarOn(s)) autoApplyAvatarChoice(s); // 神モード: 人生の岐路も自動選択して時間を止めない
    }
  }

  // ---------- 分岐比較 ----------
  function compareStates(a, b) {
    function sum(s) {
      var snap = snapshot(s), ws = worldScore(s);
      var pc = find(s.countries, s.playerCountry);
      return { title: s.title, year: s.year, startYear: s.startYear, worldGdp: Math.round(snap.worldGdp * 10) / 10,
        worldPop: Math.round(snap.worldPop / 10 * 10) / 10, topCountry: snap.topCountry, topCompany: snap.topCompany,
        score: ws.score, rank: ws.rank, divergence: ws.divergence,
        goals: s.goals.filter(function (g) { return g.done; }).length,
        highlights: s.highlights.length,
        playerGdp: pc ? Math.round(pc.gdp * 100) / 100 : null,
        playerHappy: pc ? Math.round(pc.happy) : null,
        territories: territoryOf(s, s.playerCountry).length };
    }
    var sa = sum(a), sb = sum(b);
    return { a: sa, b: sb, diff: {
      year: sb.year - sa.year, worldGdp: Math.round((sb.worldGdp - sa.worldGdp) * 10) / 10,
      score: sb.score - sa.score, divergence: Math.round((sb.divergence - sa.divergence) * 10) / 10,
      highlights: sb.highlights - sa.highlights } };
  }

  var PRESETS = [
    { id: "real", icon: "🌍", title: "現実の世界から", desc: "2026年の世界をそのまま進める",
      apply: function () {} },
    { id: "oil", icon: "🛢️", title: "日本で石油発見", desc: "日本近海で巨大油田が見つかった世界",
      apply: function (s) { var jp = find(s.countries, "jp") || find(s.countries, s.playerCountry) || s.countries[0]; jp.gdp *= 1.35; jp.military += 8; jp.happy += 6;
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
      { id: "gdp-top", label: "治める地域を経済1位にする", done: false },
      { id: "happy80", label: "治める地域の幸福度80到達", done: false },
      { id: "tech100", label: "治める地域の技術100到達", done: false },
      { id: "allies5", label: "同盟・連携を5つ結ぶ", done: false },
      { id: "years50", label: "50年進める", done: false }
    ];
  }
  var TECH_TREE = [
    { id: "internet", name: "高速通信網", tech: 72 }, { id: "ai", name: "汎用AI", tech: 86 },
    { id: "fusion", name: "核融合発電", tech: 96 }, { id: "moon", name: "月面常駐", tech: 100 },
    { id: "longevity", name: "長寿医療", tech: 104 }, { id: "mars", name: "火星移住", tech: 112 },
    { id: "climatefix", name: "気候制御", tech: 118 }];
  var LANGS = { jp:"日本語", kr:"韓国語", cn:"中国語", tw:"中国語", in:"ヒンディー語等", pk:"ウルドゥー語", bd:"ベンガル語", th:"タイ語", vn:"ベトナム語", id:"インドネシア語", my:"マレー語", sg:"英語等", ph:"フィリピン語等", ru:"ロシア語", ua:"ウクライナ語", de:"ドイツ語", fr:"フランス語", es:"スペイン語", pt:"ポルトガル語", it:"イタリア語", nl:"オランダ語", se:"スウェーデン語", no:"ノルウェー語", dk:"デンマーク語", fi:"フィンランド語", pl:"ポーランド語", gr:"ギリシャ語", tr:"トルコ語", sa:"アラビア語", ae:"アラビア語", ir:"ペルシャ語", iq:"アラビア語", eg:"アラビア語", il:"ヘブライ語", br:"ポルトガル語", mx:"スペイン語", ar:"スペイン語", cl:"スペイン語", pe:"スペイン語", co:"スペイン語" };
  var RELIGIONS = { sa:"イスラム教", ae:"イスラム教", ir:"イスラム教", iq:"イスラム教", pk:"イスラム教", bd:"イスラム教", id:"イスラム教", my:"イスラム教", tr:"イスラム教", eg:"イスラム教", ng:"イスラム教/キリスト教", in:"ヒンドゥー教", th:"仏教", jp:"神道/仏教等", kr:"無宗教/キリスト教/仏教", cn:"無宗教/民間信仰等", il:"ユダヤ教" };
  var RESOURCES = ["エネルギー","食料","鉱物","水資源","森林","漁業","観光","半導体材料","レアメタル","再生可能エネルギー"];
  function hashStr(t){var h=0;for(var i=0;i<t.length;i++)h=(h*31+t.charCodeAt(i))>>>0;return h;}
  function defaultSettings(){return {sound:false,music:false,theme:"auto",fontScale:1,decisionFreq:"normal",autoPauseImportant:false,labels:true,capitals:true,lines:true,palette:"normal",tts:false};}
  function normalizeState(s) {
    if (!s) return s;
    s.settings = Object.assign(defaultSettings(), s.settings || {});
    s.world = Object.assign({climate:1.2, space:18, techUnlocked:[], tradeVolume:100}, s.world || {});
    s.mode = s.mode || "alternative";
    s.scope = s.scope || "world";
    s.playerCountry = s.playerCountry || (isCountryScope(s) ? (s.countries[0] && s.countries[0].id) : "jp");
    s.startYear = s.startYear || 2026;
    s.births = s.births || 0; s.deaths = s.deaths || 0;
    s.chronicle = s.chronicle || []; s.highlights = s.highlights || [];
    s.flags = s.flags || {};
    // 神モード。旧セーブの「決断おまかせ」は神モードONとして引き継ぐ
    var legacyAuto = !!(s.autoDecisions || s.watchMode);
    s.god = Object.assign(defaultGod(), s.god || {});
    if (legacyAuto && !s.god.enabled) s.god.enabled = true;
    s.god._migrated = true;
    if (["balanced","peace","growth","chaos"].indexOf(s.god.tendency) < 0) s.god.tendency = "balanced";
    s.autoDecisions = autoDecisionOn(s); s.watchMode = s.autoDecisions;
    s.autoLog = Array.isArray(s.autoLog) ? s.autoLog.slice(-50) : [];
    s.nextDecisionYear = s.nextDecisionYear || (s.year + 8);
    s.pendingDecision = s.pendingDecision || null;
    if (!s.citizens || !s.citizens.length) { s.citizens = []; for (var i = 0; i < 4; i++) s.citizens.push(makeCitizen(s, false)); }
    if (!s.goals) s.goals = makeGoals(s.playerCountry);
    // 旧セーブ互換: 50か国化で増えた国を補完し、新機能の状態を用意する
    // 国モード（県・州単位）では区画が countries に入っているので世界50か国は足さない
    var base = isCountryScope(s) ? [] : baseCountries();
    base.forEach(function (bc) { if (!find(s.countries, bc.id)) s.countries.push(bc); });
    if (!s.cities) s.cities = baseCities(s);
    if (!s.railways) { s.railways = []; initialRailways(s); }
    if (s.budget == null) {
      s.budget = isCountryScope(s)
        ? Math.round(s.countries.reduce(function (a, c) { return a + c.gdp; }, 0) * 0.08 * 1000) / 1000
        : Math.round(((find(s.countries, s.playerCountry) || { gdp: 4 }).gdp) * 0.25 * 1000) / 1000;
    }
    s.countries.forEach(function (c) {
      var bc = base.filter(function (x) { return x.id === c.id; })[0];
      if (bc && !c.iso) c.iso = bc.iso;
      c.allies = c.allies || []; c.rivals = c.rivals || [];
      var h = hashStr(c.id);
      if (c.resources == null) c.resources = 25 + h % 70;
      if (!c.resourceType) c.resourceType = RESOURCES[h % RESOURCES.length];
      if (!c.language) c.language = LANGS[c.id] || "英語等";
      if (!c.religion) c.religion = RELIGIONS[c.id] || "キリスト教等";
      if (c.climateRisk == null) c.climateRisk = 20 + (h >> 3) % 75;
      if (c.trade == null) c.trade = clamp(35 + c.allies.length * 9 + (h >> 5) % 25, 0, 130);
      if (!c.ageGroups) c.ageGroups = [22 + h % 10, 58, 0].map(function(v,i,a){return i<2?v:100-a[0]-a[1];});
    });
    s.companies.forEach(function(co,i){ if(!co.rivalId){var o=s.companies[(i+3)%s.companies.length]; co.rivalId=o&&o.id!==co.id?o.id:null;} });
    s.people.forEach(function(pp,i){ if(pp.successor==null) pp.successor=""; if(!pp.relations){var o=s.people[(i+2)%s.people.length]; pp.relations=o&&o.id!==pp.id?[{id:o.id,type:i%3===0?"ライバル":i%3===1?"盟友":"知人"}]:[];} });
    ensureTerritory(s);
    s.activeDisasters = s.activeDisasters || [];
    s.avatar = s.avatar || null;
    s.aiChronicle = s.aiChronicle || { enabled: false, used: 0 };
    s.pendingChronicleYear = s.pendingChronicleYear || null;
    if (!s.baseline) s.baseline = { year: s.year, worldGdp: snapshot(s).worldGdp,
      countries: s.countries.map(function (c) { return { id: c.id, gdp: c.gdp, happy: c.happy, tech: c.tech }; }) };
    return s;
  }

  function newWorld(presetId, title, opts) {
    opts = opts || {};
    var eraYear = [1900, 1945, 2000, 2026, 2050].indexOf(opts.startYear) >= 0 ? opts.startYear : 2026;
    var scope = opts.scope && opts.scope !== "world" ? opts.scope : "world";
    var units = null;
    if (scope !== "world") {
      var unitsData = opts.units ||
        (typeof window !== "undefined" && window.IFW_ADMIN1 && window.IFW_ADMIN1[scope]) ||
        (scope === "jp" ? japanUnits().map(function (u) { return { id: u.id, name: u.name }; }) : null);
      units = countryUnits(scope, unitsData);
      if (!units || !units.length) { scope = "world"; units = null; }
    }
    var s = {
      year: eraYear, title: title || "IF世界", preset: presetId || "real",
      mode: opts.mode === "classic" ? "classic" : "alternative",
      scope: scope,
      playerCountry: opts.playerCountry || (scope === "world" ? "jp" : null),
      startYear: eraYear,
      countries: units || baseCountries(), companies: [], people: [],
      cities: [], railways: [], budget: null,
      news: [], flags: {}, history: [], highlights: [], chronicle: [],
      births: 0, deaths: 0, autoDecisions: false, watchMode: false, autoLog: [],
      god: Object.assign(defaultGod(), { enabled: !!(opts.godMode || opts.watchMode) },
        (opts.god && typeof opts.god === "object") ? opts.god : {}),
      pendingDecision: null,
      activeDisasters: [], avatar: null, aiChronicle: { enabled: !!opts.aiChronicle, used: 0 },
      pendingChronicleYear: null
    };
    if (isCountryScope(s)) {
      s.cities = baseCities(s);
      s.companies = scopeCompanies(s);
      s.people = scopePeople(s);
      if (!find(s.countries, s.playerCountry))
        s.playerCountry = s.countries.slice().sort(function (a, b) { return b.pop - a.pop; })[0].id;
    } else {
      s.companies = baseCompanies(); s.people = basePeople();
    }
    applyEra(s, eraYear);
    ensureTerritory(s);
    var preset = PRESETS.filter(function (p) { return p.id === s.preset; })[0] || PRESETS[0];
    preset.apply(s);
    var pc = find(s.countries, s.playerCountry) || s.countries[0];
    s.playerCountry = pc.id;
    addNews(s, "IF世界「" + s.title + "」が始まった。あなたは" + pc.flag + pc.name + "を治める" +
      (isCountryScope(s) ? "（" + (find(baseCountries(), s.scope) || {}).name + "の" + unitLabel(s) + "単位モード）" : ""));
    if (s.god.enabled) addNews(s, "⚡ 神モードで開始。決断は自動で選ばれ、時間は止まらず流れていく（設定でカスタム可能）");
    s.nextDecisionYear = s.year + 6 + Math.floor(rnd() * 5);
    s.history.push(snapshot(s));
    s.baseline = { year: s.year, worldGdp: snapshot(s).worldGdp,
      countries: s.countries.map(function (c) { return { id: c.id, gdp: c.gdp, happy: c.happy, tech: c.tech }; }) };
    s.citizens = []; for (var i = 0; i < 4; i++) s.citizens.push(makeCitizen(s, i === 0));
    s.goals = makeGoals(s.playerCountry);
    if (opts.avatar) s.avatar = makeAvatar(s, { country: s.playerCountry });
    normalizeState(s);
    if (!s.railways.length) initialRailways(s);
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
      var growth = 0.008 + (c.tech - 70) * 0.00045 + (c.stability - 70) * 0.0004 + (rnd() - 0.5) * 0.03 * variance;
      if (s.year < 1950) growth += 0.02; else if (s.year < 2000) growth += 0.013; // 歴史モードの長期成長
      if (s.flags.aiAwake) growth += 0.008;
      if (s.flags.magic) growth += 0.004;
      c.gdp = Math.max(isCountryScope(s) ? 0.001 : 0.05, c.gdp * (1 + growth));
      var popGrowth = isCountryScope(s)
        ? (s.scope === "jp" ? (c.pop > 700 ? 0.001 : -0.004) : 0.003)
        : c.pop > 500 ? 0.004 : (c.id === "jp" || c.id === "de" ? -0.002 : 0.006);
      c.pop = Math.max(1, c.pop * (1 + popGrowth + (rnd() - 0.5) * 0.002));
      c.tech = clamp(c.tech + (rnd() - (c.tech < 70 ? 0.12 : 0.35)) * 1.3, 0, 130);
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
    tickDisasters(s);
    maybeDisaster(s);
    tickRailways(s);
    if (!isCountryScope(s) && HIST_EVENTS[s.year]) applyHistEvent(s, HIST_EVENTS[s.year]);
    tickAvatar(s);
    if (s.flags.dino && rnd() < 0.3) addNews(s, "恐竜と人間の共存をめぐる新しい法律が議論されている");
    if (s.flags.aiAwake && rnd() < 0.3) addNews(s, "AIアリスが新しい提案を世界に提示。賛否が分かれている");
    if (!isCountryScope(s) && s.mode === "classic" && CLASSIC_MILESTONES[s.year] && !HIST_EVENTS[s.year]) addNews(s, CLASSIC_MILESTONES[s.year]);
    // 世界システム: 気候・宇宙・技術ツリー・貿易・会社競争・人物後継
    normalizeState(s);
    var avgTech = s.countries.reduce(function(a,c){return a+c.tech;},0)/s.countries.length;
    s.world.climate = clamp(s.world.climate + 0.018 - Math.max(0,avgTech-90)*0.0006 + (s.flags.magic?-0.004:0), 0, 6);
    s.world.space = clamp(s.world.space + 0.22 + Math.max(0,avgTech-62)*0.045 + (s.flags.space?0.8:0), 0, 100);
    s.world.tradeVolume = clamp(s.world.tradeVolume + (rnd()-0.46)*3, 40, 220);
    s.countries.forEach(function(c){
      c.trade = clamp(c.trade + c.allies.length*0.25 - c.rivals.length*0.35 + (rnd()-0.5)*2, 0, 130);
      c.gdp = Math.max(0.005, c.gdp * (1 + (c.trade-60)*0.00012 - Math.max(0,s.world.climate-1.5)*c.climateRisk*0.000012));
      c.resources = clamp(c.resources + (rnd()-0.52)*1.2, 0, 130);
      var young=clamp(c.ageGroups[0]+(rnd()-0.53)*0.25,8,42), old=clamp(c.ageGroups[2]+0.08+(rnd()-0.5)*0.2,4,45);
      c.ageGroups=[young, Math.max(20,100-young-old), old];
      var sum=c.ageGroups[0]+c.ageGroups[1]+c.ageGroups[2]; c.ageGroups=c.ageGroups.map(function(v){return v/sum*100;});
    });
    TECH_TREE.forEach(function(t){
      if (avgTech >= t.tech && s.world.techUnlocked.indexOf(t.id) < 0) {
        s.world.techUnlocked.push(t.id);
        addNews(s, "🔬 技術ツリー解放: 「" + t.name + "」が実用化された");
        s.highlights.push(s.year + "年: " + t.name + "が実用化");
        if (t.id === "climatefix") s.world.climate = Math.max(0.6, s.world.climate - 0.5);
        if (t.id === "moon" || t.id === "mars") s.world.space = clamp(s.world.space + 18, 0, 100);
      }
    });
    if (s.companies.length >= 2 && rnd() < 0.42) {
      var coA = s.companies[Math.floor(rnd()*s.companies.length)];
      var coB = find(s.companies, coA.rivalId) || s.companies[Math.floor(rnd()*s.companies.length)];
      if (coB && coB.id !== coA.id) {
        var win = (coA.innovation + rnd()*35) > (coB.innovation + rnd()*35) ? coA : coB;
        var lose = win === coA ? coB : coA;
        win.cap *= 1.06; lose.cap *= 0.95; win.mood = clamp(win.mood+5,0,100); lose.mood = clamp(lose.mood-5,0,100);
        addNews(s, "🏢 " + win.name + "が" + lose.name + "との競争で優位に立った");
      }
    }
    s.people.forEach(function(pp){
      if (pp.age >= 78 && !pp.successor && rnd() < 0.35) {
        pp.successor = CITIZEN_NAMES[Math.floor(rnd()*CITIZEN_NAMES.length)] + "（後継候補）";
        addNews(s, "🧑 " + pp.name + "の後継候補として" + pp.successor + "が浮上");
      }
      if (pp.age > 92 && rnd() < 0.22 && pp.role.indexOf("元") !== 0) {
        var oldRole = pp.role; pp.role = "元" + oldRole; pp.influence = clamp(pp.influence-28,0,120);
        if (pp.successor) { pp.successor = ""; addNews(s, "🧑 " + pp.name + "が引退し、後継体制へ移行した"); }
      }
    });
    s.history.push(snapshot(s));
    if (s.history.length > 300) s.history.shift();
    // 10年ごとの年代記（ルールベース生成、AI枠を使わない）
    if (s.year % 10 === 0) {
      var snap = snapshot(s);
      var decadeNews = s.news.filter(function (n) { return n.year > s.year - 10; }).length;
      var text = (s.year - 10) + "年代: " + (isCountryScope(s) ? "全体の経済規模は" : "世界GDPは") + fmtNum(snap.worldGdp) + moneyUnit(s) + "、経済1位は" + snap.topCountry +
        "、最大企業は" + snap.topCompany + "。この10年で" + decadeNews + "件の出来事が記録された。";
      s.chronicle.push({ year: s.year, text: text });
      addNews(s, "📜 年代記 — " + text);
      if (s.aiChronicle && s.aiChronicle.enabled && s.aiChronicle.used < 6) s.pendingChronicleYear = s.year;
    }
    checkGoals(s);
    // 決断イベントの発生（通常はUIが時間を止める。神モードの自動選択ON時は止めずに自動で選ぶ）
    if (!s.pendingDecision && s.year >= s.nextDecisionYear) {
      s.pendingDecision = makeDecision(s);
      if (autoDecisionOn(s)) autoApplyDecision(s);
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


  // ---------- 神モード（設定でカスタム可能） ----------
  // 決断・人生の岐路の自動選択、指標の直接編集、災害発動、時間ジャンプを
  // 1つのモードにまとめ、各項目は state.god で個別にON/OFFできる。
  function defaultGod() {
    return { enabled: false, used: false, autoDecision: true, autoAvatar: true, editStats: true,
      disasters: true, timeJump: true, pauseImportant: false, tendency: "balanced" };
  }
  function godSettings(s) { return Object.assign(defaultGod(), (s && s.god) || {}); }
  function isGodMode(s) { return !!godSettings(s).enabled; }
  function autoDecisionOn(s) { var g = godSettings(s); return !!(g.enabled && g.autoDecision); }
  function autoAvatarOn(s) { var g = godSettings(s); return !!(g.enabled && g.autoAvatar); }
  function logAuto(s, kind, title, label) {
    s.autoLog = Array.isArray(s.autoLog) ? s.autoLog : [];
    s.autoLog.push({ year: s.year, kind: kind, title: title, label: label });
    if (s.autoLog.length > 50) s.autoLog = s.autoLog.slice(-50);
  }
  function pickWeightedIndex(weights) {
    var total = weights.reduce(function (a, w) { return a + Math.max(0.01, w); }, 0);
    var r = rnd() * total;
    for (var i = 0; i < weights.length; i++) { r -= Math.max(0.01, weights[i]); if (r <= 0) return i; }
    return weights.length - 1;
  }
  // 治める国の状態と傾向（平和/発展/カオス）で重み付けして自動選択する
  function decisionWeights(s, d) {
    var pc = find(s.countries, s.playerCountry) || s.countries[0];
    var tendency = godSettings(s).tendency;
    return d.choices.map(function (choice) {
      var score = 0;
      (choice.effects || []).forEach(function (e) {
        if (e.t === "stat") {
          var cur = pc[e.field] == null ? 60 : pc[e.field];
          var need = clamp((78 - cur) / 28, -0.8, 2); // 低い指標ほど伸ばす選択を優先
          var w = e.delta * (0.55 + Math.max(0, need) * 0.45);
          if (tendency === "peace" && (e.field === "happy" || e.field === "stability")) w *= 1.9;
          if (tendency === "peace" && e.field === "military" && e.delta > 0) w *= 0.25;
          if (tendency === "growth" && (e.field === "tech" || e.field === "military")) w *= 1.7;
          if (tendency === "chaos") w = Math.abs(w) * 0.7 + (e.delta < 0 ? 1.2 : 0);
          score += w;
        } else if (e.t === "gdp") {
          score += e.ratio * (tendency === "growth" ? 70 : tendency === "chaos" ? Math.abs(e.ratio) * 30 : 42);
        } else if (e.t === "cap") score += e.ratio * 1.6;
        else if (e.t === "ally") score += tendency === "peace" ? 3.2 : pc.allies.length < 3 ? 2 : 0.6;
        else if (e.t === "rival") score += tendency === "chaos" ? 3 : tendency === "peace" ? -3.5 : pc.military < 60 ? -1.6 : -0.3;
      });
      if (tendency === "chaos") score += rnd() * 2.4; // カオスは振れ幅も大きく
      return Math.exp(clamp(score * 0.32, -2.2, 3));
    });
  }
  function autoApplyDecision(s) {
    if (!s.pendingDecision) return null;
    return applyDecision(s, pickWeightedIndex(decisionWeights(s, s.pendingDecision)), { auto: true });
  }
  function avatarWeights(s) {
    var a = s.avatar; if (!a || !a.pendingChoice) return [];
    var tendency = godSettings(s).tendency;
    var home = find(s.countries, a.country);
    return a.pendingChoice.choices.map(function (choice) {
      var fx = choice.fx || {}, score = 0;
      if (fx.wealth) score += fx.wealth / 90 * (a.wealth < 200 ? 1.5 : 0.8);
      if (fx.happy) score += fx.happy * (a.happy < 55 ? 0.55 : 0.28) * (tendency === "peace" ? 1.8 : 1);
      if (fx.influence) score += fx.influence * (a.age < 45 ? 0.22 : 0.08) * (tendency === "growth" ? 1.6 : 1);
      if (fx.longevity) score += fx.longevity * (a.age > 55 ? 0.7 : 0.25);
      if (fx.gamble != null) score += tendency === "chaos" ? 2.2 : a.wealth < 150 ? -1.6 : 0.2;
      if (fx.gambleWealth != null) score += tendency === "chaos" ? 2.4 : fx.gambleWealth < 0.6 ? -2 : -0.4;
      if (fx.move) score += home && home.happy < 55 ? 1.4 : 0.1;
      if (tendency === "chaos") score += rnd() * 2;
      return Math.exp(clamp(score * 0.4, -2.2, 3));
    });
  }
  function autoApplyAvatarChoice(s) {
    if (!s.avatar || !s.avatar.pendingChoice) return null;
    return applyAvatarChoice(s, pickWeightedIndex(avatarWeights(s)), { auto: true });
  }
  // 神モードON/設定変更時に、待ち状態の決断・岐路を自動選択で消化する
  function resolvePendingAuto(s) {
    var msgs = [];
    if (autoDecisionOn(s) && s.pendingDecision) { var m1 = autoApplyDecision(s); if (m1) msgs.push(m1); }
    if (autoAvatarOn(s) && s.avatar && s.avatar.pendingChoice) { var m2 = autoApplyAvatarChoice(s); if (m2) msgs.push(m2); }
    return msgs;
  }
  function setGodMode(s, on, custom) {
    normalizeState(s);
    s.god.enabled = !!on;
    if (custom && typeof custom === "object") Object.assign(s.god, custom);
    s.autoDecisions = autoDecisionOn(s); s.watchMode = s.autoDecisions;
    return on ? resolvePendingAuto(s) : [];
  }
  // 神の介入: 指標の直接編集
  function godEditStat(s, countryId, field, delta) {
    var c = find(s.countries, countryId); if (!c) return null;
    var label;
    if (field === "gdp") { c.gdp = Math.max(0.005, c.gdp * (1 + delta)); label = "GDP " + (delta > 0 ? "+" : "") + Math.round(delta * 100) + "%"; }
    else if (field === "pop") { c.pop = Math.max(0.4, c.pop * (1 + delta)); label = "人口 " + (delta > 0 ? "+" : "") + Math.round(delta * 100) + "%"; }
    else if (["military","tech","happy","stability"].indexOf(field) >= 0) {
      c[field] = clamp(c[field] + delta, 0, 130);
      label = ({ military: "軍事", tech: "技術", happy: "幸福度", stability: "安定度" })[field] + " " + (delta > 0 ? "+" : "") + delta;
    } else return null;
    s.god = Object.assign(defaultGod(), s.god || {}); s.god.used = true;
    var msg = "⚡ 神の介入: " + c.flag + c.name + "の" + label;
    addNews(s, msg); s.highlights.push(s.year + "年: " + msg);
    return msg;
  }


  // 神の介入: 直接編集・関係・領土・災害・世界全体・神の声
  // 許可項目は state.god の設定（editStats / disasters / timeJump）でカスタムできる
  function godLog(s, msg) {
    s.god = Object.assign(defaultGod(), s.god || {});
    s.god.used = true;
    var text = "⚡ 神の介入: " + msg;
    addNews(s, text); s.highlights.push(s.year + "年: " + text);
    return text;
  }
  var GOD_FIELDS = {
    country: { pop: [0.1, 3000, "人口（百万人）"], gdp: [0.005, 200, "GDP（兆ドル）"], military: [0, 130, "軍事"], tech: [0, 130, "技術"], happy: [0, 100, "幸福度"], stability: [0, 100, "安定度"], resources: [0, 130, "資源"], trade: [0, 130, "貿易"], climateRisk: [0, 130, "気候リスク"] },
    company: { cap: [0.001, 50, "時価総額（兆ドル）"], innovation: [0, 130, "革新性"], mood: [0, 100, "市場の期待"] },
    person: { age: [0, 150, "年齢"], influence: [0, 130, "影響力"], wealth: [0, 1000, "資産（億ドル）"] }
  };
  function godGate(s, kind) {
    var g = godSettings(s);
    if (!g.enabled) return false;
    if (kind === "edit" && !g.editStats) return false;
    if (kind === "disaster" && !g.disasters) return false;
    if (kind === "time" && !g.timeJump) return false;
    return true;
  }
  function godEdit(s, type, id, field, value) {
    if (!godGate(s, "edit")) return null;
    var spec = GOD_FIELDS[type] && GOD_FIELDS[type][field];
    var list = type === "country" ? s.countries : type === "company" ? s.companies : type === "person" ? s.people : null;
    var target = list && find(list, id);
    var v = Number(value);
    if (!spec || !target || !isFinite(v)) return null;
    var before = target[field];
    target[field] = clamp(v, spec[0], spec[1]);
    return godLog(s, target.name + "の" + spec[2] + "を " + Math.round(before * 100) / 100 + " → " + Math.round(target[field] * 100) / 100 + " に変えた");
  }
  function godAddCompany(s, data) {
    if (!godGate(s, "edit") || !data || !String(data.name || "").trim() || s.companies.length >= 60) return null;
    var co = { id: "god-co-" + Date.now().toString(36) + Math.floor(rnd() * 9999),
      name: String(data.name).trim().slice(0, 30), sector: String(data.sector || "新興").slice(0, 20),
      country: find(s.countries, data.country) ? data.country : s.playerCountry,
      cap: clamp(Number(data.cap) || 0.1, 0.001, 50), innovation: clamp(Number(data.innovation) || 80, 0, 130), mood: 65, rivalId: null };
    s.companies.push(co);
    godLog(s, "新会社「" + co.name + "」を創造した");
    return co;
  }
  function godRemoveCompany(s, id) {
    if (!godGate(s, "edit") || s.companies.length <= 1) return null;
    var co = find(s.companies, id); if (!co) return null;
    s.companies = s.companies.filter(function (x) { return x.id !== id; });
    s.companies.forEach(function (x) { if (x.rivalId === id) x.rivalId = null; });
    return godLog(s, "会社「" + co.name + "」を世界から消した");
  }
  function godAddPerson(s, data) {
    if (!godGate(s, "edit") || !data || !String(data.name || "").trim() || s.people.length >= 60) return null;
    var p = { id: "god-p-" + Date.now().toString(36) + Math.floor(rnd() * 9999),
      name: String(data.name).trim().slice(0, 30), role: String(data.role || "謎の人物").slice(0, 30),
      country: find(s.countries, data.country) ? data.country : s.playerCountry,
      age: clamp(Number(data.age) || 40, 0, 150), influence: clamp(Number(data.influence) || 60, 0, 130),
      wealth: clamp(Number(data.wealth) || 0.1, 0, 1000), successor: "", relations: [] };
    s.people.push(p);
    godLog(s, "新人物「" + p.name + "」を世界に送り込んだ");
    return p;
  }
  function godRemovePerson(s, id) {
    if (!godGate(s, "edit") || s.people.length <= 1) return null;
    var p = find(s.people, id); if (!p) return null;
    s.people = s.people.filter(function (x) { return x.id !== id; });
    s.people.forEach(function (x) { x.relations = (x.relations || []).filter(function (r) { return r.id !== id; }); });
    return godLog(s, "人物「" + p.name + "」を世界から消した");
  }
  function godRelation(s, aId, bId, type) {
    if (!godGate(s, "edit") || aId === bId) return null;
    var a = find(s.countries, aId), b = find(s.countries, bId);
    if (!a || !b) return null;
    function add(list, id) { if (list.indexOf(id) < 0) list.push(id); }
    function remove(list, id) { return list.filter(function (x) { return x !== id; }); }
    var label;
    if (type === "ally") {
      add(a.allies, b.id); add(b.allies, a.id);
      a.rivals = remove(a.rivals, b.id); b.rivals = remove(b.rivals, a.id);
      label = a.name + "と" + b.name + "を同盟にした";
    } else if (type === "rival" || type === "war") {
      add(a.rivals, b.id); add(b.rivals, a.id);
      a.allies = remove(a.allies, b.id); b.allies = remove(b.allies, a.id);
      if (type === "war") {
        [a, b].forEach(function (c) { c.gdp *= 0.98; c.stability = clamp(c.stability - 5, 0, 100); c.happy = clamp(c.happy - 4, 0, 100); });
        label = a.name + "と" + b.name + "を開戦させた";
      } else label = a.name + "と" + b.name + "を対立させた";
    } else if (type === "peace") {
      a.allies = remove(a.allies, b.id); b.allies = remove(b.allies, a.id);
      a.rivals = remove(a.rivals, b.id); b.rivals = remove(b.rivals, a.id);
      [a, b].forEach(function (c) { c.happy = clamp(c.happy + 3, 0, 100); c.stability = clamp(c.stability + 3, 0, 100); });
      label = a.name + "と" + b.name + "に和平をもたらした";
    } else return null;
    return godLog(s, label);
  }
  function godTerritory(s, territoryId, ownerId) {
    if (!godGate(s, "edit")) return null;
    var land = find(s.countries, territoryId), owner = find(s.countries, ownerId);
    if (!land || !owner) return null;
    ensureTerritory(s);
    s.territory[territoryId] = ownerId;
    return godLog(s, territoryId === ownerId
      ? land.name + "を独立させた"
      : land.name + "の領土を" + owner.name + "領にした");
  }
  function godDisaster(s, typeId, countryId) {
    if (!godGate(s, "disaster")) return null;
    s.god = Object.assign(defaultGod(), s.god || {}); s.god.used = true;
    var msg = triggerDisaster(s, typeId, countryId);
    addNews(s, "⚡ 神の介入: 天変地異を呼び起こした");
    return msg;
  }
  function godStopDisasters(s, countryId) {
    if (!godGate(s, "disaster")) return null;
    if (!(s.activeDisasters || []).length) return null;
    var stopped = s.activeDisasters.filter(function (d) { return !countryId || d.country === countryId || d.country === "*"; });
    if (!stopped.length) return null;
    s.activeDisasters = s.activeDisasters.filter(function (d) { return stopped.indexOf(d) < 0; });
    stopped.forEach(function (d) {
      var targets = d.country === "*" ? s.countries : [find(s.countries, d.country)].filter(Boolean);
      targets.forEach(function (c) { c.happy = clamp(c.happy + 4, 0, 100); c.stability = clamp(c.stability + 4, 0, 100); });
    });
    return godLog(s, "災害を止め、復興を完了させた（" + stopped.length + "件）");
  }
  function godWorld(s, action, value) {
    if (action === "jump-year") {
      if (!godGate(s, "time")) return null;
      var target = Math.round(Number(value));
      if (!isFinite(target)) return null;
      target = clamp(target, 1800, 3000);
      var from = s.year, delta = target - from;
      s.year = target;
      s.pendingDecision = null; s.pendingChronicleYear = null;
      if (s.nextDecisionYear <= s.year) s.nextDecisionYear = s.year + 6;
      if (s.avatar && s.avatar.nextChoiceYear != null) s.avatar.nextChoiceYear += delta;
      s.history.push(snapshot(s));
      return godLog(s, "時を" + from + "年から" + target + "年へ" + (delta >= 0 ? "進めた" : "戻した"));
    }
    if (!godGate(s, "edit")) return null;
    var v = Number(value);
    if (action === "gdp-scale") {
      if (!isFinite(v)) return null;
      var ratio = clamp(v, 0.1, 5);
      s.countries.forEach(function (c) { c.gdp = Math.max(0.005, c.gdp * ratio); });
      return godLog(s, "世界全体のGDPを" + Math.round(ratio * 100) + "%にした");
    }
    if (action === "unlock-tech") {
      var targets = value === "all" ? TECH_TREE : TECH_TREE.filter(function (t) { return t.id === value; });
      var added = [];
      targets.forEach(function (t) {
        if (s.world.techUnlocked.indexOf(t.id) < 0) { s.world.techUnlocked.push(t.id); added.push(t.name); }
      });
      if (!added.length) return null;
      if (added.indexOf("気候制御") >= 0) s.world.climate = Math.max(0.6, s.world.climate - 0.5);
      return godLog(s, "技術「" + added.join("、") + "」を解放した");
    }
    if (action === "climate" && isFinite(v)) {
      s.world.climate = clamp(v, 0, 6);
      return godLog(s, "気温上昇を+" + Math.round(s.world.climate * 100) / 100 + "℃に変えた");
    }
    if (action === "space" && isFinite(v)) {
      s.world.space = clamp(v, 0, 100);
      return godLog(s, "宇宙開発の進捗を" + Math.round(s.world.space) + "%にした");
    }
    if (action === "trade" && isFinite(v)) {
      s.world.tradeVolume = clamp(v, 0, 300);
      return godLog(s, "世界貿易指数を" + Math.round(s.world.tradeVolume) + "にした");
    }
    return null;
  }
  function godVoice(s, text) {
    if (!godGate(s, "voice")) return null;
    var t = String(text || "").trim().slice(0, 120);
    if (!t) return null;
    s.god = Object.assign(defaultGod(), s.god || {}); s.god.used = true;
    var msg = "📣 神の声: 「" + t + "」";
    addNews(s, msg); s.highlights.push(s.year + "年: " + msg);
    return msg;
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
  function applyDecision(s, choiceIdx, opts) {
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
    var auto = !!(opts && opts.auto);
    var msg = (auto ? "⚡ 神モード自動選択: " : "") + "決断「" + d.title + "」→ " + choice.label;
    addNews(s, msg); s.highlights.push(s.year + "年: " + msg);
    if (auto) logAuto(s, d.kind || "決断", d.title, choice.label);
    s.pendingDecision = null;
    s.nextDecisionYear = s.year + ((s.settings&&s.settings.decisionFreq==="often")?3+Math.floor(rnd()*3):(s.settings&&s.settings.decisionFreq==="rare")?10+Math.floor(rnd()*6):6+Math.floor(rnd()*6));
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
    else if (action === "tourism") { c.happy = clamp(c.happy + 4, 0, 100); c.gdp *= 1.02; c.trade = clamp((c.trade || 50) + 4, 0, 130); msg = c.name + "が観光振興に力を入れ、来訪者が増えた"; }
    else if (action === "migration") { c.pop *= 1.015; c.happy = clamp(c.happy + 2, 0, 100); msg = c.name + "の移住・定住促進で人口が増えた"; }
    else if (action === "cooperate") {
      var others2 = s.countries.filter(function (x) { return x.id !== id && c.allies.indexOf(x.id) < 0; });
      var partner = others2[Math.floor(rnd() * others2.length)];
      if (partner) {
        c.allies.push(partner.id);
        if (partner.allies.indexOf(id) < 0) partner.allies.push(id);
        msg = c.name + "と" + partner.name + "が連携協定を結んだ";
      } else msg = c.name + "は既に全地域と連携している";
    }
    else if (action === "ally-jp" && id !== "jp" && !isCountryScope(s)) {
      if (c.allies.indexOf("jp") < 0) c.allies.push("jp");
      var jp = find(s.countries, "jp"); if (jp.allies.indexOf(id) < 0) jp.allies.push(id);
      c.rivals = c.rivals.filter(function (r) { return r !== "jp"; });
      msg = c.name + "と日本が同盟を結んだ";
    } else if (action === "war-jp" && id !== "jp" && !isCountryScope(s)) {
      c.military = clamp(c.military - 8, 0, 130); c.gdp *= 0.94; c.stability = clamp(c.stability - 10, 0, 100);
      var jp2 = find(s.countries, "jp"); jp2.gdp *= 0.96; jp2.happy = clamp(jp2.happy - 6, 0, 100);
      if (c.rivals.indexOf("jp") < 0) c.rivals.push("jp");
      msg = c.name + "と日本の間で武力衝突が発生。世界経済に衝撃";
      var winner = c.military > jp2.military + 12 ? c : jp2.military > c.military + 12 ? jp2 : null;
      if (winner) { var tmsg = transferTerritory(s, winner.id, winner.id === c.id ? "jp" : c.id); if (tmsg) msg += "。" + tmsg; }
    } else if (action === "invade") {
      var rivals = c.rivals.map(function (id) { return find(s.countries, id); }).filter(Boolean)
        .sort(function (a, b) { return a.military - b.military; });
      var target = rivals[0] || s.countries.filter(function (x) { return x.id !== id; })
        .sort(function (a, b) { return a.military - b.military; })[0];
      if (!target) return null;
      if (target.rivals.indexOf(id) < 0) target.rivals.push(id);
      if (c.rivals.indexOf(target.id) < 0) c.rivals.push(target.id);
      var winChance = clamp(0.5 + (c.military - target.military) * 0.012, 0.12, 0.9);
      c.military = clamp(c.military - 6, 0, 130); target.military = clamp(target.military - 8, 0, 130);
      c.gdp *= 0.97; target.gdp *= 0.94;
      c.happy = clamp(c.happy - 5, 0, 100); target.happy = clamp(target.happy - 8, 0, 100);
      target.stability = clamp(target.stability - 10, 0, 100);
      msg = c.name + "が" + target.name + "に侵攻";
      if (rnd() < winChance) {
        var tmsg2 = transferTerritory(s, c.id, target.id);
        msg += "し、勝利した" + (tmsg2 ? "。" + tmsg2 : "");
      } else {
        msg += "したが、撃退された";
        if (rnd() < 0.4) { var tmsg3 = transferTerritory(s, target.id, c.id); if (tmsg3) msg += "。" + tmsg3; }
      }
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

  // ---------- 地方・県/州・市単位（全50か国）と鉄道 ----------
  // scope: "world"=50か国 / 国id（例 "jp","us"）=その国の行政区画（県・州等）単位。
  // 区画データは Natural Earth admin_1（パブリックドメイン）簡略化版を
  // assets/game/admin1/<国id>.js に分け、必要な国だけ遅延読み込みする。
  // 区画の人口・GDPは国全体からの推定配分（日本は都道府県の概算値を使用）。
  var JP_PREFS = [
    [1,"北海道","hokkaido",515,20,"札幌",141.35,43.06],[2,"青森県","tohoku",120,4.5,"青森",140.74,40.82],
    [3,"岩手県","tohoku",118,4.6,"盛岡",141.15,39.70],[4,"宮城県","tohoku",228,10,"仙台",140.87,38.27],
    [5,"秋田県","tohoku",92,3.6,"秋田",140.10,39.72],[6,"山形県","tohoku",103,4.3,"山形",140.36,38.24],
    [7,"福島県","tohoku",178,7.8,"福島",140.47,37.75],[8,"茨城県","kanto",283,14,"水戸",140.45,36.34],
    [9,"栃木県","kanto",189,9.5,"宇都宮",139.88,36.57],[10,"群馬県","kanto",190,8.5,"前橋",139.06,36.39],
    [11,"埼玉県","kanto",734,24,"さいたま",139.65,35.86],[12,"千葉県","kanto",628,22,"千葉",140.12,35.61],
    [13,"東京都","kanto",1420,120,"東京",139.69,35.69],[14,"神奈川県","kanto",924,35,"横浜",139.64,35.45],
    [15,"新潟県","chubu",213,9,"新潟",139.06,37.90],[16,"富山県","chubu",100,4.7,"富山",137.21,36.70],
    [17,"石川県","chubu",111,4.8,"金沢",136.66,36.59],[18,"福井県","chubu",75,3.3,"福井",136.22,36.07],
    [19,"山梨県","chubu",79,3.4,"甲府",138.57,35.66],[20,"長野県","chubu",200,8.8,"長野",138.18,36.65],
    [21,"岐阜県","chubu",194,7.8,"岐阜",136.72,35.39],[22,"静岡県","chubu",355,18,"静岡",138.38,34.98],
    [23,"愛知県","chubu",750,42,"名古屋",136.91,35.18],[24,"三重県","kinki",172,7.5,"津",136.51,34.73],
    [25,"滋賀県","kinki",140,6.5,"大津",135.87,35.00],[26,"京都府","kinki",254,11,"京都",135.77,35.02],
    [27,"大阪府","kinki",878,42,"大阪",135.50,34.69],[28,"兵庫県","kinki",539,22,"神戸",135.20,34.69],
    [29,"奈良県","kinki",130,4.2,"奈良",135.83,34.69],[30,"和歌山県","kinki",90,3.6,"和歌山",135.17,34.23],
    [31,"鳥取県","chugoku",54,1.9,"鳥取",134.24,35.50],[32,"島根県","chugoku",65,2.4,"松江",133.05,35.47],
    [33,"岡山県","chugoku",185,8,"岡山",133.93,34.66],[34,"広島県","chugoku",274,12,"広島",132.46,34.39],
    [35,"山口県","chugoku",130,5.8,"山口",131.47,34.19],[36,"徳島県","shikoku",70,3.2,"徳島",134.55,34.07],
    [37,"香川県","shikoku",93,4.2,"高松",134.04,34.34],[38,"愛媛県","shikoku",129,5.5,"松山",132.77,33.84],
    [39,"高知県","shikoku",67,2.4,"高知",133.55,33.56],[40,"福岡県","kyushu",514,21,"福岡",130.42,33.59],
    [41,"佐賀県","kyushu",80,3.3,"佐賀",130.30,33.25],[42,"長崎県","kyushu",125,4.6,"長崎",129.87,32.75],
    [43,"熊本県","kyushu",171,6.5,"熊本",130.74,32.79],[44,"大分県","kyushu",110,4.6,"大分",131.67,33.24],
    [45,"宮崎県","kyushu",104,3.9,"宮崎",131.42,31.91],[46,"鹿児島県","kyushu",155,5.8,"鹿児島",130.56,31.56],
    [47,"沖縄県","kyushu",147,4.5,"那覇",127.68,26.21]
  ];
  var JP_REGIONS = { hokkaido: "北海道", tohoku: "東北", kanto: "関東", chubu: "中部",
    kinki: "近畿", chugoku: "中国", shikoku: "四国", kyushu: "九州・沖縄" };
  // 県庁所在地以外の主要都市 [名前, 県コード, 人口万人, 経度, 緯度]
  var JP_EXTRA_CITIES = [
    ["旭川",1,32,142.36,43.77],["函館",1,25,140.73,41.77],["郡山",7,32,140.36,37.40],
    ["いわき",7,32,140.89,37.05],["高崎",10,37,139.00,36.32],["川越",11,35,139.49,35.93],
    ["船橋",12,65,139.98,35.69],["八王子",13,58,139.32,35.67],["川崎",14,154,139.70,35.53],
    ["相模原",14,72,139.37,35.57],["横須賀",14,38,139.67,35.28],["松本",20,24,137.97,36.24],
    ["浜松",22,79,137.73,34.71],["豊田",23,42,137.16,35.08],["堺",27,82,135.48,34.57],
    ["姫路",28,53,134.69,34.82],["西宮",28,48,135.34,34.74],["倉敷",33,47,133.77,34.59],
    ["福山",34,46,133.36,34.49],["下関",35,25,130.94,33.96],["北九州",40,94,130.87,33.88],
    ["久留米",40,30,130.51,33.32]
  ];
  var WORLD_REGIONS = [
    ["asia", "アジア", ["jp","cn","in","kr","id","th","vn","ph","my","sg","tw","pk","bd","tr","sa","ae","ir","iq","il"]],
    ["europe", "ヨーロッパ", ["de","gb","fr","ru","it","es","nl","ch","se","no","dk","fi","pl","ua","gr","pt"]],
    ["americas", "アメリカ大陸", ["us","br","ar","cl","pe","co","mx","ca"]],
    ["oceania-africa", "オセアニア・アフリカ", ["au","nz","ng","za","eg","ke","et"]]
  ];
  // 首都の概算座標（鉄道ノード用）[経度, 緯度]
  var CAPITALS = { jp:[139.69,35.69], us:[-77.04,38.90], cn:[116.40,39.90], in:[77.21,28.61],
    de:[13.40,52.52], gb:[-0.13,51.51], fr:[2.35,48.86], ru:[37.62,55.76], br:[-47.93,-15.79],
    kr:[126.98,37.57], au:[149.13,-35.28], ng:[7.49,9.06], it:[12.50,41.90], es:[-3.70,40.42],
    nl:[4.90,52.37], ch:[7.45,46.95], se:[18.07,59.33], no:[10.75,59.91], dk:[12.57,55.68],
    fi:[24.94,60.17], pl:[21.01,52.23], ua:[30.52,50.45], gr:[23.73,37.98], pt:[-9.14,38.72],
    tr:[32.86,39.93], sa:[46.68,24.71], ae:[54.37,24.45], ir:[51.39,35.69], iq:[44.37,33.31],
    il:[35.21,31.77], pk:[73.14,33.73], bd:[90.41,23.81], id:[106.85,-6.21], th:[100.50,13.76],
    vn:[105.85,21.03], ph:[120.98,14.60], my:[101.69,3.14], sg:[103.85,1.29], tw:[121.56,25.03],
    nz:[174.78,-41.29], za:[28.19,-25.75], eg:[31.24,30.06], ke:[36.82,-1.29], et:[38.76,9.02],
    ar:[-58.44,-34.60], cl:[-70.67,-33.45], pe:[-77.04,-12.05], co:[-74.08,4.71],
    mx:[-99.13,19.43], ca:[-75.70,45.42] };
  function isCountryScope(s) { return !!(s && s.scope && s.scope !== "world"); }
  function unitLabel(s) { return !isCountryScope(s) ? "国" : s.scope === "jp" ? "都道府県" : "県・州"; }
  function moneyUnit(s) { return s && s.scope === "jp" ? "兆円" : "兆ドル"; }
  function popText(s, pop) {
    // world: pop=百万人 / 国モード: pop=万人
    if (isCountryScope(s)) return pop >= 10000 ? fmt(pop / 10000, 2) + "億人" : Math.round(pop).toLocaleString() + "万人";
    return fmt(pop / 10, 2) + "億人";
  }
  function japanUnits() {
    return JP_PREFS.map(function (p) {
      var h = hashStr("pref" + p[0]);
      var perCapita = p[4] / p[3]; // 兆円/万人
      return { id: "pref" + p[0], code: p[0], name: p[1], flag: "🗾", region: p[2],
        regionName: JP_REGIONS[p[2]], capitalName: p[5], lon: p[6], lat: p[7],
        pop: p[3], gdp: p[4],
        military: clamp(45 + h % 35, 0, 120), // 日本モードでは防災力として表示
        tech: clamp(58 + perCapita * 420 + (h >> 3) % 12, 30, 120),
        happy: clamp(58 + (h >> 5) % 18, 30, 100),
        stability: clamp(70 + (h >> 7) % 22, 30, 100),
        allies: [], rivals: [] };
    });
  }
  function countryUnits(scope, unitsData) {
    var country = find(baseCountries(), scope);
    if (!country || !unitsData || !unitsData.length) return null;
    if (scope === "jp") {
      var jp = japanUnits();
      // admin1データのid（jp-jp-13等）に合わせてidを付け替える
      var byName = {};
      unitsData.forEach(function (u) { byName[u.name] = u; });
      jp.forEach(function (u) { if (byName[u.name]) u.id = byName[u.name].id; });
      jp.forEach(function (u) {
        u.allies = jp.filter(function (x) { return x.region === u.region && x.id !== u.id; })
          .map(function (x) { return x.id; });
      });
      return jp;
    }
    // 人口・GDPは面積と中心への近さから推定配分（概算）
    var weights = unitsData.map(function (u) {
      var h = hashStr(u.id);
      return Math.sqrt(Math.max(0.01, u.area || 0.1)) * (0.55 + (h % 100) / 90);
    });
    var totalW = weights.reduce(function (a, b) { return a + b; }, 0) || 1;
    return unitsData.map(function (u, i) {
      var share = weights[i] / totalW;
      var h = hashStr(u.id);
      return { id: u.id, name: u.name, flag: country.flag, region: scope,
        regionName: country.name, capitalName: u.name, lon: u.lon, lat: u.lat,
        pop: Math.max(1, country.pop * 100 * share), // 万人
        gdp: Math.max(0.001, country.gdp * share * (0.7 + (h % 60) / 100)),
        military: clamp(country.military - 12 + h % 24, 5, 120),
        tech: clamp(country.tech - 14 + (h >> 3) % 26, 5, 130),
        happy: clamp(country.happy - 10 + (h >> 5) % 20, 5, 100),
        stability: clamp(country.stability - 10 + (h >> 7) % 20, 5, 100),
        allies: [], rivals: [] };
    });
  }
  function baseCities(s) {
    if (!isCountryScope(s)) return [];
    if (s.scope === "jp") {
      var cities = JP_PREFS.map(function (p) {
        var pref = s.countries.filter(function (c) { return c.code === p[0]; })[0];
        var share = p[0] === 13 ? 0.68 : p[0] === 27 ? 0.31 : p[0] === 14 ? 0.41 : 0.34;
        return { id: "city-" + p[5], name: p[5], pref: pref ? pref.id : "pref" + p[0],
          pop: Math.round(p[3] * share), gdp: Math.round(p[4] * share * 1.12 * 100) / 100,
          happy: pref ? pref.happy : 65, tech: pref ? pref.tech : 70,
          lon: p[6], lat: p[7], capital: true };
      });
      JP_EXTRA_CITIES.forEach(function (c) {
        var pref = s.countries.filter(function (x) { return x.code === c[1]; })[0];
        if (!pref) return;
        cities.push({ id: "city-" + c[0], name: c[0], pref: pref.id, pop: c[2],
          gdp: Math.round(pref.gdp * Math.min(0.5, c[2] / pref.pop * 1.1) * 100) / 100,
          happy: pref.happy, tech: pref.tech, lon: c[3], lat: c[4], capital: false });
      });
      return cities;
    }
    // 他の国は区画の中心地を主要都市として扱う（概算）
    return s.countries.map(function (u) {
      return { id: "city-" + u.id, name: u.name, pref: u.id,
        pop: Math.round(u.pop * 0.42), gdp: Math.round(u.gdp * 0.48 * 1000) / 1000,
        happy: u.happy, tech: u.tech, lon: u.lon, lat: u.lat, capital: true };
    });
  }
  function scopeCompanies(s) {
    if (s.scope === "jp") {
      return [
        ["sakura","サクラ重工","製造・ロボット",23,18,82],["hinata","ヒナタ半導体","半導体",13,24,90],
        ["aozora","アオゾラ鉄道","鉄道",13,9,78],["umi","ウミ食品","食品",27,6,64],
        ["kaze","カゼエネルギー","エネルギー",1,7,84],["yama","ヤマ精機","精密機器",20,5,86],
        ["hoshi","ホシ宇宙開発","宇宙",8,8,92],["mori","モリ製薬","医薬品",26,11,88],
        ["kawa","カワ金融","金融",13,14,72],["shima","シマ造船","造船",34,4,76],
        ["sora","ソラ航空","航空",40,6,80],["tsuki","ツキ半導体材料","材料",43,7,89]
      ].map(function (c) {
        var pref = s.countries.filter(function (x) { return x.code === c[3]; })[0];
        return { id: c[0], name: c[1], sector: c[2], country: pref ? pref.id : s.countries[0].id,
          cap: c[4], innovation: c[5], mood: 55 + hashStr(c[0]) % 18 };
      });
    }
    var country = find(baseCountries(), s.scope);
    var top = s.countries.slice().sort(function (a, b) { return b.gdp - a.gdp; });
    var sectors = ["製造","テクノロジー","エネルギー","金融","食品","運輸","医薬品","小売","建設","通信","観光","農業"];
    return sectors.map(function (sector, i) {
      var unit = top[i % top.length];
      return { id: "co-" + s.scope + "-" + i,
        name: (country ? country.name : "") + sector + "公社".replace("公社", i % 3 === 0 ? "グループ" : "社"),
        sector: sector, country: unit.id,
        cap: Math.max(0.005, (country ? country.gdp : 1) * (0.012 + (hashStr(sector + s.scope) % 40) / 1000)),
        innovation: clamp((country ? country.tech : 70) - 12 + hashStr(sector) % 24, 10, 130),
        mood: 52 + hashStr(sector + "m") % 20 };
    });
  }
  function scopePeople(s) {
    var top = s.countries.slice().sort(function (a, b) { return b.pop - a.pop; });
    if (s.scope === "jp") {
      var roles = ["知事","市長","鉄道会社の社長","大学学長","宇宙飛行士","小説家","プロ野球監督","料理人","起業家","神社の宮司"];
      var names = ["高嶺 葵","佐藤 健一","ユキ・タナカ","山田 花","鈴木 一郎","田中 美咲","中村 翔","小林 凛","加藤 大地","渡辺 澪"];
      return names.map(function (name, i) {
        return { id: "p" + (i + 1), name: name, role: (top[i % top.length].name) + "の" + roles[i],
          country: top[i % top.length].id, age: 34 + hashStr(name) % 36,
          influence: 52 + hashStr(name + "i") % 38, wealth: Math.round((hashStr(name + "w") % 400)) / 10 };
      });
    }
    var country = find(baseCountries(), s.scope);
    return basePeople().map(function (p, i) {
      var unit = top[i % top.length];
      return { id: p.id, name: p.name, role: unit.name + "の知事・首長級",
        country: unit.id, age: p.age, influence: p.influence, wealth: p.wealth };
    });
  }
  function regionAggregates(s) {
    var groups = {};
    if (!isCountryScope(s)) {
      WORLD_REGIONS.forEach(function (r) {
        var units = s.countries.filter(function (c) { return r[2].indexOf(c.id) >= 0; });
        groups[r[0]] = { id: r[0], name: r[1], units: units };
      });
    } else if (s.scope === "jp") {
      Object.keys(JP_REGIONS).forEach(function (key) {
        groups[key] = { id: key, name: JP_REGIONS[key] + "地方",
          units: s.countries.filter(function (c) { return c.region === key; }) };
      });
    } else {
      // 他の国は区画を緯度・経度でざっくり地方分けする
      var lons = s.countries.map(function (c) { return c.lon; });
      var lats = s.countries.map(function (c) { return c.lat; });
      var midLon = (Math.min.apply(null, lons) + Math.max.apply(null, lons)) / 2;
      var midLat = (Math.min.apply(null, lats) + Math.max.apply(null, lats)) / 2;
      [["north","北部",function(c){return c.lat>=midLat;}],["south","南部",function(c){return c.lat<midLat;}],
       ["east","東部",function(c){return c.lon>=midLon;}],["west","西部",function(c){return c.lon<midLon;}]
      ].forEach(function (r) {
        groups[r[0]] = { id: r[0], name: r[1], units: s.countries.filter(r[2]) };
      });
    }
    return Object.keys(groups).map(function (key) {
      var g = groups[key];
      var pop = g.units.reduce(function (a, c) { return a + c.pop; }, 0);
      var gdp = g.units.reduce(function (a, c) { return a + c.gdp; }, 0);
      function wavg(field) {
        return pop > 0 ? g.units.reduce(function (a, c) { return a + c[field] * c.pop; }, 0) / pop : 0;
      }
      return { id: g.id, name: g.name, units: g.units, count: g.units.length,
        pop: pop, gdp: gdp, happy: wavg("happy"), tech: wavg("tech"), stability: wavg("stability") };
    }).filter(function (g) { return g.count > 0; });
  }
  function regionAction(s, regionId, action) {
    var region = regionAggregates(s).filter(function (r) { return r.id === regionId; })[0];
    if (!region) return null;
    var msg = "";
    region.units.forEach(function (c) {
      if (action === "invest") { c.tech = clamp(c.tech + 2.5, 0, 130); c.gdp *= 1.012; }
      else if (action === "welfare") { c.happy = clamp(c.happy + 3.5, 0, 100); c.gdp *= 0.997; }
      else if (action === "tourism") { c.happy = clamp(c.happy + 2, 0, 100); c.gdp *= 1.015; c.trade = clamp((c.trade || 50) + 3, 0, 130); }
      else if (action === "disaster-prep") { c.military = clamp(c.military + 4, 0, 130); c.stability = clamp(c.stability + 2, 0, 100); }
    });
    msg = region.name + "に" + ({ invest: "産業投資", welfare: "福祉拡充", tourism: "観光振興", "disaster-prep": "防災強化" })[action] + "を実施";
    addNews(s, msg); s.highlights.push(s.year + "年: " + msg);
    return msg;
  }
  function cityAction(s, id, action) {
    var city = find(s.cities || [], id); if (!city) return null;
    var pref = find(s.countries, city.pref);
    var msg = "";
    if (action === "invest") { city.tech = clamp(city.tech + 5, 0, 130); city.gdp *= 1.04; msg = city.name + "が産業・研究投資を拡大"; }
    else if (action === "welfare") { city.happy = clamp(city.happy + 6, 0, 100); city.gdp *= 0.99; msg = city.name + "が子育て・福祉を拡充"; }
    else if (action === "festival") { city.happy = clamp(city.happy + 5, 0, 100); city.gdp *= 1.02; msg = city.name + "で大規模な祭りが開かれ、観光客が押し寄せた"; }
    else if (action === "migration") { city.pop *= 1.03; city.happy = clamp(city.happy + 2, 0, 100); msg = city.name + "の移住促進策で人口が増えた"; }
    else return null;
    if (pref) { // 県・州指標と連動
      pref.happy = clamp(pref.happy + (city.happy - pref.happy) * 0.06, 0, 100);
      pref.tech = clamp(pref.tech + (city.tech - pref.tech) * 0.05, 0, 130);
      pref.gdp *= 1.0015;
    }
    addNews(s, msg); s.highlights.push(s.year + "年: " + msg);
    return msg;
  }

  // ---------- 鉄道建設 ----------
  // 参考体験: 実地図の上で実在の場所同士を線路で結び、駅を置き、路線に列車を走らせ、
  // 需要（通勤・観光等）で利用者が決まる形を、このゲームの規模に合わせて取り入れた。
  var RAIL_TYPES = {
    normal: { label: "在来線", costMul: 1, speed: 1, demandMul: 1 },
    highspeed: { label: "高速鉄道", costMul: 2.4, speed: 2.6, demandMul: 1.7 },
    maglev: { label: "リニア", costMul: 4.2, speed: 4.2, demandMul: 2.3 }
  };
  function haversineKm(a, b) {
    var R = 6371, dLat = (b[1] - a[1]) * Math.PI / 180, dLon = (b[0] - a[0]) * Math.PI / 180;
    var la1 = a[1] * Math.PI / 180, la2 = b[1] * Math.PI / 180;
    var h = Math.sin(dLat / 2) * Math.sin(dLat / 2) +
      Math.cos(la1) * Math.cos(la2) * Math.sin(dLon / 2) * Math.sin(dLon / 2);
    return Math.round(2 * R * Math.asin(Math.min(1, Math.sqrt(h))));
  }
  function railNodes(s) {
    if (!isCountryScope(s)) {
      return s.countries.map(function (c) {
        var xy = CAPITALS[c.id] || [0, 0];
        return { id: c.id, name: c.name + "（首都）", short: c.name, lon: xy[0], lat: xy[1],
          unitId: c.id, pop: c.pop * 100 };
      });
    }
    return (s.cities || []).map(function (city) {
      return { id: city.id, name: city.name, short: city.name, lon: city.lon, lat: city.lat,
        unitId: city.pref, pop: city.pop };
    });
  }
  function railNode(s, id) {
    var nodes = railNodes(s);
    return find(nodes, id) || nodes.filter(function (n) {
      return n.name === id || n.short === id || n.name.indexOf(id) === 0;
    })[0] || null;
  }
  function railCost(s, distKm, type) {
    var base = s.scope === "jp" ? 0.02 : isCountryScope(s) ? 0.00016 : 0.00007;
    return Math.round(distKm * base * (RAIL_TYPES[type] || RAIL_TYPES.normal).costMul * 1000) / 1000;
  }
  function railDemand(s, rail) {
    var a = railNode(s, rail.a), b = railNode(s, rail.b);
    if (!a || !b) return { users: 0, revenue: 0, maintenance: 0, net: 0 };
    var type = RAIL_TYPES[rail.type] || RAIL_TYPES.normal;
    var stopsBonus = 1 + Math.max(0, (rail.stops || []).length - 2) * 0.18;
    var headwayFactor = clamp(18 / Math.max(3, rail.headway || 15), 0.45, 2.2);
    var fareFactor = clamp(1.25 - ((rail.fare || 100) - 100) / 220, 0.35, 1.45);
    var users = Math.sqrt(Math.max(1, a.pop) * Math.max(1, b.pop)) *
      type.demandMul * stopsBonus * headwayFactor * fareFactor *
      Math.exp(-rail.dist / (s.scope === "jp" ? 900 : 2600)) * 1.4; // 万人/年
    var fareMoney = s.scope === "jp" ? (rail.fare || 100) * 42 : (rail.fare || 100) * 0.55;
    var revenue = users * fareMoney / 100000000;
    var maintenance = rail.cost * 0.016 + (rail.trains || 4) * rail.dist * (s.scope === "jp" ? 0.000004 : 0.00000003);
    return { users: Math.round(users), revenue: revenue, maintenance: maintenance,
      net: revenue - maintenance };
  }
  function buildRailway(s, aId, bId, opts) {
    opts = opts || {};
    normalizeState(s);
    var a = railNode(s, aId), b = railNode(s, bId);
    if (!a || !b || a.id === b.id) return null;
    var dup = (s.railways || []).some(function (r) {
      return (r.a === a.id && r.b === b.id) || (r.a === b.id && r.b === a.id);
    });
    if (dup && !opts.allowDuplicate) return null;
    var type = RAIL_TYPES[opts.type] ? opts.type : "normal";
    var dist = Math.max(8, haversineKm([a.lon, a.lat], [b.lon, b.lat]));
    var cost = railCost(s, dist, type);
    var godFree = !!(opts.god && isGodMode(s));
    if (!godFree && !opts.ai && s.budget < cost) return null;
    if (!godFree) s.budget = Math.round((s.budget - cost) * 1000) / 1000;
    var years = godFree || opts.instant ? 0 :
      Math.max(1, Math.ceil(dist / (s.scope === "jp" ? 260 : 750)));
    var rail = { id: "rail-" + Date.now().toString(36) + Math.floor(rnd() * 9999),
      name: String(opts.name || (a.short + "〜" + b.short + (type === "highspeed" ? "高速鉄道" : type === "maglev" ? "リニア" : "線"))).slice(0, 40),
      a: a.id, b: b.id, aName: a.short, bName: b.short,
      stops: [a.id, b.id], type: type, dist: dist, cost: cost,
      trains: clamp(Math.round(opts.trains) || 6, 1, 60),
      headway: clamp(Math.round(opts.headway) || 15, 3, 120),
      fare: clamp(Math.round(opts.fare) || 100, 30, 300),
      status: years === 0 ? "open" : "building", yearsLeft: years,
      openedYear: years === 0 ? s.year : null, users: 0, revenue: 0, net: 0 };
    s.railways.push(rail);
    var msg = years === 0
      ? "🚆 鉄道「" + rail.name + "」が開通（" + a.short + "〜" + b.short + "、" + dist + "km）"
      : "🚧 鉄道「" + rail.name + "」の建設が始まった（" + a.short + "〜" + b.short + "、" + dist + "km、工期" + years + "年、建設費" + cost + moneyUnit(s) + "）";
    addNews(s, msg); s.highlights.push(s.year + "年: " + msg);
    if (years === 0) applyRailOpening(s, rail);
    return rail;
  }
  function applyRailOpening(s, rail) {
    [rail.a, rail.b].forEach(function (nodeId) {
      var node = railNode(s, nodeId); if (!node) return;
      var unit = find(s.countries, node.unitId);
      if (unit) {
        unit.happy = clamp(unit.happy + 2, 0, 100);
        unit.gdp *= 1.012;
        unit.trade = clamp((unit.trade || 50) + 4, 0, 130);
      }
      var city = find(s.cities || [], nodeId);
      if (city) { city.happy = clamp(city.happy + 3, 0, 100); city.gdp *= 1.03; city.pop *= 1.01; }
    });
  }
  function abolishRailway(s, id) {
    var rail = find(s.railways || [], id); if (!rail) return null;
    s.railways = s.railways.filter(function (r) { return r.id !== id; });
    var msg = "🚆 鉄道「" + rail.name + "」が廃止された";
    addNews(s, msg); s.highlights.push(s.year + "年: " + msg);
    return msg;
  }
  function addRailStop(s, railId, nodeId) {
    var rail = find(s.railways || [], railId);
    var node = railNode(s, nodeId);
    if (!rail || !node || rail.stops.indexOf(node.id) >= 0) return null;
    rail.stops.splice(rail.stops.length - 1, 0, node.id);
    var msg = "🚉 「" + rail.name + "」に" + node.short + "駅が開業した";
    addNews(s, msg);
    return msg;
  }
  function initialRailways(s) {
    var pairs = [];
    if (s.scope === "jp") {
      pairs = [
        ["city-東京","city-名古屋","東海道新幹線","highspeed"],["city-大阪","city-福岡","山陽新幹線","highspeed"],
        ["city-東京","city-仙台","東北新幹線","highspeed"],["city-仙台","city-札幌","北海道新幹線","highspeed"],
        ["city-東京","city-金沢","北陸新幹線","highspeed"],["city-福岡","city-鹿児島","九州新幹線","highspeed"],
        ["city-東京","city-松本","中央本線","normal"],["city-京都","city-松江","山陰本線","normal"],
        ["city-名古屋","city-大阪","近鉄特急線","normal"],["city-東京","city-新潟","上越新幹線","highspeed"]
      ];
    } else if (!isCountryScope(s)) {
      pairs = [
        ["jp","kr","日韓海底トンネル鉄道","highspeed"],["de","fr","欧州国際高速鉄道","highspeed"],
        ["fr","gb","英仏海峡鉄道","highspeed"],["cn","ru","シベリア横断鉄道","normal"],
        ["us","ca","北米国際鉄道","normal"],["us","mx","米墨鉄道","normal"],
        ["in","bd","印バングラ鉄道","normal"],["th","my","マレー半島鉄道","normal"],
        ["br","ar","南米国際鉄道","normal"],["de","pl","独波鉄道","normal"]
      ];
    } else {
      var top = (s.cities || []).slice().sort(function (a, b) { return b.pop - a.pop; }).slice(0, 6);
      for (var i = 0; i + 1 < top.length; i++)
        pairs.push([top[i].id, top[i + 1].id, top[i].name + "〜" + top[i + 1].name + "幹線", "normal"]);
    }
    var savedBudget = s.budget;
    s.budget = 1e9;
    pairs.forEach(function (p) {
      buildRailway(s, p[0], p[1], { name: p[2], type: p[3], instant: true });
    });
    s.budget = savedBudget;
    // 初期路線のニュースで埋めない
    s.news = s.news.filter(function (n) { return n.text.indexOf("鉄道「") < 0; });
    s.highlights = s.highlights.filter(function (h) { return h.indexOf("鉄道「") < 0; });
  }
  function tickRailways(s) {
    if (!s.railways) s.railways = [];
    // 予算収入（税収）
    var income = isCountryScope(s)
      ? s.countries.reduce(function (a, c) { return a + c.gdp; }, 0) * 0.004
      : (find(s.countries, s.playerCountry) || { gdp: 0 }).gdp * 0.02;
    s.budget = Math.round(((s.budget || 0) + income) * 1000) / 1000;
    s.railways.forEach(function (rail) {
      if (rail.status === "building") {
        rail.yearsLeft -= 1;
        if (rail.yearsLeft <= 0) {
          rail.status = "open"; rail.openedYear = s.year;
          var msg = "🎉 鉄道「" + rail.name + "」が開通（" + rail.aName + "〜" + rail.bName + "、" + rail.dist + "km）";
          addNews(s, msg); s.highlights.push(s.year + "年: " + msg);
          applyRailOpening(s, rail);
        }
        return;
      }
      var d = railDemand(s, rail);
      rail.users = d.users; rail.revenue = Math.round(d.revenue * 1000) / 1000;
      rail.net = Math.round(d.net * 1000) / 1000;
      s.budget = Math.round((s.budget + d.net) * 1000) / 1000;
      [rail.a, rail.b].forEach(function (nodeId) {
        var node = railNode(s, nodeId); if (!node) return;
        var unit = find(s.countries, node.unitId);
        if (unit) {
          unit.gdp *= 1 + Math.min(0.0025, d.users / 400000);
          unit.happy = clamp(unit.happy + 0.06, 0, 100);
        }
        var city = find(s.cities || [], nodeId);
        if (city) { city.pop *= 1.0015; city.gdp *= 1.002; }
      });
    });
    // 市の人口・経済が県・州へゆるく連動
    (s.cities || []).forEach(function (city) {
      var pref = find(s.countries, city.pref); if (!pref) return;
      city.pop *= 1 + (pref.pop > 0 ? 0 : 0) + (s.scope === "jp" && city.pop < 60 ? -0.002 : 0.0015);
      city.gdp *= 1.008;
      city.happy = clamp(city.happy + (pref.happy - city.happy) * 0.04 + (rnd() - 0.5), 0, 100);
    });
  }

  // ---------- AI指示の適用 ----------
  var NUM_FIELDS = {
    country: ["pop", "gdp", "military", "tech", "happy", "stability"],
    company: ["cap", "innovation", "mood"],
    person: ["age", "influence", "wealth"],
    city: ["pop", "gdp", "happy", "tech"]
  };
  function applyEffects(s, result) {
    var applied = [];
    (result.effects || []).slice(0, 12).forEach(function (e) {
      var list = e.targetType === "country" ? s.countries
        : e.targetType === "company" ? s.companies
        : e.targetType === "person" ? s.people
        : e.targetType === "city" ? (s.cities || []) : null;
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
        if (r.type === "war") { a.gdp *= 0.95; b.gdp *= 0.95; a.stability = clamp(a.stability - 8, 0, 100); b.stability = clamp(b.stability - 8, 0, 100);
          if (Math.abs(a.military - b.military) > 12) {
            var w = a.military > b.military ? a : b, l = w === a ? b : a;
            var tm = transferTerritory(s, w.id, l.id); if (tm) applied.push(tm);
          } }
        applied.push(a.name + "と" + b.name + (r.type === "war" ? "が開戦" : "が対立"));
      }
    });
    if (result.addCompany && result.addCompany.name && s.companies.length < 40) {
      var ac = result.addCompany;
      s.companies.push({ id: "co-" + Date.now().toString(36) + Math.floor(rnd() * 999),
        name: String(ac.name).slice(0, 30), sector: String(ac.sector || "新興").slice(0, 20),
        country: find(s.countries, ac.country) ? ac.country : s.playerCountry,
        cap: clamp(Number(ac.cap) || 0.1, 0.01, 5), innovation: clamp(Number(ac.innovation) || 80, 0, 130), mood: 65 });
      applied.push("新会社「" + ac.name + "」が誕生");
    }
    if (result.addPerson && result.addPerson.name && s.people.length < 40) {
      var ap = result.addPerson;
      s.people.push({ id: "p-" + Date.now().toString(36) + Math.floor(rnd() * 999),
        name: String(ap.name).slice(0, 30), role: String(ap.role || "謎の人物").slice(0, 30),
        country: find(s.countries, ap.country) ? ap.country : s.playerCountry,
        age: clamp(Number(ap.age) || 40, 0, 120), influence: clamp(Number(ap.influence) || 60, 0, 130), wealth: clamp(Number(ap.wealth) || 0.1, 0, 100) });
      applied.push("新人物「" + ap.name + "」が登場");
    }
    (result.railways || []).slice(0, 3).forEach(function (rw) {
      if (!rw || !rw.a || !rw.b) return;
      var rail = buildRailway(s, rw.a, rw.b, { name: rw.name, type: rw.type, ai: true });
      if (rail) applied.push("鉄道「" + rail.name + "」建設" + (rail.status === "open" ? "・開通" : "開始"));
    });
    (result.events || []).slice(0, 5).forEach(function (ev) {
      if (typeof ev === "string" && ev) { addNews(s, ev.slice(0, 140)); s.highlights.push(s.year + "年: " + ev.slice(0, 80)); }
    });
    return applied;
  }

  // AI応答の表示用サニタイズ: 生JSONやコードフェンスを絶対に画面に出さない
  function sanitizeReply(value) {
    var text = String(value || "").replace(/```(?:json)?/gi, "").trim();
    if (!text) return "世界が変わった。";
    if (text.charAt(0) === "{" || text.indexOf('"reply"') >= 0 || text.indexOf('"effects"') >= 0) {
      var m = text.match(/"reply"\s*:\s*"((?:\\.|[^"\\])*)"/);
      if (m) {
        try { text = JSON.parse('"' + m[1] + '"').trim(); }
        catch (e) { text = m[1].replace(/\\n/g, "\n").replace(/\\"/g, '"').trim(); }
      } else text = "";
      if (!text || text.charAt(0) === "{") return "世界が変わった。";
    }
    return text.slice(0, 500);
  }

  // AIが使えないときの簡易パーサー
  function localParse(s, text) {
    var effects = [], events = [], relations = [], railways = [];
    // 「○○と△△を鉄道で結んで」形式
    if (/鉄道|新幹線|リニア|路線/.test(text)) {
      var nodes = railNodes(s).filter(function (n) {
        return text.indexOf(n.short) >= 0 || text.indexOf(n.name) >= 0;
      });
      // 長い名前を優先し、重複を除く
      nodes.sort(function (a, b) { return b.short.length - a.short.length; });
      var uniq = [];
      nodes.forEach(function (n) { if (!uniq.some(function (x) { return x.id === n.id; })) uniq.push(n); });
      if (uniq.length >= 2) {
        railways.push({ a: uniq[0].id, b: uniq[1].id,
          type: /リニア/.test(text) ? "maglev" : /新幹線|高速/.test(text) ? "highspeed" : "normal" });
      }
    }
    // 国名が2つ出て同盟/開戦/対立があれば関係変化として反映する
    var named = s.countries.filter(function (c) { return text.indexOf(c.name) >= 0; });
    if (named.length >= 2) {
      if (/同盟|友好|和平|和解/.test(text)) relations.push({ a: named[0].id, b: named[1].id, type: "ally" });
      else if (/戦争|開戦|侵攻|宣戦/.test(text)) relations.push({ a: named[0].id, b: named[1].id, type: "war" });
      else if (/対立|断交|制裁/.test(text)) relations.push({ a: named[0].id, b: named[1].id, type: "rival" });
    }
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
    return { reply: "（AI枠が使えないため簡易モードで適用しました）", effects: effects, relations: relations, events: events, railways: railways };
  }

  function stateSummary(s) {
    // 50か国でもAI入力に収まるよう配列形式で圧縮する
    return {
      year: s.year, title: s.title, playerCountry: s.playerCountry,
      scope: s.scope || "world",
      scopeNote: isCountryScope(s)
        ? (find(baseCountries(), s.scope) || {}).name + "の" + unitLabel(s) + "単位モード。countriesは区画、gdp単位は" + moneyUnit(s) + "、popは万人"
        : "世界50か国モード。gdp単位は兆ドル",
      budget: s.budget, budgetUnit: moneyUnit(s),
      cities: (s.cities || []).slice().sort(function (a, b) { return b.pop - a.pop; }).slice(0, 20)
        .map(function (c) { return { id: c.id, name: c.name, pop: Math.round(c.pop) }; }),
      railways: (s.railways || []).map(function (r) {
        return { name: r.name, a: r.a, b: r.b, type: r.type, status: r.status, users: r.users };
      }),
      countryFields: "id,name,gdp,military,tech,happy,stability",
      countries: s.countries.map(function (c) { return [c.id, c.name, r2(c.gdp), Math.round(c.military), Math.round(c.tech), Math.round(c.happy), Math.round(c.stability)]; }),
      companies: s.companies.slice(0, 12).map(function (c) { return { id: c.id, name: c.name, cap: r2(c.cap) }; }),
      people: s.people.slice(0, 12).map(function (p) { return { id: p.id, name: p.name, influence: Math.round(p.influence) }; }),
      recentNews: s.news.slice(0, 5).map(function (n) { return n.year + "年 " + n.text; }),
      highlights: s.highlights.slice(-8)
    };
  }
  function r2(v) { return Math.round(v * 100) / 100; }

  // Node テスト用エクスポート
  if (typeof module !== "undefined" && module.exports) {
    module.exports = { newWorld: newWorld, tickYear: tickYear, countryAction: countryAction,
      companyAction: companyAction, personAction: personAction, applyEffects: applyEffects,
      localParse: localParse, sanitizeReply: sanitizeReply, stateSummary: stateSummary, PRESETS: PRESETS,
      dailyIf: dailyIf, DAILY_IFS: DAILY_IFS, divergence: divergence, worldScore: worldScore,
      makeDecision: makeDecision, applyDecision: applyDecision, normalizeState: normalizeState,
      MAP_POS: MAP_POS, ERAS: ERAS, HIST_EVENTS: HIST_EVENTS, DISASTER_TYPES: DISASTER_TYPES,
      triggerDisaster: triggerDisaster, makeAvatar: makeAvatar, avatarChoice: avatarChoice,
      applyAvatarChoice: applyAvatarChoice, compareStates: compareStates,
      territoryOf: territoryOf, transferTerritory: transferTerritory, baseCountries: baseCountries, TECH_TREE: TECH_TREE, defaultSettings: defaultSettings,
      defaultGod: defaultGod, godSettings: godSettings, isGodMode: isGodMode, setGodMode: setGodMode,
      autoDecisionOn: autoDecisionOn, autoAvatarOn: autoAvatarOn, decisionWeights: decisionWeights,
      avatarWeights: avatarWeights, autoApplyDecision: autoApplyDecision, autoApplyAvatarChoice: autoApplyAvatarChoice,
      resolvePendingAuto: resolvePendingAuto, godEditStat: godEditStat,
      godEdit: godEdit, godAddCompany: godAddCompany, godRemoveCompany: godRemoveCompany,
      godAddPerson: godAddPerson, godRemovePerson: godRemovePerson, godRelation: godRelation,
      godTerritory: godTerritory, godDisaster: godDisaster, godStopDisasters: godStopDisasters,
      godWorld: godWorld, godVoice: godVoice, GOD_FIELDS: GOD_FIELDS,
      buildRailway: buildRailway, abolishRailway: abolishRailway, addRailStop: addRailStop,
      railNodes: railNodes, railDemand: railDemand, regionAggregates: regionAggregates,
      regionAction: regionAction, cityAction: cityAction, countryUnits: countryUnits,
      japanUnits: japanUnits, isCountryScope: isCountryScope, JP_PREFS: JP_PREFS };
    return;
  }

  // ---------- UI ----------
  var root = document.getElementById("ifw-root");
  if (!root) return;
  var state = null, timer = null, speed = 1, lastSpeed = 1, tab = "country", selected = null;
  var mapMetric = "gdp", mapView = "world", listQuery = "", listSort = "gdp";
  var mapCam = null; // 地図カメラ {cx, cy, w}（地図座標系の中心と表示幅）
  var mapDragged = false;
  var BRANCH_KEY = "blayce.ifWorld.branches.v1";
  function loadBranches() { try { return JSON.parse(localStorage.getItem(BRANCH_KEY) || "[]"); } catch (e) { return []; } }
  function saveBranches(b) { try { localStorage.setItem(BRANCH_KEY, JSON.stringify(b.slice(0, 12))); } catch (e) {} }
  var chatLog = []; var sheet = null; var chatUnread = 0;
  var undoStack = [], compareId = null, chatHistory = [], aiBusy = false;
  var EXAMPLE_POOL = ["日本で石油が発見された","アメリカと中国が同盟した","サクラ重工が宇宙事業に参入","魔法学校が日本にできた","インドが月面基地を建設した","全ての国が同じ言語を話し始めた","海底都市が次々に建った","猫が人間の言葉を話せるようになった","人類の平均寿命が150歳になった","ヨーロッパが一つの国になった","恐竜がペットとして普及した","お金が存在しない世界になった","東京と大阪をリニアで結んで","札幌と福岡を新幹線で結んで"];

  function esc(t) { return String(t).replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; }); }
  function fmt(v, d) { return Number(v).toFixed(d == null ? 1 : d); }
  function save() { try { localStorage.setItem(SAVE_KEY, JSON.stringify(state)); } catch (e) {} }
  function load() { try { var raw = localStorage.getItem(SAVE_KEY); return raw ? JSON.parse(raw) : null; } catch (e) { return null; } }

  var startOpts = { mode: "alternative", scope: "world", playerCountry: "jp", startYear: 2026, avatar: false, aiChronicle: false, godMode: false };
  var realMap = false; // 実地図（OpenStreetMapタイル）表示
  function loadAdmin1(scope, cb) {
    if (!scope || scope === "world") { cb(true); return; }
    if (window.IFW_ADMIN1 && window.IFW_ADMIN1[scope]) { cb(true); return; }
    var script = document.createElement("script");
    script.src = "/assets/game/admin1/" + scope + ".js";
    script.onload = function () { cb(!!(window.IFW_ADMIN1 && window.IFW_ADMIN1[scope])); };
    script.onerror = function () { cb(false); };
    document.head.appendChild(script);
  }
  function startWithScope(presetId, title, opts, after) {
    loadAdmin1(opts.scope, function (ok) {
      if (!ok && opts.scope !== "world" && opts.scope !== "jp") {
        alert("行政区画データの読み込みに失敗しました。世界モードで開始します。");
        opts = Object.assign({}, opts, { scope: "world", playerCountry: "jp" });
      }
      startWorld(newWorld(presetId, title, opts));
      if (after) after();
    });
  }

  // ---------- シート/広告の配置（ページスクロールなしレイアウト） ----------
  function stashAd() {
    var ad = document.querySelector(".admax-slot--game");
    var main = document.querySelector("main");
    if (ad && main && root.contains(ad)) main.appendChild(ad);
  }
  function placeAd() {
    var ad = document.querySelector(".admax-slot--game");
    var slot = document.getElementById("ifw-ad-slot");
    if (ad && slot && !slot.contains(ad)) slot.appendChild(ad);
  }
  function openSheet(name) {
    sheet = name;
    var menu = document.getElementById("ifw-sheet-menu");
    var chat = document.getElementById("ifw-sheet-chat");
    if (menu) menu.hidden = name !== "menu";
    if (chat) chat.hidden = name !== "chat";
    root.querySelectorAll("[data-sheet]").forEach(function (b) {
      b.classList.toggle("on", b.dataset.sheet === name);
      b.setAttribute("aria-expanded", b.dataset.sheet === name ? "true" : "false");
    });
    if (name === "chat") { chatUnread = 0; markChatBadge(); renderChat(); }
  }
  function markChatBadge() {
    var badge = document.getElementById("ifw-chat-badge");
    if (!badge) return;
    badge.hidden = !chatUnread;
    badge.textContent = chatUnread > 9 ? "9+" : String(chatUnread);
  }
  function markMenuBadge() {
    var badge = document.getElementById("ifw-menu-badge");
    if (!badge || !state) return;
    var pending = !!(state.pendingDecision || (state.avatar && state.avatar.alive && state.avatar.pendingChoice));
    badge.hidden = !pending;
  }
  // 神モードのボタン表示を全箇所でそろえる
  function markGodButtons() {
    if (!state) return;
    var on = isGodMode(state);
    var menuBtn = document.getElementById("ifw-auto");
    if (menuBtn) {
      menuBtn.classList.toggle("on", on);
      menuBtn.setAttribute("aria-pressed", on ? "true" : "false");
      menuBtn.textContent = on ? "⚡ 神モード中" : "⚡ 神モード";
    }
    root.classList.toggle("ifw-god-on", on);
    var badge = document.getElementById("ifw-god-badge");
    if (badge) badge.hidden = !on;
    var barBtn = document.getElementById("ifw-bar-god");
    if (barBtn) {
      barBtn.classList.toggle("on", on);
      barBtn.setAttribute("aria-pressed", on ? "true" : "false");
      barBtn.innerHTML = "⚡<small>" + (on ? "神モード中" : "神モード") + "</small>";
    }
  }
  function toggleGodMode() {
    if (!state) return;
    pushUndo("神モード切替前");
    var msgs = setGodMode(state, !isGodMode(state));
    if (isGodMode(state)) {
      pushChat("system", "⚡ 神モードON。決断と人生の岐路は自動で選ばれ、時間は止まらず流れます。☰メニューの神パネルと設定でカスタムできます");
      msgs.forEach(function (m) { pushChat("system", m); });
      if (speed === 0) { speed = 1; startTimer(); markSpeed(); }
    } else pushChat("system", "神モードOFF。決断では時間が止まる通常モードに戻りました");
    markGodButtons(); save(); renderDynamic(); renderGodPanel();
  }


  // ---------- 設定・音・取り消し・共有 ----------
  function applySettings() {
    if (!state) return;
    normalizeState(state);
    var st = state.settings;
    root.classList.toggle("ifw-theme-dark", st.theme === "dark");
    root.classList.toggle("ifw-theme-light", st.theme === "light");
    root.style.fontSize = Math.round(16 * (st.fontScale || 1)) + "px";
  }
  var audioCtx = null, musicTimer = null;
  function beep(freq, dur) {
    if (!state || !state.settings.sound) return;
    try {
      audioCtx = audioCtx || new (window.AudioContext || window.webkitAudioContext)();
      var o = audioCtx.createOscillator(), g = audioCtx.createGain();
      o.frequency.value = freq || 660; o.type = "sine";
      g.gain.setValueAtTime(0.06, audioCtx.currentTime);
      g.gain.exponentialRampToValueAtTime(0.001, audioCtx.currentTime + (dur || 0.15));
      o.connect(g); g.connect(audioCtx.destination); o.start(); o.stop(audioCtx.currentTime + (dur || 0.15));
    } catch (e) {}
  }
  function toggleMusic() {
    if (musicTimer) { clearInterval(musicTimer); musicTimer = null; return; }
    if (!state.settings.music) return;
    var notes = [523, 587, 659, 784, 659, 587], i = 0;
    var wasSound = state.settings.sound; state.settings.sound = true;
    musicTimer = setInterval(function () { beep(notes[i++ % notes.length], 0.5); if (!state.settings.music) toggleMusic(); }, 900);
    if (!wasSound) setTimeout(function(){ /* 音楽中だけ鳴らす */ }, 0);
  }
  function pushUndo(label) {
    if (!state) return;
    undoStack.push({ label: label || "操作", state: JSON.stringify(state) });
    if (undoStack.length > 20) undoStack.shift();
    markUndo();
  }
  function markUndo() {
    var b = document.getElementById("ifw-undo");
    if (b) { b.disabled = !undoStack.length; b.textContent = undoStack.length ? "↩️ 取り消し（" + undoStack[undoStack.length-1].label + "）" : "↩️ 取り消し"; }
  }
  function doUndo() {
    var item = undoStack.pop(); if (!item) return;
    state = normalizeState(JSON.parse(item.state));
    save(); applySettings(); renderDynamic(); markUndo();
    pushChat("system", "「" + item.label + "」を取り消しました");
  }
  function encodeStateUrl() {
    var copy = JSON.parse(JSON.stringify(state));
    copy.news = copy.news.slice(0, 20); copy.history = copy.history.slice(-60);
    var json = JSON.stringify(copy);
    var b64 = btoa(unescape(encodeURIComponent(json))).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
    return location.origin + location.pathname + "?world=" + b64;
  }
  function decodeStateUrl(param) {
    var b64 = param.replace(/-/g, "+").replace(/_/g, "/");
    while (b64.length % 4) b64 += "=";
    return normalizeState(JSON.parse(decodeURIComponent(escape(atob(b64)))));
  }
  function download(name, blob) {
    var a = document.createElement("a"); a.href = URL.createObjectURL(blob); a.download = name;
    document.body.appendChild(a); a.click(); setTimeout(function(){ URL.revokeObjectURL(a.href); a.remove(); }, 500);
  }
  function exportSave() {
    download("if-world-" + state.year + ".json", new Blob([JSON.stringify(state, null, 2)], { type: "application/json" }));
    pushChat("system", "セーブデータを書き出しました");
  }
  function importSave(file) {
    if (!file) return;
    file.text().then(function (text) {
      var data = JSON.parse(text);
      if (!data || !data.countries || !data.year) throw new Error("bad");
      pushUndo("インポート前");
      loadAdmin1(data && data.scope, function () { startWorld(normalizeState(data)); });
      pushChat("system", "セーブデータを読み込みました");
    }).catch(function () { alert("読み込めないファイルでした。IF世界のセーブJSONを選んでください。"); });
  }
  function saveTimelineImage() {
    var cv = document.createElement("canvas"); cv.width = 1200; cv.height = 630;
    var ctx = cv.getContext("2d");
    ctx.fillStyle = "#0f2a52"; ctx.fillRect(0, 0, 1200, 630);
    ctx.fillStyle = "#fff"; ctx.font = "bold 52px sans-serif";
    ctx.fillText("🌐 IF世界「" + state.title.slice(0, 24) + "」", 60, 100);
    ctx.font = "34px sans-serif";
    var snap = snapshot(state), ws = worldScore(state);
    ctx.fillText(state.startYear + "年〜" + state.year + "年 / 世界GDP " + fmt(snap.worldGdp) + "兆ドル", 60, 170);
    ctx.fillText("経済1位 " + snap.topCountry + " / 最大企業 " + snap.topCompany, 60, 225);
    ctx.fillText("世界スコア " + ws.score + "（" + ws.rank + "）/ 乖離 " + ws.divergence, 60, 280);
    ctx.font = "28px sans-serif";
    state.highlights.slice(-6).forEach(function (h, i) { ctx.fillText("・" + h.slice(0, 42), 60, 355 + i * 42); });
    ctx.font = "24px sans-serif"; ctx.fillStyle = "#bfdbfe";
    ctx.fillText("Blayceゲーム研究所 IF世界シミュレーター", 60, 585);
    cv.toBlob(function (blob) { download("if-world-timeline.png", blob); });
  }
  function stepYears(n) {
    if (state) resolvePendingAuto(state);
    if (!state || state.pendingDecision || (state.avatar && state.avatar.alive && state.avatar.pendingChoice)) {
      if (state && (state.pendingDecision || (state.avatar && state.avatar.pendingChoice))) pushChat("system", "決断待ちのため時間を進められません");
      return;
    }
    pushUndo(n + "年進める前");
    for (var i = 0; i < n; i++) {
      tickYear(state);
      if (state.pendingDecision || (state.avatar && state.avatar.alive && state.avatar.pendingChoice)) break;
    }
    beep(740, 0.12); save(); renderDynamic();
    if (state.pendingChronicleYear) requestAiChronicle(state.pendingChronicleYear);
  }
  function renderSettings() {
    var el = document.getElementById("ifw-settings-box"); if (!el) return;
    if (el.innerHTML) { el.innerHTML = ""; return; }
    var st = state.settings;
    function tog(key, label) { return '<button class="ifw-btn' + (st[key] ? " on" : "") + '" data-set-toggle="' + key + '" aria-pressed="' + !!st[key] + '">' + label + (st[key] ? " ON" : " OFF") + "</button>"; }
    el.innerHTML = "<div class='ifw-record'><h2>⚙️ 設定・ヘルプ</h2>" +
      "<div class='ifw-actions'>" + tog("sound","🔔 効果音") + tog("music","🎵 音楽") + tog("labels","🏷️ 国名ラベル") +
      tog("capitals","⭐ 首都マーカー") + tog("lines","〰️ 同盟/対立の線") + tog("autoPauseImportant","⏸ 重要イベントで自動停止") +
      tog("tts","🔊 AI返答の読み上げ") + "</div>" +
      godSettingsHtml() +
      "<p>テーマ: " + [["auto","自動"],["light","ライト"],["dark","ダーク"]].map(function(o){return '<button class="ifw-chip'+(st.theme===o[0]?" on":"")+'" data-set-theme="'+o[0]+'">'+o[1]+"</button>";}).join(" ") +
      "　文字サイズ: " + [[0.9,"小"],[1,"標準"],[1.15,"大"]].map(function(o){return '<button class="ifw-chip'+(st.fontScale===o[0]?" on":"")+'" data-set-font="'+o[0]+'">'+o[1]+"</button>";}).join(" ") + "</p>" +
      "<p>決断イベント頻度: " + [["rare","少なめ"],["normal","標準"],["often","多め"]].map(function(o){return '<button class="ifw-chip'+(st.decisionFreq===o[0]?" on":"")+'" data-set-freq="'+o[0]+'">'+o[1]+"</button>";}).join(" ") +
      "　色分け: " + [["normal","通常"],["cb","色覚配慮"]].map(function(o){return '<button class="ifw-chip'+(st.palette===o[0]?" on":"")+'" data-set-palette="'+o[0]+'">'+o[1]+"</button>";}).join(" ") + "</p>" +
      "<h3>⌨️ キーボードショートカット</h3><ul class='ifw-news'>" +
      "<li><b>Space</b> 停止/再生　<b>→</b> 1年進める　<b>Shift+→</b> 10年スキップ</li>" +
      "<li><b>C</b> チャット　<b>M</b> メニュー　<b>Esc</b> シートを閉じる　<b>Ctrl/⌘+Z</b> 取り消し</li>" +
      "<li>地図: ドラッグ移動、ピンチ/ホイール/ダブルタップ拡大、長押しで比較国に設定</li></ul>" +
      "<h3>🧭 遊び方</h3><p class='ifw-note'>時間が進む世界を地図で眺め、下部バーの💬からAIに指示したり、☰メニューで国・会社・人を操作したりできます。通常は決断イベントで時間が止まりますが、⚡神モードでは決断も人生の岐路も自動で選ばれて時間が止まらず、眺めるだけで世界が進みます。指標編集・災害発動・時間ジャンプも神モードの設定で個別にON/OFFできます。</p></div>";
    el.querySelectorAll("[data-set-toggle]").forEach(function (b) {
      b.addEventListener("click", function () {
        var key = b.dataset.setToggle; state.settings[key] = !state.settings[key];
        if (key === "music") toggleMusic();
        if (key === "sound" && state.settings.sound) beep(880, 0.15);
        save(); el.innerHTML = ""; renderSettings(); renderMap();
      });
    });
    el.querySelectorAll("[data-set-theme]").forEach(function(b){b.addEventListener("click",function(){state.settings.theme=b.dataset.setTheme;save();applySettings();el.innerHTML="";renderSettings();});});
    el.querySelectorAll("[data-set-font]").forEach(function(b){b.addEventListener("click",function(){state.settings.fontScale=Number(b.dataset.setFont);save();applySettings();el.innerHTML="";renderSettings();});});
    el.querySelectorAll("[data-set-freq]").forEach(function(b){b.addEventListener("click",function(){state.settings.decisionFreq=b.dataset.setFreq;save();el.innerHTML="";renderSettings();});});
    el.querySelectorAll("[data-set-palette]").forEach(function(b){b.addEventListener("click",function(){state.settings.palette=b.dataset.setPalette;save();el.innerHTML="";renderSettings();renderMap();});});
    bindGodSettings(el, function () { el.innerHTML = ""; renderSettings(); });
  }
  // 神モードのカスタム設定UI（設定画面と神パネルで共用）
  function godSettingsHtml() {
    var g = godSettings(state);
    function gtog(key, label) {
      return '<button class="ifw-btn' + (g[key] ? " on" : "") + '" data-god-toggle="' + key + '" aria-pressed="' + !!g[key] + '">' +
        label + (g[key] ? " ON" : " OFF") + "</button>";
    }
    return "<h3>⚡ 神モード</h3>" +
      "<p class='ifw-note'>決断の自動選択も含め、項目ごとにカスタムできます。自動選択の結果はニュースとティッカーに表示されます。</p>" +
      "<div class='ifw-subsec'><h4>🤖 自動選択の設定</h4><div class='ifw-actions'>" +
      '<button class="ifw-btn' + (g.enabled ? " on" : "") + '" data-god-enabled aria-pressed="' + !!g.enabled + '">⚡ 神モード' + (g.enabled ? " ON" : " OFF") + "</button>" +
      gtog("autoDecision", "🤖 決断を自動選択") + gtog("autoAvatar", "🧑 人生の岐路を自動選択") +
      gtog("pauseImportant", "⏸ 重要イベントで止める") + "</div>" +
      "<p>自動選択の傾向: " + [["balanced","バランス"],["peace","🕊️ 平和寄り"],["growth","📈 発展寄り"],["chaos","🌀 カオス"]].map(function(o){
        return '<button class="ifw-chip' + (g.tendency === o[0] ? " on" : "") + '" data-god-tendency="' + o[0] + '">' + o[1] + "</button>";
      }).join(" ") + "</p>" +
      (g.enabled && g.autoDecision ? "<p class='ifw-note'>いまは決断が自動選択され、時間は止まりません。チャット指示や地図操作はそのままできます。</p>" : "") + "</div>" +
      "<div class='ifw-subsec'><h4>⚡ 神の力の許可</h4><div class='ifw-actions'>" +
      gtog("editStats", "✏️ 指標の直接編集") + gtog("disasters", "🌋 災害発動") +
      gtog("timeJump", "⏩ 時間ジャンプ") + "</div></div>";
  }
  function bindGodSettings(el, rerender) {
    var en = el.querySelector("[data-god-enabled]");
    if (en) en.addEventListener("click", function () { toggleGodMode(); if (rerender) rerender(); });
    el.querySelectorAll("[data-god-toggle]").forEach(function (b) {
      b.addEventListener("click", function () {
        var key = b.dataset.godToggle;
        normalizeState(state);
        state.god[key] = !state.god[key];
        var msgs = resolvePendingAuto(state);
        msgs.forEach(function (m) { pushChat("system", m); });
        state.autoDecisions = autoDecisionOn(state); state.watchMode = state.autoDecisions;
        save(); markGodButtons(); renderDynamic(); renderGodPanel();
        if (rerender) rerender();
      });
    });
    el.querySelectorAll("[data-god-tendency]").forEach(function (b) {
      b.addEventListener("click", function () {
        normalizeState(state);
        state.god.tendency = b.dataset.godTendency;
        save(); renderGodPanel();
        if (rerender) rerender();
      });
    });
  }
  // 神パネル（メニューシート内）: 設定＋指標編集＋災害発動＋時間ジャンプ＋自動選択ログ
  function renderGodPanel() {
    var el = document.getElementById("ifw-god-box"); if (!el || !state) return;
    var sheetBody = el.closest ? el.closest(".ifw-sheet-body") : null;
    var keepScroll = sheetBody ? sheetBody.scrollTop : 0;
    var hadGodContent = !!el.innerHTML;
    var openGodSecs = Array.prototype.map.call(el.querySelectorAll("details.ifw-god-sec[open]"),
      function (d) { return d.dataset.godSec; });
    var restoreScroll = function () { if (sheetBody) sheetBody.scrollTop = keepScroll; };
    var g = godSettings(state);
    if (!g.enabled) {
      el.innerHTML = "<div class='ifw-record ifw-god'><h2>⚡ 神モード</h2>" +
        "<p class='ifw-note'>決断も人生の岐路も自動で選ばれて、時間は止まらず流れます。眺めるだけでOK。指標編集・災害・時間ジャンプもここでカスタムできます。</p>" +
        '<div class="ifw-actions"><button class="ifw-btn primary" data-god-enabled>⚡ 神モードをONにする</button></div></div>';
      bindGodSettings(el, null);
      restoreScroll();
      return;
    }
    var countryOpts = state.countries.map(function (c) {
      return '<option value="' + c.id + '"' + (c.id === state.playerCountry ? " selected" : "") + ">" + c.flag + " " + esc(c.name) + "</option>";
    }).join("");
    var html = "<div class='ifw-record ifw-god'><h2>⚡ 神モード中</h2>" + godSettingsHtml() +
      '<div id="ifw-god-full"></div>';
    if (state.autoLog && state.autoLog.length) {
      html += "<div class='ifw-subsec'><h4>🤖 自動選択ログ</h4><ul class='ifw-news'>" +
        state.autoLog.slice(-8).reverse().map(function (l) {
          return "<li><b>" + l.year + "年</b> " + esc(l.kind) + "「" + esc(l.title) + "」→ " + esc(l.label) + "</li>";
        }).join("") + "</ul></div>";
    }
    el.innerHTML = html + "</div>";
    bindGodSettings(el, null);
    renderGodFull();
    if (hadGodContent) el.querySelectorAll("details.ifw-god-sec").forEach(function (d) {
      d.open = openGodSecs.indexOf(d.dataset.godSec) >= 0;
    });
    restoreScroll();
  }
  function godJumpYears(n) {
    if (!state) return;
    pushUndo(n + "年ジャンプ前");
    var done = 0;
    for (var i = 0; i < n; i++) {
      resolvePendingAuto(state);
      if (state.pendingDecision || (state.avatar && state.avatar.alive && state.avatar.pendingChoice)) break;
      tickYear(state); done++;
      resolvePendingAuto(state);
      if (state.pendingDecision || (state.avatar && state.avatar.alive && state.avatar.pendingChoice)) break;
    }
    pushChat("system", "⏩ " + done + "年ジャンプして " + state.year + "年になりました" +
      (done < n ? "（決断待ちで止まりました）" : ""));
    save(); renderDynamic();
    if (state.pendingChronicleYear) requestAiChronicle(state.pendingChronicleYear);
  }

  // ---------- みんなのIF（人気テーマ・最近の世界） ----------
  var THEME_EXAMPLES = {
    "石油・資源": "日本で石油が発見されたら", "魔法・ファンタジー": "魔法が使える世界だったら",
    "恐竜": "恐竜が絶滅しなかったら", "AI・ロボット": "AIが自我を持ったら",
    "宇宙": "人類が火星に移住したら", "戦争・軍事": "大国同士が戦争を始めたら",
    "同盟・外交": "アメリカと中国が同盟したら", "動物": "猫が人間の言葉を話せたら",
    "海・島": "海底都市が次々に建ったら", "気候・災害": "隕石が地球に近づいたら",
    "寿命・健康": "人類の平均寿命が150歳になったら", "お金・経済": "お金が存在しない世界だったら",
    "言語・文化": "全ての国が同じ言語を話したら", "技術・発明": "人類がテレパシーを使えたら",
    "日本": "日本が世界一の大国だったら", "アメリカ": "アメリカが分裂したら",
    "中国": "中国が民主化したら", "ヨーロッパ": "ヨーロッパが一つの国になったら"
  };
  function everyoneHtml(data, compact) {
    var themes = (data && data.themes) || [];
    var recent = (data && data.recent) || [];
    var html = "";
    if (themes.length) {
      html += "<h3>🔥 人気のIFテーマ</h3><div class='ifw-theme-chips'>" + themes.map(function (t) {
        return "<button class='ifw-chip' data-theme-pick='" + esc(t.theme) + "'>" + esc(t.theme) +
          " <small>×" + t.count + "</small></button>";
      }).join("") + "</div>";
    }
    if (recent.length) {
      html += "<h3>🆕 最近の世界</h3><ul class='ifw-news'>" +
        recent.slice(0, compact ? 5 : 20).map(function (r) {
          return "<li><button class='ifw-recent-pick' data-recent-pick='" + esc(r.title || "") + "'>「" +
            esc(r.title || "") + "」</button> <small>" + esc(r.name || "名無し") + (r.god ? " ⚡神" : "") + " / スコア " + r.score +
            "（" + esc(r.rank || "-") + "）/ " + r.years + "年</small></li>";
        }).join("") + "</ul>";
    }
    if (!themes.length && !recent.length) {
      html += "<p class='ifw-note'>まだみんなのIFがありません。最初の世界を作って、ランキング登録で共有してみよう。</p>";
    }
    return html;
  }
  function loadEveryone(boxId, compact, onPick) {
    var box = document.getElementById(boxId); if (!box) return;
    fetch(WORKER_URL + "/ranking").then(function (r) { return r.json(); }).then(function (data) {
      var el = document.getElementById(boxId); if (!el) return;
      el.innerHTML = everyoneHtml(data, compact);
      el.querySelectorAll("[data-theme-pick]").forEach(function (b) {
        b.addEventListener("click", function () {
          onPick(THEME_EXAMPLES[b.dataset.themePick] || b.dataset.themePick);
        });
      });
      el.querySelectorAll("[data-recent-pick]").forEach(function (b) {
        b.addEventListener("click", function () { onPick(b.dataset.recentPick); });
      });
    }).catch(function () {
      var el = document.getElementById(boxId);
      if (el) el.innerHTML = "<p class='ifw-note'>みんなのIFを読み込めませんでした。</p>";
    });
  }

  function renderStart() {
    stashAd(); sheet = null;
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
      '<div class="ifw-everyone"><h2>👀 みんなのIF</h2><div id="ifw-everyone-box"><p class="ifw-note">読み込み中……</p></div>' +
      '<p class="ifw-note">テーマや世界名をタップすると、下の自由入力に入ります。指示文そのものは保存されず、テーマだけ匿名で集計しています。</p></div>' +
      '<h2>世界の進み方</h2><div class="ifw-optrow" id="ifw-mode-row">' +
      '<button class="ifw-opt" data-mode="classic"><b>📚 クラシック</b><small>現実に近い展開。歴史の節目も起きる</small></button>' +
      '<button class="ifw-opt" data-mode="alternative"><b>🌀 オルタナティブ</b><small>毎回違う展開。波乱万丈</small></button></div>' +
      '<h2>単位を選ぶ（世界／国の中の県・州）</h2><div class="ifw-optrow" id="ifw-scope-row">' +
      '<button class="ifw-opt" data-scope="world"><b>🌐 世界（50か国）</b><small>国単位で治める</small></button>' +
      '<button class="ifw-opt" data-scope="country"><b>🗾 国の中（県・州・市）</b><small>全部の国で県/州単位＋市・地方・鉄道</small></button></div>' +
      '<div class="ifw-optrow" id="ifw-scope-country-row" hidden>' +
      '<select id="ifw-scope-country" aria-label="県・州単位で遊ぶ国">' +
      baseCountries().map(function (c) { return '<option value="' + c.id + '">' + c.flag + " " + esc(c.name) + " の県・州で遊ぶ</option>"; }).join("") +
      '</select></div>' +
      '<h2>治める国と時代</h2><div class="ifw-optrow">' +
      '<select id="ifw-player-country" aria-label="治める国">' +
      baseCountries().map(function (c) { return '<option value="' + c.id + '">' + c.flag + " " + esc(c.name) + "</option>"; }).join("") +
      '</select></div><div class="ifw-optrow" id="ifw-era-row">' +
      ERAS.map(function (e) { return '<button class="ifw-opt small" data-era="' + e.year + '"><b>' + esc(e.label) + '</b></button>'; }).join("") +
      '</div><div class="ifw-optrow" style="margin-top:10px">' +
      '<button class="ifw-opt small" id="ifw-opt-avatar"><b>🧑 人物に成り代わる</b><small>1人の人生として決断していく</small></button>' +
      '<button class="ifw-opt small" id="ifw-opt-aichron"><b>🤖 AI年代記</b><small>10年ごとにAIが歴史を書く（1プレイ最大6回）</small></button>' +
      '<button class="ifw-opt small" id="ifw-opt-god"><b>⚡ 神モード</b><small>決断も自動で選んで眺めるだけ。設定でカスタム可</small></button></div>' +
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
      '<details class="ifw-fold"><summary>🧭 初めての人へ（遊び方）</summary><p class="ifw-note">1. IFを選んで開始 → 2. 地図で時間が進む世界を眺める → 3. 💬指示でAIに世界を変えてもらう → 4. ☰メニューで国・会社・人を操作。決断イベントでは時間が止まって3択が出ます。⚡神モードなら決断も自動で選ばれて眺めるだけでも進みます。</p></details>' +
      '<div class="ifw-actions" style="justify-content:center;margin-top:10px"><label class="ifw-btn">📂 セーブをインポート<input type="file" id="ifw-import-start" accept="application/json" hidden></label></div>' +
      '<p class="ifw-note">チャット指示とAI年代記はAI（無料枠）が解釈します。今日のAI枠が終わっても、世界は動き続けます。指示文そのものは保存せず、魔法・宇宙などのテーマだけ匿名で集計して「みんなのIF」に表示します。世界名はランキング登録時に共有を選んだ場合だけ表示されます。会社・人物は架空です。国の初期値は概算です。地図出典: Natural Earth（パブリックドメイン）簡略化。</p></div>';
    function markOpts() {
      root.querySelectorAll("[data-scope]").forEach(function (b) {
        b.classList.toggle("on", (b.dataset.scope === "world") === (startOpts.scope === "world"));
      });
      var scopeRow = document.getElementById("ifw-scope-country-row");
      if (scopeRow) scopeRow.hidden = startOpts.scope === "world";
      var scopeSel = document.getElementById("ifw-scope-country");
      if (scopeSel && startOpts.scope !== "world") scopeSel.value = startOpts.scope;
      root.querySelectorAll("[data-mode]").forEach(function (b) { b.classList.toggle("on", b.dataset.mode === startOpts.mode); });
      root.querySelectorAll("[data-era]").forEach(function (b) { b.classList.toggle("on", Number(b.dataset.era) === startOpts.startYear); });
      document.getElementById("ifw-player-country").value = startOpts.playerCountry;
      document.getElementById("ifw-opt-avatar").classList.toggle("on", startOpts.avatar);
      document.getElementById("ifw-opt-aichron").classList.toggle("on", startOpts.aiChronicle);
      document.getElementById("ifw-opt-god").classList.toggle("on", startOpts.godMode);
    }
    document.getElementById("ifw-opt-avatar").addEventListener("click", function () { startOpts.avatar = !startOpts.avatar; markOpts(); });
    document.getElementById("ifw-opt-aichron").addEventListener("click", function () { startOpts.aiChronicle = !startOpts.aiChronicle; markOpts(); });
    document.getElementById("ifw-opt-god").addEventListener("click", function () { startOpts.godMode = !startOpts.godMode; markOpts(); });
    root.querySelectorAll("[data-mode]").forEach(function (b) {
      b.addEventListener("click", function () { startOpts.mode = b.dataset.mode; markOpts(); });
    });
    root.querySelectorAll("[data-scope]").forEach(function (b) {
      b.addEventListener("click", function () {
        startOpts.scope = b.dataset.scope === "world" ? "world"
          : (document.getElementById("ifw-scope-country").value || "jp");
        markOpts();
      });
    });
    document.getElementById("ifw-scope-country").addEventListener("change", function (ev) {
      startOpts.scope = ev.target.value; markOpts();
    });
    root.querySelectorAll("[data-era]").forEach(function (b) {
      b.addEventListener("click", function () { startOpts.startYear = Number(b.dataset.era); markOpts(); });
    });
    document.getElementById("ifw-player-country").addEventListener("change", function (ev) { startOpts.playerCountry = ev.target.value; });
    markOpts();
    root.querySelectorAll("[data-preset]").forEach(function (b) {
      b.addEventListener("click", function () {
        var p = PRESETS.filter(function (x) { return x.id === b.dataset.preset; })[0];
        startWithScope(p.id, p.title, startOpts);
      });
    });
    var cont = document.getElementById("ifw-continue");
    if (cont) cont.addEventListener("click", function () {
      loadAdmin1(saved.scope, function () { startWorld(normalizeState(saved)); });
    });
    function startFree(text) {
      startWithScope("real", text.slice(0, 40), startOpts, function () { sendInstruction(text); });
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
    var imp = document.getElementById("ifw-import-start");
    if (imp) imp.addEventListener("change", function () { importSave(imp.files[0]); });
    loadEveryone("ifw-everyone-box", true, function (text) {
      var input = document.getElementById("ifw-free-input");
      if (input) { input.value = text.slice(0, 80); input.focus(); input.scrollIntoView({ block: "center" }); }
    });
  }

  function startWorld(s) {
    state = normalizeState(s); resolvePendingAuto(state);
    selected = null; chatLog = []; mapCam = null; mapView = "world"; tab = "country";
    godSel = { country: state.playerCountry, company: null, person: null,
      relA: state.playerCountry, relB: (state.countries[1] || state.countries[0]).id,
      land: (state.countries[1] || state.countries[0]).id, owner: state.playerCountry,
      disasterType: "quake", disasterCountry: state.playerCountry };
    renderMain(); save(); startTimer();
  }
  function startTimer() {
    stopTimer();
    if (speed === 0) return;
    var interval = speed === 0.2 ? 8000 : speed === 0.5 ? 4500 : speed === 1 ? 2500 : speed === 10 ? 260 : 700;
    timer = setInterval(function () {
      resolvePendingAuto(state); // 神モードの自動選択ONなら待ちを消化して止めない
      if (state.pendingDecision) return; // 決断待ちのあいだ時間は止まる（ひと息）
      if (state.avatar && state.avatar.alive && state.avatar.pendingChoice) return; // 人生の岐路でも止まる
      var newsBefore = state.news[0] ? state.news[0].text : "";
      tickYear(state); save(); renderDynamic();
      var latest = state.news[0] ? state.news[0].text : "";
      var pauseImportant = isGodMode(state) ? godSettings(state).pauseImportant
        : !!(state.settings && state.settings.autoPauseImportant);
      if (pauseImportant && latest !== newsBefore &&
          /大イベント|歴史の節目|目標達成|技術ツリー解放/.test(latest)) {
        speed = 0; stopTimer(); markSpeed(); beep(523, 0.25);
        pushChat("system", "重要イベントで自動停止しました: " + latest);
      }
      if (state.pendingChronicleYear) requestAiChronicle(state.pendingChronicleYear);
    }, interval);
  }
  function stopTimer() { if (timer) { clearInterval(timer); timer = null; } }

  function renderMain() {
    stashAd();
    root.innerHTML =
      '<div class="ifw-app">' +
      '<header class="ifw-head"><div class="ifw-title"><b>🌐 ' + esc(state.title) + '</b><span class="ifw-year" id="ifw-year"></span><span class="ifw-god-badge" id="ifw-god-badge" hidden>⚡神モード</span></div>' +
      '<div class="ifw-stats" id="ifw-stats"></div></header>' +
      '<div class="ifw-map-wrap"><div class="ifw-map-controls">' +
      '<select id="ifw-map-metric" aria-label="地図の色分け">' +
      [["gdp","GDP"],["happy","幸福度"],["tech","技術"],["military",isCountryScope(state)?"防災力":"軍事"],["stability","安定度"]].map(function(m){return '<option value="'+m[0]+'">'+m[1]+'で色分け</option>';}).join("") +
      '</select><button class="ifw-chip" id="ifw-map-labels" aria-label="地名ラベル切替">🏷️</button>' +
      '<button class="ifw-chip" id="ifw-map-lines" aria-label="同盟と対立の線切替">〰️</button>' +
      '<button class="ifw-chip" id="ifw-map-real" aria-label="実地図切替" aria-pressed="false">🗺️実地図</button>' +
      '<span class="ifw-map-views">' +
      (isCountryScope(state)
        ? [["world","全体"],["north","北部"],["south","南部"],["east","東部"],["west","西部"]]
        : [["world","世界"],["asia","アジア"],["europe","ヨーロッパ"],["americas","アメリカ大陸"]])
        .map(function(v){return '<button class="ifw-chip" data-mapview="'+v[0]+'">'+v[1]+'</button>';}).join("") +
      '</span><button class="ifw-chip ifw-zoom" data-zoom="in" aria-label="地図を拡大">＋</button>' +
      '<button class="ifw-chip ifw-zoom" data-zoom="out" aria-label="地図を縮小">－</button></div>' +
      '<div class="ifw-map-stage"><div class="ifw-map" id="ifw-map" aria-label="世界地図（ドラッグで移動、ピンチ/ホイールで拡大）"></div>' +
      '<div class="ifw-hud ifw-hud-bl" id="ifw-legend"></div>' +
      '<div class="ifw-hud ifw-hud-br" id="ifw-map-alert"></div></div></div>' +
      '<div class="ifw-ticker" id="ifw-ticker" aria-live="polite"></div>' +
      '<div id="ifw-decision" class="ifw-overlay"></div>' +
      '<section class="ifw-sheet" id="ifw-sheet-menu" hidden aria-label="メニュー">' +
      '<div class="ifw-sheet-head"><b>☰ メニュー</b><button class="ifw-btn ifw-sheet-close" data-close-sheet aria-label="閉じる">✕</button></div>' +
      '<div class="ifw-sheet-body">' +
      '<nav class="ifw-menu-jump" aria-label="メニューの項目">' +
      [["time","⏱️ 時間"],["god","⚡ 神モード"],["world","🌐 世界を見る"],["record","📜 記録・分岐"],["share","🔗 共有・保存"],["settings","⚙️ 設定"]].map(function (m) {
        return '<button class="ifw-chip" data-menu-jump="' + m[0] + '">' + m[1] + '</button>';
      }).join("") + '</nav>' +
      '<details class="ifw-menu-sec" data-menu-sec="time" open><summary>⏱️ 時間</summary>' +
      '<div class="ifw-controls" role="group" aria-label="速度プリセット">' +
      '<button class="ifw-btn" data-speed-preset="0.2">🐢 ゆっくり</button><button class="ifw-btn" data-speed-preset="0.5">🚶 じっくり</button><button class="ifw-btn" data-speed-preset="1">▶ 標準</button><button class="ifw-btn" data-speed-preset="4">⏩ 高速</button><button class="ifw-btn" data-speed-preset="10">🚀 爆速</button></div>' +
      '<div class="ifw-controls">' +
      '<button class="ifw-btn" id="ifw-step1">⏭️ 1年進める</button><button class="ifw-btn" id="ifw-step10">⏩ 10年スキップ</button>' +
      '<button class="ifw-btn" id="ifw-undo">↩️ 取り消し</button></div></details>' +
      '<details class="ifw-menu-sec" data-menu-sec="god"' + (isGodMode(state) ? " open" : "") + '><summary>⚡ 神モード</summary>' +
      '<div class="ifw-controls"><button class="ifw-btn" id="ifw-auto" aria-pressed="false">⚡ 神モード</button></div>' +
      '<div id="ifw-god-box"></div></details>' +
      '<details class="ifw-menu-sec" data-menu-sec="world" open><summary>🌐 世界を見る（国・会社・人・ニュース・年表）</summary>' +
      '<div id="ifw-avatar-box"></div>' +
      '<nav class="ifw-tabs">' +
      (isCountryScope(state)
        ? [["country", "🗾 " + unitLabel(state)], ["region", "🧭 地方"], ["city", "🏙️ 市"], ["railway", "🚆 鉄道"],
           ["company", "🏢 会社"], ["person", "🧑 人"], ["news", "📰 ニュース"], ["chronicle", "📜 年表・目標"]]
        : [["country", "🏳️ 国"], ["region", "🧭 地方"], ["railway", "🚆 鉄道"],
           ["company", "🏢 会社"], ["person", "🧑 人"], ["news", "📰 ニュース"], ["chronicle", "📜 年表・目標"]])
        .map(function (t) {
        return '<button class="ifw-tab' + (tab === t[0] ? " on" : "") + '" data-tab="' + t[0] + '">' + t[1] + '</button>';
      }).join("") + '</nav><div id="ifw-list"></div><div id="ifw-detail"></div>' +
      '<canvas id="ifw-graph" width="900" height="150" aria-label="世界GDPの推移グラフ"></canvas>' +
      '<div class="ifw-citizens" id="ifw-citizens"></div>' +
      '<p class="ifw-note">色の付いた国をタップで詳細（小さい国は丸マーカー）。グレーの国は背景表示です。戦争・侵攻で領土の色が変わります。地図出典: Natural Earth（パブリックドメイン）簡略化・海外領土省略。</p></details>' +
      '<details class="ifw-menu-sec" data-menu-sec="record"><summary>📜 記録・分岐・ランキング</summary>' +
      '<div class="ifw-controls">' +
      '<button class="ifw-btn" id="ifw-record">📜 この世界の記録</button>' +
      '<button class="ifw-btn" id="ifw-branch">🌿 分岐・比較</button>' +
      '<button class="ifw-btn" id="ifw-ranking">🏆 ランキング・みんなのIF</button>' +
      '<button class="ifw-btn" id="ifw-aichron-toggle">🤖 AI年代記</button></div>' +
      '<div id="ifw-record-box"></div><div id="ifw-branch-box"></div><div id="ifw-ranking-box"></div></details>' +
      '<details class="ifw-menu-sec" data-menu-sec="share"><summary>🔗 共有・保存</summary>' +
      '<div class="ifw-controls">' +
      '<button class="ifw-btn" id="ifw-share">結果をシェア</button>' +
      '<button class="ifw-btn" id="ifw-share-url">🔗 世界をURLで共有</button>' +
      '<button class="ifw-btn" id="ifw-timeline-img">🖼️ 年表を画像保存</button>' +
      '<button class="ifw-btn" id="ifw-export">💾 エクスポート</button>' +
      '<label class="ifw-btn">📂 インポート<input type="file" id="ifw-import" accept="application/json" hidden></label></div></details>' +
      '<details class="ifw-menu-sec" data-menu-sec="settings"><summary>⚙️ 設定・ヘルプ</summary>' +
      '<div class="ifw-controls">' +
      '<button class="ifw-btn" id="ifw-settings">⚙️ 設定・ヘルプを開く</button>' +
      '<button class="ifw-btn" id="ifw-reset">最初から</button></div>' +
      '<div id="ifw-settings-box"></div></details>' +
      '<div id="ifw-ad-slot" class="ifw-ad-slot"></div>' +
      '</div></section>' +
      '<section class="ifw-sheet ifw-sheet-chat" id="ifw-sheet-chat" hidden aria-label="世界に指示するチャット">' +
      '<div class="ifw-sheet-head"><b>💬 世界に指示する</b><button class="ifw-btn ifw-sheet-close" data-close-sheet aria-label="閉じる">✕</button></div>' +
      '<div class="ifw-examples">' +
      ["日本で石油が発見された", "アメリカと中国が同盟した", "サクラ重工が宇宙事業に参入", "魔法学校が日本にできた"].map(function (ex) {
        return '<button class="ifw-chip" data-ex="' + esc(ex) + '">' + esc(ex) + '</button>';
      }).join("") + '</div>' +
      '<div class="ifw-chat-tools"><select id="ifw-tpl-country" aria-label="指示テンプレートの国"></select>' +
      '<select id="ifw-tpl-action" aria-label="指示テンプレートの内容">' +
      '<option>を世界一の大国にして</option><option>で大発見を起こして</option><option>と同盟を結んで</option><option>に危機を起こして</option><option>の技術を飛躍させて</option></select>' +
      '<button class="ifw-chip" id="ifw-tpl-make">テンプレート作成</button>' +
      '<button class="ifw-chip" id="ifw-ex-shuffle">🔀 例文シャッフル</button>' +
      '<button class="ifw-chip" id="ifw-voice">🎙️ 音声入力</button></div>' +
      '<div id="ifw-chat-history" class="ifw-chat-history"></div>' +
      '<div id="ifw-chat" class="ifw-chat" aria-live="polite"></div>' +
      '<form id="ifw-form" class="ifw-form"><input id="ifw-input" maxlength="200" placeholder="例: インドが月面基地を建設した" autocomplete="off">' +
      '<button class="ifw-btn primary" type="submit">指示する</button></form>' +
      '<p class="ifw-note ifw-chat-note">指示はAIが解釈して世界に反映します（1日の無料枠あり）。指示文そのものは保存せず、テーマだけ匿名で集計して「みんなのIF」に表示します。</p></section>' +
      '<nav class="ifw-bottombar" aria-label="操作バー">' +
      '<button class="ifw-bar-btn" id="ifw-bar-play" aria-label="再生・一時停止" aria-pressed="false">⏸<small>停止</small></button>' +
      '<button class="ifw-bar-btn" id="ifw-bar-step" aria-label="1年進める">⏭️<small>1年進める</small></button>' +
      '<button class="ifw-bar-btn" id="ifw-bar-god" aria-label="神モード切替" aria-pressed="false">⚡<small>神モード</small></button>' +
      '<button class="ifw-bar-btn ifw-bar-chat" data-sheet="chat" aria-expanded="false">💬<small>指示</small><span class="ifw-badge" id="ifw-chat-badge" hidden></span></button>' +
      '<button class="ifw-bar-btn" data-sheet="menu" aria-expanded="false">☰<small>メニュー</small><span class="ifw-badge" id="ifw-menu-badge" hidden>!</span></button>' +
      '</nav></div>';
    placeAd();
    document.getElementById("ifw-bar-play").addEventListener("click", function () {
      speed = speed === 0 ? lastSpeed : 0; startTimer(); markSpeed();
    });
    root.querySelectorAll("[data-menu-jump]").forEach(function (b) {
      b.addEventListener("click", function () { openMenuSection(b.dataset.menuJump); });
    });
    root.querySelectorAll("[data-sheet]").forEach(function (b) {
      b.addEventListener("click", function () { openSheet(sheet === b.dataset.sheet ? null : b.dataset.sheet); });
    });
    root.querySelectorAll("[data-close-sheet]").forEach(function (b) {
      b.addEventListener("click", function () { openSheet(null); });
    });
    root.querySelectorAll("[data-tab]").forEach(function (b) {
      b.addEventListener("click", function () {
        tab = b.dataset.tab; selected = null;
        root.querySelectorAll("[data-tab]").forEach(function (x) { x.classList.toggle("on", x.dataset.tab === tab); });
        renderList();
        var d = document.getElementById("ifw-detail"); if (d) d.innerHTML = "";
      });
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
    document.getElementById("ifw-auto").addEventListener("click", toggleGodMode);
    document.getElementById("ifw-bar-god").addEventListener("click", toggleGodMode);
    markGodButtons(); renderGodPanel();
    document.getElementById("ifw-record").addEventListener("click", renderRecord);
    document.getElementById("ifw-branch").addEventListener("click", renderBranches);
    document.getElementById("ifw-ranking").addEventListener("click", renderRanking);
    var aiChronBtn = document.getElementById("ifw-aichron-toggle");
    function markAiChron() {
      aiChronBtn.classList.toggle("on", !!(state.aiChronicle && state.aiChronicle.enabled));
      aiChronBtn.textContent = "🤖 AI年代記" + (state.aiChronicle && state.aiChronicle.enabled ? "ON（残り" + Math.max(0, 6 - state.aiChronicle.used) + "回）" : "OFF");
    }
    aiChronBtn.addEventListener("click", function () {
      state.aiChronicle = state.aiChronicle || { enabled: false, used: 0 };
      state.aiChronicle.enabled = !state.aiChronicle.enabled;
      markAiChron(); save();
      pushChat("system", state.aiChronicle.enabled ? "AI年代記をONにしました。次の10年区切りでAIが歴史を書きます（1プレイ最大6回、AI枠を消費）" : "AI年代記をOFFにしました");
    });
    applySettings(); markUndo();
    document.getElementById("ifw-undo").addEventListener("click", doUndo);
    document.getElementById("ifw-step1").addEventListener("click", function(){ stepYears(1); });
    document.getElementById("ifw-step10").addEventListener("click", function(){ stepYears(10); });
    document.getElementById("ifw-bar-step").addEventListener("click", function(){ stepYears(1); });
    document.getElementById("ifw-settings").addEventListener("click", renderSettings);
    document.getElementById("ifw-export").addEventListener("click", exportSave);
    document.getElementById("ifw-timeline-img").addEventListener("click", saveTimelineImage);
    document.getElementById("ifw-import").addEventListener("change", function(ev){ importSave(ev.target.files[0]); });
    document.getElementById("ifw-share-url").addEventListener("click", function(){
      var url = encodeStateUrl();
      if (navigator.clipboard && navigator.clipboard.writeText) navigator.clipboard.writeText(url).then(function(){ pushChat("system", "共有URLをコピーしました（" + url.length + "文字）"); });
      else prompt("共有URLをコピーしてください", url);
    });
    root.querySelectorAll("[data-speed-preset]").forEach(function(b){ b.addEventListener("click", function(){ speed = Number(b.dataset.speedPreset); startTimer(); markSpeed(); }); });
    var lblBtn = document.getElementById("ifw-map-labels"), lineBtn = document.getElementById("ifw-map-lines");
    function markMapToggles(){ lblBtn.classList.toggle("on", !!state.settings.labels); lineBtn.classList.toggle("on", !!state.settings.lines); }
    lblBtn.addEventListener("click", function(){ state.settings.labels = !state.settings.labels; save(); markMapToggles(); renderMap(); });
    lineBtn.addEventListener("click", function(){ state.settings.lines = !state.settings.lines; save(); markMapToggles(); renderMap(); });
    var realBtn = document.getElementById("ifw-map-real");
    if (realBtn) {
      realBtn.classList.toggle("on", realMap);
      realBtn.setAttribute("aria-pressed", realMap ? "true" : "false");
      realBtn.addEventListener("click", function () {
        if (mapCam) { // 投影法が変わるので中心緯度を変換する
          var centerLat = realMap ? invMercY(mapCam.cy) : 84 - mapCam.cy / 1000 * 360;
          realMap = !realMap;
          mapCam.cy = realMap ? mercY(centerLat) : (84 - centerLat) / 360 * 1000;
        } else realMap = !realMap;
        realBtn.classList.toggle("on", realMap);
        realBtn.setAttribute("aria-pressed", realMap ? "true" : "false");
        renderMap();
      });
    }
    markMapToggles();
    var tplCountry = document.getElementById("ifw-tpl-country");
    tplCountry.innerHTML = state.countries.map(function(c){ return '<option value="'+esc(c.name)+'">'+c.flag+" "+esc(c.name)+"</option>"; }).join("");
    document.getElementById("ifw-tpl-make").addEventListener("click", function(){
      document.getElementById("ifw-input").value = tplCountry.value + document.getElementById("ifw-tpl-action").value;
      document.getElementById("ifw-input").focus();
    });
    document.getElementById("ifw-ex-shuffle").addEventListener("click", function(){
      var pool = EXAMPLE_POOL.slice().sort(function(){ return Math.random()-0.5; }).slice(0,4);
      root.querySelectorAll("[data-ex]").forEach(function(b,i){ b.dataset.ex = pool[i]; b.textContent = pool[i]; });
    });
    document.getElementById("ifw-voice").addEventListener("click", function(){
      var SR = window.SpeechRecognition || window.webkitSpeechRecognition;
      if (!SR) { pushChat("system", "このブラウザは音声入力に対応していません"); return; }
      var rec = new SR(); rec.lang = "ja-JP"; rec.interimResults = false;
      pushChat("system", "🎙️ 聞き取り中… 話してください");
      rec.onresult = function(ev){ document.getElementById("ifw-input").value = ev.results[0][0].transcript; };
      rec.onerror = function(){ pushChat("system", "音声入力に失敗しました"); };
      rec.start();
    });
    // シートを下スワイプで閉じる
    root.querySelectorAll(".ifw-sheet-head").forEach(function(head){
      var startY = null;
      head.addEventListener("touchstart", function(ev){ startY = ev.touches[0].clientY; }, { passive: true });
      head.addEventListener("touchend", function(ev){
        if (startY != null && ev.changedTouches[0].clientY - startY > 56) openSheet(null);
        startY = null;
      }, { passive: true });
    });
    markAiChron();
    document.getElementById("ifw-map-metric").value = mapMetric;
    document.getElementById("ifw-map-metric").addEventListener("change", function (ev) { mapMetric = ev.target.value; renderMap(); });
    root.querySelectorAll("[data-mapview]").forEach(function (b) {
      b.addEventListener("click", function () { mapView = b.dataset.mapview; mapCam = viewCam(mapView); renderMap(); });
    });
    root.querySelectorAll("[data-zoom]").forEach(function (b) {
      b.addEventListener("click", function () { zoomMap(b.dataset.zoom === "in" ? 0.68 : 1.47); });
    });
    attachMapPan();
    var keepSheet = sheet;
    markSpeed(); renderDynamic(); renderChat(); markChatBadge();
    if (keepSheet) openSheet(keepSheet);
  }
  function markSpeed() {
    if (speed !== 0) lastSpeed = speed;
    root.querySelectorAll("[data-speed-preset]").forEach(function (b) {
      b.classList.toggle("on", Number(b.dataset.speedPreset) === speed);
    });
    var play = document.getElementById("ifw-bar-play");
    if (play) {
      play.innerHTML = speed === 0 ? "▶<small>再生</small>" : "⏸<small>停止</small>";
      play.classList.toggle("on", speed !== 0);
      play.setAttribute("aria-pressed", speed !== 0 ? "true" : "false");
    }
  }
  // メニューの項目セクションを開いて、その位置までスクロールする
  function openMenuSection(name) {
    var sec = root.querySelector('[data-menu-sec="' + name + '"]');
    if (!sec) return;
    sec.open = true;
    if (sec.scrollIntoView) sec.scrollIntoView({ block: "start", behavior: "smooth" });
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
      "<span>" + (isCountryScope(state) ? "全体の経済" : "世界GDP") + " <b>" + fmt(snap.worldGdp) + moneyUnit(state) + "</b></span>" +
      "<span>人口 <b>" + popText(state, snap.worldPop) + "</b></span>" +
      "<span>経済1位 <b>" + topC.flag + " " + esc(topC.name) + "</b></span>" +
      "<span>最大企業 <b>" + esc(topCo.name) + "</b></span>" +
      "<span>予算 <b>" + fmt(state.budget || 0, 2) + moneyUnit(state) + "</b></span>" +
      "<span>🚆路線 <b>" + (state.railways || []).length + "本</b></span>" +
      "<span>治める" + unitLabel(state) + " <b>" + (pc ? pc.flag + " " + esc(pc.name) : "-") + "</b>（" + (state.mode === "classic" ? "クラシック" : "オルタナティブ") + "）</span>" +
      "<span>現実との乖離 <b>" + ws.divergence + "</b></span>" +
      "<span>世界スコア <b>" + ws.score + "（" + ws.rank + "）</b></span>" +
      "<span>この世界で生まれた人 <b>" + popText(state, state.births) + "</b> / 去った人 <b>" + popText(state, state.deaths) + "</b></span>";
    if (state.activeDisasters && state.activeDisasters.length) {
      document.getElementById("ifw-stats").innerHTML += "<span>" + state.activeDisasters.map(function (d) {
        return d.icon + " " + esc(d.name) + " 復興中（" + d.year + "年〜）";
      }).join(" / ") + "</span>";
    }
    document.getElementById("ifw-stats").innerHTML +=
      "<span>🌡️ 気温上昇 <b>+" + fmt(state.world.climate, 2) + "℃</b></span>" +
      "<span>🚀 宇宙開発 <b>" + Math.round(state.world.space) + "%</b></span>" +
      "<span>🌐 貿易 <b>" + Math.round(state.world.tradeVolume) + "</b></span>" +
      "<span>🔬 技術解放 <b>" + state.world.techUnlocked.length + "/" + TECH_TREE.length + "</b></span>" +
      (isGodMode(state) ? "<span>⚡ <b>神モード中</b>（" +
        ({ balanced: "バランス", peace: "平和寄り", growth: "発展寄り", chaos: "カオス" })[godSettings(state).tendency] + "）</span>" : "");
    var ticker = document.getElementById("ifw-ticker");
    if (ticker) {
      var latest = state.news[0];
      var godOn = isGodMode(state);
      ticker.classList.toggle("ifw-ticker-god", godOn);
      ticker.textContent = (godOn ? "⚡ 神モード｜" : "") +
        (latest ? "📰 " + latest.year + "年 " + latest.text : "📰 世界は動き出している…");
      var lastAuto = state.autoLog && state.autoLog[state.autoLog.length - 1];
      if (godOn && lastAuto && lastAuto.year >= state.year - 1 &&
          (!latest || latest.text.indexOf(lastAuto.label) < 0)) {
        ticker.textContent += "｜🤖 自動選択: 「" + lastAuto.title + "」→ " + lastAuto.label;
      }
      ticker.title = ticker.textContent;
    }
    markGodButtons();
    drawGraph();
    markGodButtons();
    renderMap(); renderCitizens(); renderDecision(); renderAvatar(); markMenuBadge();
    renderList();
    if (selected) renderDetail();
  }
  function viewCam(name) {
    if (state && isCountryScope(state)) {
      var lons = state.countries.map(function (c) { return c.lon; });
      var lats = state.countries.map(function (c) { return c.lat; });
      var minLon = Math.min.apply(null, lons), maxLon = Math.max.apply(null, lons);
      var minLat = Math.min.apply(null, lats), maxLat = Math.max.apply(null, lats);
      var cLon = (minLon + maxLon) / 2, cLat = (minLat + maxLat) / 2;
      var span = Math.max(4, maxLon - minLon);
      function cam(lon, lat, w) {
        return { cx: (lon + 180) / 360 * 1000,
          cy: realMap ? mercY(lat) : (84 - lat) / 360 * 1000, w: w };
      }
      var fullW = clamp(span / 360 * 1000 * 1.25, 60, 1050);
      return { world: cam(cLon, cLat, fullW),
        north: cam(cLon, (cLat + maxLat) / 2, fullW * 0.62),
        south: cam(cLon, (cLat + minLat) / 2, fullW * 0.62),
        east: cam((cLon + maxLon) / 2, cLat, fullW * 0.62),
        west: cam((cLon + minLon) / 2, cLat, fullW * 0.62) }[name] || cam(cLon, cLat, fullW);
    }
    return { world: { cx: 500, cy: realMap ? 500 : 198, w: 1000 },
      asia: { cx: 812, cy: realMap ? 430 : 180, w: 380 },
      europe: { cx: 531, cy: realMap ? 330 : 86, w: 240 },
      americas: { cx: 222, cy: realMap ? 470 : 197, w: 410 } }[name] ||
      { cx: 500, cy: realMap ? 500 : 198, w: 1000 };
  }
  function zoomMap(factor) {
    if (!mapCam) mapCam = viewCam(mapView);
    mapCam.w = clamp(mapCam.w * factor, 24, 1050);
    renderMap();
  }
  function attachMapPan() {
    var el = document.getElementById("ifw-map"); if (!el) return;
    var pointers = {}, lastDist = 0, moved = 0;
    el.addEventListener("pointerdown", function (ev) {
      pointers[ev.pointerId] = { x: ev.clientX, y: ev.clientY };
      moved = 0; mapDragged = false;
      try { el.setPointerCapture(ev.pointerId); } catch (e) {}
    });
    el.addEventListener("pointermove", function (ev) {
      var prev = pointers[ev.pointerId]; if (!prev) return;
      var dx = ev.clientX - prev.x, dy = ev.clientY - prev.y;
      pointers[ev.pointerId] = { x: ev.clientX, y: ev.clientY };
      var ids = Object.keys(pointers);
      if (!mapCam) mapCam = viewCam(mapView);
      if (ids.length === 2) { // ピンチ拡大
        var a = pointers[ids[0]], b = pointers[ids[1]];
        var dist = Math.hypot(a.x - b.x, a.y - b.y);
        if (lastDist > 0 && dist > 0) { mapCam.w = clamp(mapCam.w * lastDist / dist, 24, 1050); renderMap(); }
        lastDist = dist; mapDragged = true; return;
      }
      moved += Math.abs(dx) + Math.abs(dy);
      if (moved > 6) mapDragged = true;
      if (mapDragged && el.clientWidth) {
        var unit = mapCam.w / el.clientWidth;
        mapCam.cx -= dx * unit; mapCam.cy -= dy * unit;
        renderMap();
      }
    });
    function endPointer(ev) { delete pointers[ev.pointerId]; if (!Object.keys(pointers).length) lastDist = 0; }
    el.addEventListener("pointerup", endPointer);
    el.addEventListener("pointercancel", endPointer);
    el.addEventListener("dblclick", function () { zoomMap(0.62); });
    var pressTimer = null;
    el.addEventListener("pointerdown", function (ev) {
      var target = ev.target.closest ? ev.target.closest("[data-map]") : null;
      if (!target) return;
      pressTimer = setTimeout(function () {
        compareId = target.dataset.map; mapDragged = true;
        pushChat("system", "比較国に設定しました。別の国を開くと2か国比較が表示されます");
        if (navigator.vibrate) navigator.vibrate(30);
      }, 650);
    });
    ["pointerup","pointercancel","pointermove"].forEach(function(t){ el.addEventListener(t, function(){ if (pressTimer) { clearTimeout(pressTimer); pressTimer = null; } }); });
    el.addEventListener("wheel", function (ev) {
      ev.preventDefault();
      zoomMap(ev.deltaY < 0 ? 0.85 : 1.18);
    }, { passive: false });
  }
  function selectCountry(id) {
    tab = "country"; selected = "country:" + id;
    root.querySelectorAll("[data-tab]").forEach(function (b) { b.classList.toggle("on", b.dataset.tab === tab); });
    renderList(); renderDetail(); renderMap();
    openSheet("menu"); // 詳細と操作ボタンはメニューシートで見せる
    openMenuSection("world");
  }
  function mercY(lat) {
    var la = clamp(lat, -85, 85) * Math.PI / 180;
    return (1 - Math.log(Math.tan(la) + 1 / Math.cos(la)) / Math.PI) / 2 * 1000;
  }
  function invMercY(y) {
    return (2 * Math.atan(Math.exp((1 - y / 500) * Math.PI)) - Math.PI / 2) * 180 / Math.PI;
  }
  function renderMap() {
    var el = document.getElementById("ifw-map"); if (!el) return;
    var countryScope = isCountryScope(state);
    var polys = {};
    if (countryScope) {
      var unitsData = (typeof window !== "undefined" && window.IFW_ADMIN1 && window.IFW_ADMIN1[state.scope]) || [];
      unitsData.forEach(function (u) { polys[u.id] = u.rings; });
      // 日本はadmin1未読込でも県中心マーカーで表示できるよう空ポリゴンを許容
    } else {
      polys = (typeof window !== "undefined" && window.IFW_MAP) || {};
    }
    var bgPolys = countryScope ? [] :
      ((typeof window !== "undefined" && window.IFW_MAP_BG) || []);
    ensureTerritory(state);
    var cw = el.clientWidth || 1000, ch = el.clientHeight || 430;
    // 座標系: x=(経度+180)/360*1000。yは模式図=正距円筒、実地図=Webメルカトル
    function proj(lon, lat) {
      var x = (lon + 180) / 360 * 1000;
      var y = realMap ? mercY(lat) : (84 - lat) / 360 * 1000;
      return [Math.round(x * 10) / 10, Math.round(y * 10) / 10];
    }
    function ringPath(ring) {
      return ring.map(function (pt, i) {
        var xy = proj(pt[0], pt[1]);
        return (i === 0 ? "M" : "L") + xy[0] + " " + xy[1];
      }).join("") + "Z";
    }
    // カメラ初期化: 国モードはその国の範囲、世界は治める国中心（縦長）/全体
    if (!mapCam) {
      if (countryScope) {
        var lons = state.countries.map(function (c) { return c.lon; });
        var lats = state.countries.map(function (c) { return c.lat; });
        var cLon = (Math.min.apply(null, lons) + Math.max.apply(null, lons)) / 2;
        var cLat = (Math.min.apply(null, lats) + Math.max.apply(null, lats)) / 2;
        var spanLon = Math.max(4, Math.max.apply(null, lons) - Math.min.apply(null, lons));
        var center = proj(cLon, cLat);
        mapCam = { cx: center[0], cy: center[1], w: clamp(spanLon / 360 * 1000 * 1.25, 60, 1050) };
      } else if (cw < ch * 1.15) {
        var homeRings = polys[state.playerCountry] || [];
        var hx = 0, hy = 0, hn = 0;
        homeRings.forEach(function (ring) { ring.forEach(function (pt) { hx += pt[0]; hy += pt[1]; hn++; }); });
        mapCam = hn ? { cx: proj(hx / hn, hy / hn)[0], cy: proj(hx / hn, hy / hn)[1], w: clamp(430 * cw / ch, 300, 560) }
                    : viewCam("world");
      } else mapCam = viewCam(mapView);
    }
    mapCam.w = clamp(mapCam.w, 28, 1050);
    var vbH = mapCam.w * ch / cw;
    var vbX = mapCam.cx - mapCam.w / 2, vbY = mapCam.cy - vbH / 2;
    var viewBox = vbX.toFixed(1) + " " + vbY.toFixed(1) + " " + mapCam.w.toFixed(1) + " " + vbH.toFixed(1);
    var vals = state.countries.map(function (c) { return mapMetric === "gdp" ? Math.log10(c.gdp + 0.01) : c[mapMetric]; });
    var min = Math.min.apply(null, vals), max = Math.max.apply(null, vals);
    function colorFor(owner) {
      var v = mapMetric === "gdp" ? Math.log10(owner.gdp + 0.01) : owner[mapMetric];
      var t = max > min ? (v - min) / (max - min) : 0.5;
      var alpha = realMap ? 0.55 : 1;
      if (state.settings && state.settings.palette === "cb")
        return "hsla(" + Math.round(220 - t * 190) + ",85%," + Math.round(88 - t * 52) + "%," + alpha + ")";
      return "hsla(" + Math.round(210 - t * 190) + ",70%," + Math.round(82 - t * 34) + "%," + alpha + ")";
    }
    var bgPath = bgPolys.length ? '<path class="ifw-bg-country" d="' + bgPolys.map(ringPath).join("") + '"></path>' : "";
    var centers = {};
    state.countries.forEach(function (c) {
      if (c.lon != null && c.lat != null) centers[c.id] = proj(c.lon, c.lat);
      else {
        var rings = polys[c.id] || [];
        var big = rings.slice().sort(function (a, b) { return b.length - a.length; })[0] || [];
        var sx = 0, sy = 0;
        big.forEach(function (pt) { sx += pt[0]; sy += pt[1]; });
        centers[c.id] = big.length ? proj(sx / big.length, sy / big.length) : [500, 198];
      }
    });
    var markers = "";
    var pc0 = find(state.countries, state.playerCountry);
    var paths = state.countries.map(function (c) {
      var owner = find(state.countries, state.territory[c.id]) || c;
      var rings = polys[c.id] || [];
      var label = c.flag + c.name + (owner.id !== c.id ? "（" + owner.name + "領）" : "") +
        " 経済 " + fmt(c.gdp, 2) + moneyUnit(state) + " / 幸福 " + Math.round(c.happy) + " / 技術 " + Math.round(c.tech);
      var cls = "ifw-country" + (owner.id === state.playerCountry ? " player" : "") + (c.id === state.playerCountry ? " home" : "") +
        (owner.id !== c.id ? " annexed" : "") +
        (selected === "country:" + c.id ? " selected" : "") +
        (pc0 && pc0.allies.indexOf(c.id) >= 0 ? " ally" : "") +
        (pc0 && pc0.rivals.indexOf(c.id) >= 0 ? " rival" : "") +
        ((state.activeDisasters || []).some(function (d) { return d.country === c.id; }) ? " disaster" : "");
      if (!rings.length) {
        var xy0 = centers[c.id];
        markers += '<circle class="' + cls + ' ifw-marker" data-map="' + c.id + '" cx="' + xy0[0] + '" cy="' + xy0[1] +
          '" r="' + Math.max(2.4, mapCam.w * 0.006).toFixed(1) + '" fill="' + colorFor(owner) + '"><title>' + esc(label) + "</title></circle>";
        return "";
      }
      var d = rings.map(ringPath).join("");
      // 小さい区画は丸マーカーを重ねる
      var minLon = 999, maxLon = -999, minLat = 999, maxLat = -999;
      rings.forEach(function (ring) { ring.forEach(function (pt) {
        if (pt[0] < minLon) minLon = pt[0]; if (pt[0] > maxLon) maxLon = pt[0];
        if (pt[1] < minLat) minLat = pt[1]; if (pt[1] > maxLat) maxLat = pt[1];
      }); });
      if (Math.hypot(maxLon - minLon, maxLat - minLat) / 360 * 1000 < mapCam.w * 0.018) {
        var xy = centers[c.id];
        markers += '<circle class="' + cls + ' ifw-marker" data-map="' + c.id + '" cx="' + xy[0] + '" cy="' + xy[1] +
          '" r="' + Math.max(2.2, mapCam.w * 0.005).toFixed(1) + '" fill="' + colorFor(owner) + '"><title>' + esc(label) + "</title></circle>";
      }
      return '<path class="' + cls + '" data-map="' + c.id + '" d="' + d + '" fill="' + colorFor(owner) + '"><title>' + esc(label) + "</title></path>";
    }).join("");
    var overlays = "";
    // 鉄道路線と列車（実地図・模式図共通）
    (state.railways || []).forEach(function (rail) {
      var a = railNode(state, rail.a), b = railNode(state, rail.b);
      if (!a || !b) return;
      var stops = (rail.stops || [rail.a, rail.b]).map(function (id) { return railNode(state, id); }).filter(Boolean);
      if (stops.length < 2) stops = [a, b];
      var pts = stops.map(function (n) { return proj(n.lon, n.lat); });
      var dAttr = pts.map(function (xy, i) { return (i === 0 ? "M" : "L") + xy[0] + " " + xy[1]; }).join("");
      var cls = "ifw-rail-line rail-" + rail.type + (rail.status === "building" ? " building" : "");
      overlays += '<path class="' + cls + '" d="' + dAttr + '" stroke-width="' +
        Math.max(0.7, mapCam.w * 0.0022).toFixed(2) + '"><title>🚆 ' + esc(rail.name) + " " + rail.dist + "km" +
        (rail.status === "building" ? "（建設中）" : " 利用者" + (rail.users || 0) + "万人/年") + "</title></path>";
      stops.forEach(function (n) {
        var xy = proj(n.lon, n.lat);
        overlays += '<circle class="ifw-station" cx="' + xy[0] + '" cy="' + xy[1] +
          '" r="' + Math.max(1.2, mapCam.w * 0.003).toFixed(1) + '"><title>🚉 ' + esc(n.short) + "駅（" + esc(rail.name) + "）</title></circle>";
      });
      if (rail.status === "open") {
        var trainCount = Math.min(3, Math.max(1, Math.round((rail.trains || 6) / 4)));
        for (var ti = 0; ti < trainCount; ti++) {
          var dur = Math.max(6, rail.dist / (rail.type === "maglev" ? 90 : rail.type === "highspeed" ? 55 : 28));
          overlays += '<circle class="ifw-train" r="' + Math.max(1.6, mapCam.w * 0.004).toFixed(1) + '">' +
            '<animateMotion dur="' + dur.toFixed(1) + 's" begin="-' + (dur * ti / trainCount).toFixed(1) +
            's" repeatCount="indefinite" path="' + dAttr + '"/></circle>';
        }
      }
    });
    if (state.settings.lines && pc0 && centers[pc0.id]) {
      pc0.allies.forEach(function (id) { if (centers[id]) overlays += '<line class="ifw-line-ally" x1="' + centers[pc0.id][0] + '" y1="' + centers[pc0.id][1] + '" x2="' + centers[id][0] + '" y2="' + centers[id][1] + '"/>'; });
      pc0.rivals.forEach(function (id) { if (centers[id]) overlays += '<line class="ifw-line-rival" x1="' + centers[pc0.id][0] + '" y1="' + centers[pc0.id][1] + '" x2="' + centers[id][0] + '" y2="' + centers[id][1] + '"/>'; });
    }
    // 市マーカー（国モード）
    if (countryScope) {
      overlays += (state.cities || []).map(function (city) {
        var xy = proj(city.lon, city.lat);
        var r = Math.max(1.4, mapCam.w * 0.0035) * (city.capital ? 1.25 : 0.9);
        return '<circle class="ifw-city-marker' + (selected === "city:" + city.id ? " selected" : "") +
          '" data-city="' + city.id + '" cx="' + xy[0] + '" cy="' + xy[1] + '" r="' + r.toFixed(1) +
          '"><title>🏙️ ' + esc(city.name) + " 人口" + Math.round(city.pop) + "万人</title></circle>";
      }).join("");
    } else if (state.settings.capitals) {
      overlays += state.countries.map(function (c) {
        var xy = CAPITALS[c.id] ? proj(CAPITALS[c.id][0], CAPITALS[c.id][1]) : centers[c.id];
        if (!xy) return "";
        return '<circle class="ifw-capital" cx="' + xy[0] + '" cy="' + xy[1] + '" r="' + Math.max(1.1, mapCam.w * 0.0022).toFixed(1) + '"><title>' + esc(c.name) + ' 首都</title></circle>';
      }).join("");
    }
    if (state.settings.labels) {
      var labelUnits = state.countries.slice().sort(function (a, b) { return b.gdp - a.gdp; })
        .slice(0, mapCam.w < 160 ? 47 : mapCam.w < 420 ? 34 : 18);
      overlays += labelUnits.map(function (c) {
        var xy = centers[c.id]; if (!xy) return "";
        return '<text class="ifw-map-label" x="' + xy[0] + '" y="' + (Number(xy[1]) - 4) +
          '" font-size="' + Math.max(6, mapCam.w * 0.013).toFixed(1) + '">' + esc(c.name) + "</text>";
      }).join("");
    }
    // 実地図タイル（OpenStreetMap）。読み込み失敗しても模式図として使える。
    var tilesHtml = "";
    if (realMap) {
      var lonMin = vbX / 1000 * 360 - 180, lonMax = (vbX + mapCam.w) / 1000 * 360 - 180;
      var latMax = invMercY(vbY), latMin = invMercY(vbY + vbH);
      var zoom = clamp(Math.round(Math.log2(360 / Math.max(1, lonMax - lonMin) * cw / 256)), 2, 12);
      var n = Math.pow(2, zoom);
      function tileX(lon) { return Math.floor((lon + 180) / 360 * n); }
      function tileY(lat) {
        var la = clamp(lat, -85, 85) * Math.PI / 180;
        return Math.floor((1 - Math.log(Math.tan(la) + 1 / Math.cos(la)) / Math.PI) / 2 * n);
      }
      var x0 = tileX(lonMin), x1 = tileX(lonMax), y0 = tileY(latMax), y1 = tileY(latMin);
      var imgs = "";
      for (var tx = x0; tx <= x1; tx++) {
        for (var ty = y0; ty <= y1; ty++) {
          if (ty < 0 || ty >= n) continue;
          var wrappedX = ((tx % n) + n) % n;
          var tLonMin = tx / n * 360 - 180, tLonMax = (tx + 1) / n * 360 - 180;
          var tLatMax = invMercY(ty / n * 1000), tLatMin = invMercY((ty + 1) / n * 1000);
          var p0 = proj(tLonMin, tLatMax), p1 = proj(tLonMax, tLatMin);
          var left = (p0[0] - vbX) / mapCam.w * 100, top = (p0[1] - vbY) / vbH * 100;
          var width = (p1[0] - p0[0]) / mapCam.w * 100, height = (p1[1] - p0[1]) / vbH * 100;
          imgs += '<img class="ifw-tile" alt="" loading="lazy" src="https://tile.openstreetmap.org/' +
            zoom + "/" + wrappedX + "/" + ty + '.png" style="left:' + left.toFixed(2) + "%;top:" +
            top.toFixed(2) + "%;width:" + width.toFixed(2) + "%;height:" + height.toFixed(2) + '%">';
        }
      }
      tilesHtml = '<div class="ifw-tiles">' + imgs +
        '<span class="ifw-osm-attr">© OpenStreetMap contributors</span></div>';
    }
    el.innerHTML = tilesHtml + '<svg viewBox="' + viewBox + '" role="img" aria-label="' +
      (countryScope ? "行政区画地図" : "世界地図") + '（ポリゴン）" preserveAspectRatio="xMidYMid meet">' +
      bgPath + paths + overlays + markers + "</svg>";
    el.querySelectorAll("[data-map]").forEach(function (b) {
      b.addEventListener("click", function () { if (!mapDragged) selectCountry(b.dataset.map); });
    });
    el.querySelectorAll("[data-city]").forEach(function (b) {
      b.addEventListener("click", function () {
        if (mapDragged) return;
        tab = "city"; selected = "city:" + b.dataset.city;
        root.querySelectorAll("[data-tab]").forEach(function (x) { x.classList.toggle("on", x.dataset.tab === tab); });
        renderList(); renderDetail(); renderMap(); openSheet("menu");
      });
    });
    root.querySelectorAll("[data-mapview]").forEach(function (b) { b.classList.toggle("on", b.dataset.mapview === mapView); });
    var metricLabels = { gdp: "GDP", happy: "幸福度", tech: "技術", military: countryScope ? "防災力" : "軍事", stability: "安定度" };
    var legend = document.getElementById("ifw-legend");
    if (legend) legend.innerHTML = "<span>" + metricLabels[mapMetric] + " 低</span><span class='ifw-legend-bar'></span><span>高</span>" +
      "<span class='ifw-legend-note'>👑治める" + unitLabel(state) + "　🚆鉄道路線　" +
      (realMap ? "実地図: © OpenStreetMap contributors" : "緑枠=同盟・連携　赤破線=対立") + "</span>";
    var alertEl = document.getElementById("ifw-map-alert");
    if (alertEl) {
      var alerts = (state.activeDisasters || []).map(function (d) {
        var dc = find(state.countries, d.country);
        return d.icon + " " + esc(d.name) + (dc ? "（" + dc.flag + esc(dc.name) + "）" : "") + " 復興中";
      });
      alertEl.innerHTML = (pc0 ? "👑 " + pc0.flag + " " + esc(pc0.name) : "") +
        (alerts.length ? "<br>" + alerts.join("<br>") : "");
    }
  }
  function renderAvatar() {
    var el = document.getElementById("ifw-avatar-box"); if (!el) return;
    var a = state.avatar;
    el.classList.toggle("ifw-avatar-overlay", !!(a && a.alive && a.pendingChoice));
    if (a && a.alive && a.pendingChoice) {
      var choiceKey = state.year + ":" + a.pendingChoice.title;
      if (renderAvatar._seenChoice !== choiceKey) { renderAvatar._seenChoice = choiceKey; openSheet("menu"); openMenuSection("world"); }
    }
    if (!a) { el.innerHTML = ""; return; }
    var home = find(state.countries, a.country);
    var html = "<div class='ifw-avatar'><h2>🧑 成り代わり: " + esc(a.name) + "（" + a.age + "歳・" + esc(a.job) + "）</h2>" +
      "<p>" + (home ? home.flag + esc(home.name) : "") + "在住 / 資産 <b>" + Math.round(a.wealth).toLocaleString() + "万円</b>" +
      " / 影響力 " + Math.round(a.influence) + " / 幸福度 " + Math.round(a.happy) +
      (a.alive ? "" : " / 🕯️ " + a.endYear + "年に生涯を閉じた") + "</p>";
    if (a.alive && a.pendingChoice) {
      html += "<div class='ifw-avatar-choice'><b>⏸ 人生の岐路: " + esc(a.pendingChoice.title) + "</b><p>" + esc(a.pendingChoice.body) + "</p><div class='ifw-actions'>" +
        a.pendingChoice.choices.map(function (ch, i) { return '<button class="ifw-btn primary" data-avatar-choice="' + i + '">' + esc(ch.label) + "</button>"; }).join("") + "</div></div>";
    }
    html += "<ul class='ifw-news'>" + a.log.slice(-6).reverse().map(function (l) { return "<li>" + esc(l) + "</li>"; }).join("") + "</ul>";
    if (!a.alive) html += "<p class='ifw-note'>市民カードの「この人になる」から別の人生を始められます。</p>";
    el.innerHTML = html + "</div>";
    el.querySelectorAll("[data-avatar-choice]").forEach(function (b) {
      b.addEventListener("click", function () {
        pushUndo("人生の選択前");
        var msg = applyAvatarChoice(state, Number(b.dataset.avatarChoice));
        if (msg) pushChat("system", msg);
        save(); renderDynamic();
      });
    });
  }
  function renderCitizens() {
    var el = document.getElementById("ifw-citizens"); if (!el) return;
    el.innerHTML = "<h2>🧑‍🤝‍🧑 同じ時代を生きる4人</h2><div class='ifw-citizen-grid'>" +
      state.citizens.map(function (cz) {
        var c = find(state.countries, cz.country);
        return "<div class='ifw-citizen'><b>" + esc(cz.name) + "</b>（" + cz.age + "歳・" + esc(cz.job) + "）<br>" +
          "<span>" + (c ? c.flag + esc(c.name) : "") + " / 幸福度 " + Math.round(cz.happy) + "</span><br><small>" + esc(cz.log) + "</small><br>" +
          '<button class="ifw-chip" data-become="' + esc(cz.name) + "|" + cz.country + "|" + cz.age + "|" + esc(cz.job) + "|" + Math.round(cz.happy) + '">🧑 この人になる</button></div>';
      }).join("") + "</div>";
    el.querySelectorAll("[data-become]").forEach(function (b) {
      b.addEventListener("click", function () {
        var parts = b.dataset.become.split("|");
        state.avatar = makeAvatar(state, { name: parts[0], country: parts[1], age: Number(parts[2]), job: parts[3], happy: Number(parts[4]) });
        pushChat("system", parts[0] + "の人生に成り代わりました");
        save(); renderDynamic();
      });
    });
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
        pushUndo("決断前");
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
      (state.autoLog && state.autoLog.length ? "<h3>🤖 神モード自動選択ログ</h3><ul class='ifw-news'>" +
        state.autoLog.slice(-10).reverse().map(function (l) {
          return "<li><b>" + l.year + "年</b> " + esc(l.kind) + "「" + esc(l.title) + "」→ " + esc(l.label) + "</li>";
        }).join("") + "</ul>" : "") +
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
      var pcx = find(state.countries, state.playerCountry);
      el.innerHTML = "<h3>🌐 世界システム</h3><ul class='ifw-news'>" +
        "<li>🌡️ 気温上昇 +" + fmt(state.world.climate,2) + "℃（技術が進むと抑制）</li>" +
        "<li>🚀 宇宙開発 " + Math.round(state.world.space) + "%</li>" +
        "<li>🌐 世界貿易指数 " + Math.round(state.world.tradeVolume) + "</li></ul>" +
        "<h3>🔬 技術ツリー</h3><div class='ifw-theme-chips'>" + TECH_TREE.map(function(t){
          var on = state.world.techUnlocked.indexOf(t.id) >= 0;
          return "<span class='ifw-chip" + (on ? " on" : "") + "'>" + (on ? "✅" : "🔒") + " " + esc(t.name) + "（技術" + t.tech + "）</span>";
        }).join("") + "</div>" +
        (pcx ? "<h3>👥 " + pcx.flag + esc(pcx.name) + "の人口構成</h3>" +
          [["若年",pcx.ageGroups[0]],["生産年齢",pcx.ageGroups[1]],["高齢",pcx.ageGroups[2]]].map(function(r){
            return "<div class='ifw-pyramid'><span>" + r[0] + " " + Math.round(r[1]) + "%</span>" + bar(r[1], 70) + "</div>";
          }).join("") : "") +
        "<h3>🎯 目標</h3><ul class='ifw-news'>" +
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
    if (tab === "region") {
      rows = regionAggregates(state).map(function (r) {
        return '<button class="ifw-row" data-sel="region:' + r.id + '"><span>🧭 ' + esc(r.name) +
          "（" + r.count + unitLabel(state) + '）</span><span class="ifw-row-sub">経済 ' + fmt(r.gdp, 2) +
          moneyUnit(state) + " / 人口 " + popText(state, r.pop) + " / 幸福 " + Math.round(r.happy) +
          " / 技術 " + Math.round(r.tech) + "</span>" + bar(r.gdp, Math.max(1, snapshot(state).worldGdp)) + "</button>";
      }).join("");
    } else if (tab === "city") {
      var cityList = (state.cities || []).filter(function (c) { return !listQuery || c.name.indexOf(listQuery) >= 0; })
        .sort(function (a, b) { return b.pop - a.pop; });
      rows = '<div class="ifw-list-tools"><input id="ifw-country-search" placeholder="市名で検索" value="' + esc(listQuery) + '"></div>' +
        "<div class='ifw-scroll-list'>" + cityList.map(function (city) {
          var pref = find(state.countries, city.pref);
          return '<button class="ifw-row" data-sel="city:' + city.id + '"><span>🏙️ ' + esc(city.name) +
            (city.capital ? "（中心都市）" : "") + '</span><span class="ifw-row-sub">' +
            (pref ? esc(pref.name) + " / " : "") + "人口 " + Math.round(city.pop).toLocaleString() +
            "万人 / 経済 " + fmt(city.gdp, 2) + moneyUnit(state) + " / 幸福 " + Math.round(city.happy) +
            "</span>" + bar(city.pop, 1500) + "</button>";
        }).join("") + "</div>";
    } else if (tab === "railway") {
      var nodes = railNodes(state);
      var nodeOpts = function (sel) {
        return nodes.map(function (n) {
          return '<option value="' + n.id + '"' + (n.id === sel ? " selected" : "") + ">" + esc(n.name) + "</option>";
        }).join("");
      };
      rows = "<div class='ifw-rail-build'><h3>🚆 鉄道を作る</h3>" +
        "<p class='ifw-note'>予算 <b>" + fmt(state.budget || 0, 2) + moneyUnit(state) + "</b>" +
        (isGodMode(state) ? "（神モード中は無料・即時開通）" : "。建設費は距離と種別で決まり、工期のあいだ建設中になります") +
        "。開通すると利用者（需要）に応じて運賃収入が入り、沿線が発展します。</p>" +
        '<div class="ifw-god-row"><select id="ifw-rail-a" aria-label="出発駅">' + nodeOpts(nodes[0] && nodes[0].id) + "</select><span>〜</span>" +
        '<select id="ifw-rail-b" aria-label="到着駅">' + nodeOpts(nodes[1] && nodes[1].id) + "</select></div>" +
        '<div class="ifw-god-row"><select id="ifw-rail-type" aria-label="路線種別">' +
        '<option value="normal">在来線</option><option value="highspeed">高速鉄道</option><option value="maglev">リニア</option></select>' +
        '<input id="ifw-rail-name" maxlength="40" placeholder="路線名（任意）"></div>' +
        '<div class="ifw-god-row"><label>列車数 <input type="number" id="ifw-rail-trains" min="1" max="60" value="6"></label>' +
        '<label>運行間隔（分） <input type="number" id="ifw-rail-headway" min="3" max="120" value="15"></label>' +
        '<label>運賃水準 <input type="number" id="ifw-rail-fare" min="30" max="300" value="100"></label></div>' +
        '<div class="ifw-actions"><button class="ifw-btn primary" id="ifw-rail-build">🚆 この区間に建設する</button></div>' +
        '<p class="ifw-note" id="ifw-rail-estimate"></p></div>' +
        "<h3>路線一覧（" + (state.railways || []).length + "本）</h3>" +
        ((state.railways || []).length ? (state.railways || []).map(function (r) {
          return '<button class="ifw-row" data-sel="railway:' + r.id + '"><span>🚆 ' + esc(r.name) +
            (r.status === "building" ? "（建設中・あと" + r.yearsLeft + "年）" : "") +
            '</span><span class="ifw-row-sub">' + esc(r.aName) + "〜" + esc(r.bName) + " / " + r.dist + "km / " +
            RAIL_TYPES[r.type].label + " / 利用者 " + (r.users || 0).toLocaleString() + "万人/年 / 収支 " +
            fmt(r.net || 0, 3) + moneyUnit(state) + "</span>" + bar(r.users || 0, 20000) + "</button>";
        }).join("") : "<p class='ifw-note'>まだ路線がありません。</p>");
    } else if (tab === "country") {
      var list = state.countries.filter(function (c) { return !listQuery || c.name.indexOf(listQuery) >= 0; })
        .sort(function (a, b) { return (b[listSort] || 0) - (a[listSort] || 0); });
      rows = '<div class="ifw-list-tools"><input id="ifw-country-search" placeholder="名前で検索" value="' + esc(listQuery) + '">' +
        '<select id="ifw-country-sort" aria-label="並び替え">' +
        [["gdp","GDP順"],["pop","人口順"],["happy","幸福度順"],["tech","技術順"],["military","軍事順"]].map(function(o){return '<option value="'+o[0]+'"'+(listSort===o[0]?" selected":"")+'>'+o[1]+'</option>';}).join("") +
        "</select></div><div class='ifw-scroll-list'>" +
        list.map(function (c) {
        var owner = find(state.countries, state.territory[c.id]);
        return '<button class="ifw-row" data-sel="country:' + c.id + '"><span>' + c.flag + " " + esc(c.name) + (c.id === state.playerCountry ? " 👑治める" + unitLabel(state) : "") +
          (owner && owner.id !== c.id ? "（" + esc(owner.name) + "領）" : "") + '</span><span class="ifw-row-sub">経済 ' + fmt(c.gdp, 2) + moneyUnit(state) + " / 人口 " + popText(state, c.pop) + " / 技術 " + Math.round(c.tech) + " / 幸福 " + Math.round(c.happy) + "</span>" + bar(c.gdp, isCountryScope(state) ? 120 : 30) + "</button>";
      }).join("") + "</div>";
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
    var searchEl = document.getElementById("ifw-country-search");
    if (searchEl) {
      searchEl.addEventListener("input", function () {
        listQuery = searchEl.value.trim();
        var pos = searchEl.selectionStart;
        renderList();
        var again = document.getElementById("ifw-country-search");
        if (again) { again.focus(); again.setSelectionRange(pos, pos); }
      });
      var sortEl = document.getElementById("ifw-country-sort");
      if (sortEl) sortEl.addEventListener("change", function (ev) { listSort = ev.target.value; renderList(); });
    }
    el.querySelectorAll("[data-sel]").forEach(function (b) {
      b.addEventListener("click", function () { selected = b.dataset.sel; renderDetail(); });
    });
    var railBuild = document.getElementById("ifw-rail-build");
    if (railBuild) {
      var estimate = function () {
        var a = railNode(state, document.getElementById("ifw-rail-a").value);
        var b = railNode(state, document.getElementById("ifw-rail-b").value);
        var type = document.getElementById("ifw-rail-type").value;
        var est = document.getElementById("ifw-rail-estimate");
        if (!a || !b || a.id === b.id) { est.textContent = "出発駅と到着駅は別の場所を選んでください。"; return; }
        var dist = Math.max(8, haversineKm([a.lon, a.lat], [b.lon, b.lat]));
        var cost = railCost(state, dist, type);
        est.textContent = a.short + "〜" + b.short + " " + dist + "km / 建設費 " + cost + moneyUnit(state) +
          (isGodMode(state) ? "（神モードで無料・即時開通）" : " / 予算 " + fmt(state.budget || 0, 2) + moneyUnit(state));
      };
      ["ifw-rail-a", "ifw-rail-b", "ifw-rail-type"].forEach(function (id) {
        document.getElementById(id).addEventListener("change", estimate);
      });
      estimate();
      railBuild.addEventListener("click", function () {
        pushUndo("鉄道建設前");
        var rail = buildRailway(state,
          document.getElementById("ifw-rail-a").value,
          document.getElementById("ifw-rail-b").value, {
            type: document.getElementById("ifw-rail-type").value,
            name: document.getElementById("ifw-rail-name").value.trim() || undefined,
            trains: Number(document.getElementById("ifw-rail-trains").value),
            headway: Number(document.getElementById("ifw-rail-headway").value),
            fare: Number(document.getElementById("ifw-rail-fare").value),
            god: isGodMode(state)
          });
        if (!rail) {
          undoStack.pop(); markUndo();
          pushChat("system", "建設できませんでした（予算不足か、同じ区間の路線が既にあります）");
          return;
        }
        selected = "railway:" + rail.id;
        pushChat("system", "🚆 「" + rail.name + "」" + (rail.status === "open" ? "が開通しました" : "の建設を始めました"));
        save(); renderDynamic(); renderDetail();
      });
    }
  }

  function actionButtons(type, id) {
    var defs = {
      country: isCountryScope(state)
        ? [["invest-tech", "🔬 技術投資"], ["welfare", "🏥 福祉拡充"], ["military", "🛡️ 防災強化"], ["reform", "🏛️ 改革"],
           ["tourism", "🧳 観光振興"], ["migration", "🏠 移住促進"], ["cooperate", "🤝 他地域と連携"]]
        : [["invest-tech", "🔬 技術投資"], ["welfare", "🏥 福祉拡充"], ["military", "🪖 軍備増強"], ["reform", "🏛️ 改革"], ["ally-jp", "🤝 日本と同盟"], ["war-jp", "⚔️ 日本と開戦"], ["invade", "🗺️ 対立国に侵攻（領土）"]],
      city: [["invest", "🔬 産業・研究投資"], ["welfare", "🏥 子育て・福祉"], ["festival", "🎆 祭り・観光"], ["migration", "🏠 移住促進"]],
      region: [["invest", "🏭 地方へ産業投資"], ["welfare", "🏥 地方の福祉拡充"], ["tourism", "🧳 地方の観光振興"], ["disaster-prep", "🛡️ 地方の防災強化"]],
      company: [["product", "📦 新製品発表"], ["invest", "🔬 研究投資"], ["acquire", "🤝 最小企業を買収"], ["space", "🚀 宇宙事業参入"], ["scandal", "💥 不祥事を起こす"]],
      person: [["speech", "🎤 演説させる"], ["startup", "🏢 起業させる"], ["retire", "🌅 引退させる"], ["scandal", "💥 スキャンダル"]]
    }[type];
    if (!defs) return "";
    return '<div class="ifw-actions">' + defs.map(function (d) {
      return '<button class="ifw-btn" data-action="' + type + ":" + id + ":" + d[0] + '">' + d[1] + "</button>";
    }).join("") + "</div>";
  }
  function compareHtml(c) {
    if (!compareId || compareId === c.id) return compareId === c.id ? "<p class='ifw-note'>別の国を開くと2か国比較が表示されます。</p>" : "";
    var o = find(state.countries, compareId); if (!o) return "";
    function row(label, a, b) { return "<tr><th>" + label + "</th><td>" + esc(String(a)) + "</td><td>" + esc(String(b)) + "</td></tr>"; }
    return "<h3>⚖️ " + c.flag + esc(c.name) + " vs " + o.flag + esc(o.name) + "</h3><table class='ifw-compare'>" +
      row("経済", fmt(c.gdp,2)+moneyUnit(state), fmt(o.gdp,2)+moneyUnit(state)) + row("人口", popText(state,c.pop), popText(state,o.pop)) +
      row("軍事/技術", Math.round(c.military)+"/"+Math.round(c.tech), Math.round(o.military)+"/"+Math.round(o.tech)) +
      row("幸福/安定", Math.round(c.happy)+"/"+Math.round(c.stability), Math.round(o.happy)+"/"+Math.round(o.stability)) +
      row("資源/貿易", Math.round(c.resources)+"/"+Math.round(c.trade), Math.round(o.resources)+"/"+Math.round(o.trade)) + "</table>";
  }
  function renderDetail() {
    var el = document.getElementById("ifw-detail"); if (!el || !selected) return;
    var parts = selected.split(":"), type = parts[0], id = parts[1];
    var html = "";
    if (type === "country") {
      var c = find(state.countries, id); if (!c) { el.innerHTML = ""; return; }
      var names = function (ids) { return ids.map(function (x) { var y = find(state.countries, x); return y ? y.flag + y.name : x; }).join("、") || "なし"; };
      html = "<h3>" + c.flag + " " + esc(c.name) + "</h3><ul class='ifw-detail-list'>" +
        "<li>人口 " + popText(state, c.pop) + "</li><li>" + (isCountryScope(state) ? "経済規模 " : "GDP ") + fmt(c.gdp, 2) + moneyUnit(state) + "</li>" +
        "<li>" + (isCountryScope(state) ? "防災力 " : "軍事 ") + Math.round(c.military) + " / 技術 " + Math.round(c.tech) + "</li>" +
        "<li>幸福度 " + Math.round(c.happy) + " / 安定度 " + Math.round(c.stability) + "</li>" +
        (c.regionName ? "<li>地方: " + esc(c.regionName) + (c.capitalName ? " / 中心都市: " + esc(c.capitalName) : "") + "</li>" : "") +
        "<li>" + (isCountryScope(state) ? "連携: " : "同盟: ") + esc(names(c.allies)) + "</li><li>対立: " + esc(names(c.rivals)) + "</li>" +
        "<li>領土: " + esc(territoryOf(state, c.id).map(function (id) { var x = find(state.countries, id); return x ? x.flag + x.name : id; }).join("、")) + "</li>" +
        "<li>資源 " + Math.round(c.resources) + "（" + esc(c.resourceType) + "）/ 貿易 " + Math.round(c.trade) + " / 気候リスク " + Math.round(c.climateRisk) + "</li>" +
        "<li>言語 " + esc(c.language) + " / 宗教 " + esc(c.religion) + "</li>" +
        "<li>人口構成 若年" + Math.round(c.ageGroups[0]) + "%・生産" + Math.round(c.ageGroups[1]) + "%・高齢" + Math.round(c.ageGroups[2]) + "%</li></ul>" +
        '<div class="ifw-actions"><button class="ifw-btn" id="ifw-compare-set">' + (compareId === c.id ? "⚖️ 比較中（解除）" : "⚖️ 比較に設定") + "</button>" +
        (!isCountryScope(state)
          ? '<button class="ifw-btn primary" id="ifw-drill-down">🗾 ' + esc(c.name) + 'の県・州単位で遊ぶ</button>'
          : '<button class="ifw-btn" id="ifw-drill-up">🌐 世界（50か国）に戻る</button>') +
        "</div>" + compareHtml(c);
    } else if (type === "city") {
      var city = find(state.cities || [], id); if (!city) { el.innerHTML = ""; return; }
      var pref = find(state.countries, city.pref);
      var cityRails = (state.railways || []).filter(function (r) {
        return r.a === city.id || r.b === city.id || (r.stops || []).indexOf(city.id) >= 0;
      });
      html = "<h3>🏙️ " + esc(city.name) + "</h3><ul class='ifw-detail-list'>" +
        "<li>" + (pref ? esc(pref.name) : "") + (city.capital ? " の中心都市" : "") + "</li>" +
        "<li>人口 " + Math.round(city.pop).toLocaleString() + "万人</li>" +
        "<li>経済規模 " + fmt(city.gdp, 2) + moneyUnit(state) + "</li>" +
        "<li>幸福度 " + Math.round(city.happy) + " / 技術 " + Math.round(city.tech) + "</li>" +
        "<li>停車する路線: " + esc(cityRails.map(function (r) { return r.name; }).join("、") || "なし") + "</li></ul>";
    } else if (type === "region") {
      var region = regionAggregates(state).filter(function (r) { return r.id === id; })[0];
      if (!region) { el.innerHTML = ""; return; }
      html = "<h3>🧭 " + esc(region.name) + "</h3><ul class='ifw-detail-list'>" +
        "<li>" + region.count + unitLabel(state) + "の集計</li>" +
        "<li>人口 " + popText(state, region.pop) + "</li>" +
        "<li>経済規模 " + fmt(region.gdp, 2) + moneyUnit(state) + "</li>" +
        "<li>幸福度 " + Math.round(region.happy) + " / 技術 " + Math.round(region.tech) +
        " / 安定度 " + Math.round(region.stability) + "</li>" +
        "<li>含まれる" + unitLabel(state) + ": " + esc(region.units.map(function (u) { return u.name; }).join("、")) + "</li></ul>";
    } else if (type === "railway") {
      var rail = find(state.railways || [], id); if (!rail) { el.innerHTML = ""; return; }
      var demand = railDemand(state, rail);
      var stopNames = (rail.stops || []).map(function (sid) {
        var n = railNode(state, sid); return n ? n.short : sid;
      });
      var nodeOpts2 = railNodes(state).map(function (n) {
        return '<option value="' + n.id + '">' + esc(n.name) + "</option>";
      }).join("");
      html = "<h3>🚆 " + esc(rail.name) + "</h3><ul class='ifw-detail-list'>" +
        "<li>" + esc(rail.aName) + "〜" + esc(rail.bName) + " / " + rail.dist + "km / " + RAIL_TYPES[rail.type].label + "</li>" +
        "<li>状態: " + (rail.status === "building" ? "建設中（あと" + rail.yearsLeft + "年）" : "運行中（" + (rail.openedYear || "-") + "年開通）") + "</li>" +
        "<li>停車駅: " + esc(stopNames.join(" → ")) + "</li>" +
        "<li>列車数 " + rail.trains + "本 / 運行間隔 " + rail.headway + "分 / 運賃水準 " + rail.fare + "</li>" +
        "<li>利用者 " + demand.users.toLocaleString() + "万人/年（通勤・観光などの需要推定）</li>" +
        "<li>運賃収入 " + fmt(demand.revenue, 3) + moneyUnit(state) + " / 維持費 " + fmt(demand.maintenance, 3) +
        moneyUnit(state) + " / 収支 " + fmt(demand.net, 3) + moneyUnit(state) + "</li>" +
        "<li>建設費 " + rail.cost + moneyUnit(state) + "</li></ul>" +
        '<div class="ifw-god-row"><label>列車数 <input type="number" id="ifw-rail-edit-trains" min="1" max="60" value="' + rail.trains + '"></label>' +
        '<label>間隔（分） <input type="number" id="ifw-rail-edit-headway" min="3" max="120" value="' + rail.headway + '"></label>' +
        '<label>運賃 <input type="number" id="ifw-rail-edit-fare" min="30" max="300" value="' + rail.fare + '"></label>' +
        '<button class="ifw-btn" id="ifw-rail-edit-apply">ダイヤ・運賃を反映</button></div>' +
        '<div class="ifw-god-row"><select id="ifw-rail-stop-node" aria-label="追加する駅">' + nodeOpts2 + "</select>" +
        '<button class="ifw-btn" id="ifw-rail-stop-add">🚉 駅を追加</button></div>' +
        '<div class="ifw-god-row"><select id="ifw-rail-extend-node" aria-label="延伸先">' + nodeOpts2 + "</select>" +
        '<button class="ifw-btn" id="ifw-rail-extend">🚆 延伸する</button>' +
        '<button class="ifw-btn" id="ifw-rail-abolish">廃止する</button></div>';
    } else if (type === "company") {
      var co = find(state.companies, id); if (!co) { el.innerHTML = ""; return; }
      var cc = find(state.countries, co.country);
      html = "<h3>🏢 " + esc(co.name) + "</h3><ul class='ifw-detail-list'>" +
        "<li>" + esc(co.sector) + " / " + (cc ? cc.flag + esc(cc.name) : "") + "</li>" +
        "<li>時価総額 " + fmt(co.cap, 2) + "兆ドル</li>" +
        "<li>革新性 " + Math.round(co.innovation) + " / 市場の期待 " + Math.round(co.mood) + "</li>" +
        "<li>ライバル: " + esc((find(state.companies, co.rivalId) || {}).name || "なし") + "</li></ul>";
    } else {
      var p = find(state.people, id); if (!p) { el.innerHTML = ""; return; }
      var pc = find(state.countries, p.country);
      html = "<h3>🧑 " + esc(p.name) + "</h3><ul class='ifw-detail-list'>" +
        "<li>" + esc(p.role) + " / " + (pc ? pc.flag + esc(pc.name) : "") + "</li>" +
        "<li>" + p.age + "歳 / 影響力 " + Math.round(p.influence) + "</li>" +
        "<li>資産 " + fmt(p.wealth, 2) + "億ドル</li>" +
        "<li>後継候補: " + esc(p.successor || "未定") + "</li>" +
        "<li>関係: " + esc((p.relations || []).map(function(r){ var o=find(state.people,r.id); return (o?o.name:r.id)+"（"+r.type+"）"; }).join("、") || "なし") + "</li></ul>";
    }
    el.innerHTML = html + actionButtons(type, id);
    var cmpBtn = document.getElementById("ifw-compare-set");
    if (cmpBtn) cmpBtn.addEventListener("click", function(){ compareId = compareId === id ? null : id; renderDetail(); });
    var drillDown = document.getElementById("ifw-drill-down");
    if (drillDown) drillDown.addEventListener("click", function () {
      if (!confirm(id + " の県・州単位で新しい世界を始めますか？ 今の世界は自動保存されません（分岐保存がおすすめ）。")) return;
      var opts = { mode: state.mode, scope: id, startYear: state.startYear,
        avatar: !!state.avatar, aiChronicle: !!(state.aiChronicle && state.aiChronicle.enabled),
        godMode: isGodMode(state) };
      startWithScope(state.preset, state.title, opts);
    });
    var drillUp = document.getElementById("ifw-drill-up");
    if (drillUp) drillUp.addEventListener("click", function () {
      if (!confirm("世界（50か国）単位で新しい世界を始めますか？")) return;
      startWithScope(state.preset, state.title,
        { mode: state.mode, scope: "world", playerCountry: state.scope, startYear: state.startYear,
          godMode: isGodMode(state) });
    });
    var railEdit = document.getElementById("ifw-rail-edit-apply");
    if (railEdit) railEdit.addEventListener("click", function () {
      var rail = find(state.railways || [], id); if (!rail) return;
      pushUndo("ダイヤ変更前");
      rail.trains = clamp(Math.round(Number(document.getElementById("ifw-rail-edit-trains").value)) || rail.trains, 1, 60);
      rail.headway = clamp(Math.round(Number(document.getElementById("ifw-rail-edit-headway").value)) || rail.headway, 3, 120);
      rail.fare = clamp(Math.round(Number(document.getElementById("ifw-rail-edit-fare").value)) || rail.fare, 30, 300);
      var d = railDemand(state, rail);
      rail.users = d.users; rail.net = Math.round(d.net * 1000) / 1000;
      pushChat("system", "🚆 「" + rail.name + "」のダイヤ・運賃を変更。利用者は年" + d.users.toLocaleString() + "万人見込み");
      save(); renderDynamic(); renderDetail();
    });
    var railStopAdd = document.getElementById("ifw-rail-stop-add");
    if (railStopAdd) railStopAdd.addEventListener("click", function () {
      pushUndo("駅追加前");
      var msg = addRailStop(state, id, document.getElementById("ifw-rail-stop-node").value);
      if (!msg) { undoStack.pop(); markUndo(); pushChat("system", "その駅は既に停車しています"); return; }
      pushChat("system", msg); save(); renderDynamic(); renderDetail();
    });
    var railExtend = document.getElementById("ifw-rail-extend");
    if (railExtend) railExtend.addEventListener("click", function () {
      var rail = find(state.railways || [], id); if (!rail) return;
      pushUndo("延伸前");
      var ext = buildRailway(state, rail.b, document.getElementById("ifw-rail-extend-node").value,
        { type: rail.type, name: rail.name + "延伸線", god: isGodMode(state) });
      if (!ext) { undoStack.pop(); markUndo(); pushChat("system", "延伸できませんでした（予算不足か既存区間）"); return; }
      selected = "railway:" + ext.id;
      pushChat("system", "🚆 「" + ext.name + "」" + (ext.status === "open" ? "が開通" : "の建設開始"));
      save(); renderDynamic(); renderDetail();
    });
    var railAbolish = document.getElementById("ifw-rail-abolish");
    if (railAbolish) railAbolish.addEventListener("click", function () {
      if (!confirm("この路線を廃止しますか？（取り消しもできます）")) return;
      pushUndo("廃止前");
      var msg = abolishRailway(state, id);
      selected = null;
      if (msg) pushChat("system", msg);
      save(); renderDynamic();
      document.getElementById("ifw-detail").innerHTML = "";
    });
    el.querySelectorAll("[data-action]").forEach(function (b) {
      b.addEventListener("click", function () {
        var a = b.dataset.action.split(":");
        if (/war|invade|scandal|acquire/.test(a[2]) && !confirm("大きな変化が起きます。実行しますか？（取り消しもできます）")) return;
        pushUndo("操作前");
        var msg = a[0] === "country" ? countryAction(state, a[1], a[2])
          : a[0] === "company" ? companyAction(state, a[1], a[2])
          : a[0] === "city" ? cityAction(state, a[1], a[2])
          : a[0] === "region" ? regionAction(state, a[1], a[2])
          : personAction(state, a[1], a[2]);
        if (msg) { pushChat("system", msg); save(); renderDynamic(); }
      });
    });
  }

  function pushChat(who, text) {
    chatLog.push({ who: who, text: text });
    if (who !== "user" && sheet !== "chat") { chatUnread += 1; markChatBadge(); }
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
    if (aiBusy) { pushChat("system", "AIが考え中です。少し待ってください"); return; }
    aiBusy = true;
    pushUndo("AI指示前");
    chatHistory.unshift(text); chatHistory = chatHistory.slice(0, 12); renderChatHistory();
    pushChat("user", text);
    pushChat("ai", "⏳ 世界が反応しています……（AI考え中）");
    var pendingIdx = chatLog.length - 1;
    fetch(WORKER_URL + "/instruct", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ instruction: text, state: stateSummary(state) })
    }).then(function (res) {
      return res.json().then(function (data) { return { ok: res.ok, data: data }; });
    }).then(function (r) {
      if (!r.ok || !r.data || r.data.error) throw new Error((r.data && r.data.error) || "ai-unavailable");
      if (!(r.data.railways || []).length) { // AIが鉄道を返し忘れても指示どおり建設する
        var localRail = localParse(state, text).railways;
        if (localRail && localRail.length) r.data.railways = localRail;
      }
      var applied = applyEffects(state, r.data);
      chatLog[pendingIdx] = { who: "ai", text: sanitizeReply(r.data.reply) +
        (applied.length ? "\n［反映: " + applied.join(" / ") + "］" : "") };
      aiBusy = false; speakReply(chatLog[pendingIdx].text);
      save(); renderChat(); renderDynamic();
    }).catch(function () {
      var result = localParse(state, text);
      var applied = applyEffects(state, result);
      chatLog[pendingIdx] = { who: "ai", text: "今日のAI枠は終了か、通信できませんでした。" + result.reply +
        (applied.length ? "\n［反映: " + applied.join(" / ") + "］" : "") };
      aiBusy = false;
      save(); renderChat(); renderDynamic();
    });
  }
  function speakReply(text) {
    if (!state || !state.settings.tts || !window.speechSynthesis) return;
    try { var u = new SpeechSynthesisUtterance(String(text).replace(/［反映:[^］]*］/g, "")); u.lang = "ja-JP"; speechSynthesis.speak(u); } catch (e) {}
  }
  function renderChatHistory() {
    var el = document.getElementById("ifw-chat-history"); if (!el) return;
    el.innerHTML = chatHistory.length ? "<small>履歴（タップで再送）:</small> " + chatHistory.map(function(t){
      return '<button class="ifw-chip" data-resend="' + esc(t) + '">' + esc(t.slice(0, 22)) + "</button>";
    }).join("") : "";
    el.querySelectorAll("[data-resend]").forEach(function(b){ b.addEventListener("click", function(){ sendInstruction(b.dataset.resend); }); });
  }

  // ---------- AI年代記（10年ごと、1プレイ最大6回、既存AI枠内） ----------
  function requestAiChronicle(decadeYear) {
    state.pendingChronicleYear = null;
    if (!state.aiChronicle || !state.aiChronicle.enabled || state.aiChronicle.used >= 6) return;
    state.aiChronicle.used += 1; save();
    pushChat("ai", "🤖 AIが" + (decadeYear - 10) + "年代の年代記を書いています……");
    var pendingIdx = chatLog.length - 1;
    fetch(WORKER_URL + "/chronicle", {
      method: "POST", headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ decade: decadeYear - 10, state: stateSummary(state) })
    }).then(function (res) { return res.json().then(function (d) { return { ok: res.ok, data: d }; }); })
    .then(function (r) {
      if (!r.ok || !r.data || !r.data.text) throw new Error("ai-unavailable");
      var chronicleText = sanitizeReply(r.data.text);
      var entry = state.chronicle.filter(function (ch) { return ch.year === decadeYear; })[0];
      if (entry) { entry.text = chronicleText; entry.ai = true; }
      else state.chronicle.push({ year: decadeYear, text: chronicleText, ai: true });
      chatLog[pendingIdx] = { who: "ai", text: "📜 AI年代記 " + (decadeYear - 10) + "年代:\n" + chronicleText };
      save(); renderChat(); renderDynamic();
    }).catch(function () {
      chatLog[pendingIdx] = { who: "ai", text: "今日のAI枠は終了か、通信できませんでした。年代記は通常版のままです。" };
      renderChat();
    });
  }

  // ---------- 分岐保存・比較（localStorage内） ----------
  function renderBranches() {
    var el = document.getElementById("ifw-branch-box"); if (!el) return;
    if (el.innerHTML) { el.innerHTML = ""; return; }
    var branches = loadBranches();
    el.innerHTML = "<div class='ifw-record'><h2>🌿 世界の分岐</h2>" +
      "<p class='ifw-note'>今の世界を分岐として保存して、別の展開と並べて比較できます（この端末内だけに保存、最大12件）。</p>" +
      "<div class='ifw-form'><input id='ifw-branch-name' maxlength='30' placeholder='分岐名（例: 石油なしの世界）'>" +
      "<button class='ifw-btn primary' id='ifw-branch-save'>今を分岐として保存</button></div>" +
      (branches.length ? "<ul class='ifw-news'>" + branches.map(function (b, i) {
        return "<li><b>" + esc(b.name) + "</b>（" + b.state.year + "年「" + esc(b.state.title) + "」） " +
          '<button class="ifw-chip" data-branch-compare="' + i + '">今と比較</button> ' +
          '<button class="ifw-chip" data-branch-load="' + i + '">この分岐から再開</button> ' +
          '<button class="ifw-chip" data-branch-del="' + i + '">削除</button></li>';
      }).join("") + "</ul>" : "<p class='ifw-note'>まだ分岐がありません。</p>") +
      "<div id='ifw-branch-compare-box'></div></div>";
    document.getElementById("ifw-branch-save").addEventListener("click", function () {
      var name = document.getElementById("ifw-branch-name").value.trim() ||
        (state.title + " " + state.year + "年");
      var list = loadBranches();
      list.unshift({ name: name, savedAt: new Date().toISOString(), state: JSON.parse(JSON.stringify(state)) });
      saveBranches(list);
      pushChat("system", "分岐「" + name + "」を保存しました");
      el.innerHTML = ""; renderBranches();
    });
    el.querySelectorAll("[data-branch-del]").forEach(function (b) {
      b.addEventListener("click", function () {
        if (!confirm("この分岐を削除しますか？")) return;
        var list = loadBranches(); list.splice(Number(b.dataset.branchDel), 1); saveBranches(list);
        el.innerHTML = ""; renderBranches();
      });
    });
    el.querySelectorAll("[data-branch-load]").forEach(function (b) {
      b.addEventListener("click", function () {
        var list = loadBranches();
        var target = list[Number(b.dataset.branchLoad)];
        if (!target) return;
        if (!confirm("分岐「" + target.name + "」から再開しますか？ 今の世界は分岐として自動保存されます。")) return;
        list.unshift({ name: state.title + " " + state.year + "年（自動保存）", savedAt: new Date().toISOString(), state: JSON.parse(JSON.stringify(state)) });
        saveBranches(list);
        loadAdmin1(target.state.scope, function () { startWorld(normalizeState(JSON.parse(JSON.stringify(target.state)))); });
      });
    });
    el.querySelectorAll("[data-branch-compare]").forEach(function (b) {
      b.addEventListener("click", function () {
        var target = loadBranches()[Number(b.dataset.branchCompare)];
        if (!target) return;
        var cmp = compareStates(normalizeState(JSON.parse(JSON.stringify(target.state))), state);
        function row(label, va, vb) { return "<tr><th>" + label + "</th><td>" + esc(String(va)) + "</td><td>" + esc(String(vb)) + "</td></tr>"; }
        document.getElementById("ifw-branch-compare-box").innerHTML =
          "<h3>比較: 分岐「" + esc(target.name) + "」 vs 今の世界</h3><table class='ifw-compare'>" +
          row("年", cmp.a.year + "年", cmp.b.year + "年（差 " + cmp.diff.year + "年）") +
          row("世界GDP", cmp.a.worldGdp + "兆ドル", cmp.b.worldGdp + "兆ドル（差 " + cmp.diff.worldGdp + "）") +
          row("経済1位", cmp.a.topCountry, cmp.b.topCountry) +
          row("最大企業", cmp.a.topCompany, cmp.b.topCompany) +
          row("現実との乖離", cmp.a.divergence, cmp.b.divergence + "（差 " + cmp.diff.divergence + "）") +
          row("世界スコア", cmp.a.score + "（" + cmp.a.rank + "）", cmp.b.score + "（" + cmp.b.rank + "）差 " + cmp.diff.score) +
          row("治める国GDP", cmp.a.playerGdp + "兆ドル", cmp.b.playerGdp + "兆ドル") +
          row("領土数", cmp.a.territories, cmp.b.territories) +
          row("目標達成", cmp.a.goals + "/5", cmp.b.goals + "/5") +
          row("ハイライト数", cmp.a.highlights, cmp.b.highlights + "（差 " + cmp.diff.highlights + "）") +
          "</table>";
      });
    });
  }

  // ---------- 神モードパネル（自動選択＋直接介入。設定でカスタム可能） ----------
  var godSel = { country: "jp", company: null, person: null, relA: "jp", relB: "us",
    land: "tw", owner: "jp", disasterType: "quake", disasterCountry: "jp" };
  function godDo(fn) {
    pushUndo("神の介入前");
    var msg = fn();
    if (!msg) {
      undoStack.pop(); markUndo();
      pushChat("system", "神の力を使えませんでした（神モードOFFか、設定でその項目が無効です）");
      return;
    }
    pushChat("system", msg);
    save(); renderDynamic(); renderGodPanel();
  }
  function renderGodFull() {
    var body = document.getElementById("ifw-god-full"); if (!body || !state) return;
    normalizeState(state);
    var g = state.god;
    if (selected) {
      var sp = selected.split(":");
      if (sp[0] === "country" && find(state.countries, sp[1])) godSel.country = sp[1];
      if (sp[0] === "company" && find(state.companies, sp[1])) godSel.company = sp[1];
      if (sp[0] === "person" && find(state.people, sp[1])) godSel.person = sp[1];
    }
    if (!find(state.companies, godSel.company)) godSel.company = state.companies[0] && state.companies[0].id;
    if (!find(state.people, godSel.person)) godSel.person = state.people[0] && state.people[0].id;
    function countryOpts(sel) {
      return state.countries.map(function (c) {
        return '<option value="' + c.id + '"' + (c.id === sel ? " selected" : "") + ">" + c.flag + " " + esc(c.name) + "</option>";
      }).join("");
    }
    function tog(key, label, desc) {
      return '<button class="ifw-btn' + (g[key] ? " on" : "") + '" data-god-toggle="' + key + '" aria-pressed="' + !!g[key] + '" title="' + esc(desc || "") + '">' +
        label + (g[key] ? " ON" : " OFF") + "</button>";
    }
    function editor(type, id) {
      var list = type === "country" ? state.countries : type === "company" ? state.companies : state.people;
      var target = find(list, id); if (!target) return "";
      return Object.keys(GOD_FIELDS[type]).map(function (field) {
        var spec = GOD_FIELDS[type][field];
        var step = spec[1] <= 1 ? 0.01 : spec[1] <= 60 ? 0.1 : 1;
        var val = Math.round(target[field] * 100) / 100;
        return '<label class="ifw-god-field"><span>' + spec[2] + '</span>' +
          '<input type="range" min="' + spec[0] + '" max="' + spec[1] + '" step="' + step + '" value="' + val + '" data-god-range="' + type + ":" + field + '" aria-label="' + spec[2] + '">' +
          '<input type="number" min="' + spec[0] + '" max="' + spec[1] + '" step="' + step + '" value="' + val + '" data-god-num="' + type + ":" + field + '" aria-label="' + spec[2] + 'の数値"></label>';
      }).join("") +
      '<div class="ifw-actions"><button class="ifw-btn primary" data-god-apply="' + type + '">⚡ ' + esc(target.name) + 'に適用</button></div>';
    }
    var editOff = !g.enabled || !g.editStats;
    var disasterOff = !g.enabled || !g.disasters;
    var timeOff = !g.enabled || !g.timeJump;
    var html =
      "<details class='ifw-god-sec' data-god-sec='edit' open><summary>✏️ 指標編集（国・会社・人物）</summary>" +
      "<fieldset class='ifw-god-fieldset'" + (editOff ? " disabled" : "") + ">" +
      "<h3>🏳️ 国の指標を直接編集</h3>" +
      '<div class="ifw-god-row"><select id="ifw-god-country" aria-label="編集する国">' + countryOpts(godSel.country) + "</select></div>" +
      editor("country", godSel.country) +
      "<h3>🏢 会社の指標・作成・削除</h3>" +
      '<div class="ifw-god-row"><select id="ifw-god-company" aria-label="編集する会社">' +
      state.companies.map(function (co) { return '<option value="' + co.id + '"' + (co.id === godSel.company ? " selected" : "") + ">" + esc(co.name) + "</option>"; }).join("") +
      '</select><button class="ifw-btn" id="ifw-god-company-del">🗑️ この会社を消す</button></div>' +
      editor("company", godSel.company) +
      '<div class="ifw-god-row"><input id="ifw-god-new-company" maxlength="30" placeholder="新会社名">' +
      '<input id="ifw-god-new-company-sector" maxlength="20" placeholder="業種（任意）">' +
      '<button class="ifw-btn" id="ifw-god-company-add">🏢 会社を創造</button></div>' +
      "<h3>🧑 人物の指標・作成・削除</h3>" +
      '<div class="ifw-god-row"><select id="ifw-god-person" aria-label="編集する人物">' +
      state.people.map(function (pp) { return '<option value="' + pp.id + '"' + (pp.id === godSel.person ? " selected" : "") + ">" + esc(pp.name) + "</option>"; }).join("") +
      '</select><button class="ifw-btn" id="ifw-god-person-del">🗑️ この人物を消す</button></div>' +
      editor("person", godSel.person) +
      '<div class="ifw-god-row"><input id="ifw-god-new-person" maxlength="30" placeholder="新人物名">' +
      '<input id="ifw-god-new-person-role" maxlength="30" placeholder="肩書き（任意）">' +
      '<button class="ifw-btn" id="ifw-god-person-add">🧑 人物を送り込む</button></div>' +
      "</fieldset></details>" +
      "<details class='ifw-god-sec' data-god-sec='relation'><summary>🤝 関係・領土</summary>" +
      "<fieldset class='ifw-god-fieldset'" + (editOff ? " disabled" : "") + ">" +
      "<h3>🤝 関係を自由に変更</h3>" +
      '<div class="ifw-god-row"><select id="ifw-god-rel-a" aria-label="国A">' + countryOpts(godSel.relA) + "</select>" +
      '<select id="ifw-god-rel-b" aria-label="国B">' + countryOpts(godSel.relB) + "</select></div>" +
      '<div class="ifw-actions">' +
      [["ally", "🤝 同盟にする"], ["rival", "⚡ 対立させる"], ["war", "⚔️ 開戦させる"], ["peace", "🕊️ 和平にする"]].map(function (o) {
        return '<button class="ifw-btn" data-god-relation="' + o[0] + '">' + o[1] + "</button>";
      }).join("") + "</div>" +
      "<h3>🗺️ 領土の併合・独立</h3>" +
      '<div class="ifw-god-row"><select id="ifw-god-land" aria-label="領土">' + countryOpts(godSel.land) + "</select><span>を</span>" +
      '<select id="ifw-god-owner" aria-label="領有国">' + countryOpts(godSel.owner) + "</select><span>領に</span></div>" +
      '<div class="ifw-actions"><button class="ifw-btn" id="ifw-god-annex">🗺️ 併合する</button>' +
      '<button class="ifw-btn" id="ifw-god-independent">🏳️ 独立させる</button></div>' +
      "</fieldset></details>" +
      "<details class='ifw-god-sec' data-god-sec='world'><summary>🌐 世界全体</summary>" +
      "<fieldset class='ifw-god-fieldset'" + (editOff ? " disabled" : "") + ">" +
      ((state.cities || []).length
        ? "<h3>🏙️ 市の指標編集</h3>" +
          '<div class="ifw-god-row"><select id="ifw-god-city">' +
          state.cities.map(function (city) {
            return '<option value="' + city.id + '"' + (godSel.city === city.id ? " selected" : "") + ">" + esc(city.name) + "</option>";
          }).join("") + "</select></div>" +
          '<div class="ifw-god-row"><label>人口（万人） <input type="number" id="ifw-god-city-pop" min="0" step="1"></label>' +
          '<label>経済 <input type="number" id="ifw-god-city-gdp" min="0" step="0.1"></label>' +
          '<label>幸福 <input type="number" id="ifw-god-city-happy" min="0" max="100" step="1"></label>' +
          '<label>技術 <input type="number" id="ifw-god-city-tech" min="0" max="130" step="1"></label>' +
          '<button class="ifw-btn" id="ifw-god-city-apply">市に反映</button></div>'
        : "") +
      "<h3>🌐 世界全体への神の力</h3>" +
      '<div class="ifw-actions"><button class="ifw-btn" data-god-gdp="1.1">📈 世界GDP +10%</button>' +
      '<button class="ifw-btn" data-god-gdp="0.9">📉 世界GDP -10%</button>' +
      '<button class="ifw-btn" data-god-gdp="1.5">🚀 世界GDP +50%</button>' +
      '<button class="ifw-btn" id="ifw-god-unlock-all">🔬 技術ツリー全解放</button></div>' +
      '<div class="ifw-god-row"><select id="ifw-god-tech" aria-label="解放する技術">' +
      TECH_TREE.map(function (t) {
        var on = state.world.techUnlocked.indexOf(t.id) >= 0;
        return '<option value="' + t.id + '">' + (on ? "✅ " : "🔒 ") + esc(t.name) + "</option>";
      }).join("") + '</select><button class="ifw-btn" id="ifw-god-unlock">🔬 この技術を解放</button></div>' +
      '<label class="ifw-god-field"><span>🌡️ 気温上昇（℃）</span>' +
      '<input type="range" min="0" max="6" step="0.05" value="' + state.world.climate + '" id="ifw-god-climate" aria-label="気温上昇">' +
      '<input type="number" min="0" max="6" step="0.05" value="' + Math.round(state.world.climate * 100) / 100 + '" id="ifw-god-climate-num" aria-label="気温上昇の数値"></label>' +
      '<div class="ifw-actions"><button class="ifw-btn" id="ifw-god-climate-apply">🌡️ 気候を変える</button>' +
      '<button class="ifw-btn" id="ifw-god-climate-reset">🌱 気候をリセット（+1.2℃）</button></div>' +
      '<label class="ifw-god-field"><span>🚀 宇宙開発（%）</span>' +
      '<input type="range" min="0" max="100" step="1" value="' + Math.round(state.world.space) + '" id="ifw-god-space" aria-label="宇宙開発">' +
      '<input type="number" min="0" max="100" step="1" value="' + Math.round(state.world.space) + '" id="ifw-god-space-num" aria-label="宇宙開発の数値"></label>' +
      '<label class="ifw-god-field"><span>🌐 世界貿易指数</span>' +
      '<input type="range" min="0" max="300" step="1" value="' + Math.round(state.world.tradeVolume) + '" id="ifw-god-trade" aria-label="世界貿易指数">' +
      '<input type="number" min="0" max="300" step="1" value="' + Math.round(state.world.tradeVolume) + '" id="ifw-god-trade-num" aria-label="世界貿易指数の数値"></label>' +
      '<div class="ifw-actions"><button class="ifw-btn" id="ifw-god-world-apply">🌐 宇宙・貿易を適用</button></div>' +
      "</fieldset></details>" +
      "<details class='ifw-god-sec' data-god-sec='disaster'><summary>🌋 災害</summary>" +
      "<fieldset class='ifw-god-fieldset'" + (disasterOff ? " disabled" : "") + ">" +
      "<h3>🌋 大イベントを任意発動</h3>" +
      '<div class="ifw-god-row"><select id="ifw-god-disaster-type" aria-label="災害の種類">' +
      DISASTER_TYPES.map(function (t) {
        return '<option value="' + t.id + '"' + (t.id === godSel.disasterType ? " selected" : "") + ">" + t.icon + " " + esc(t.name) + (t.scope === "world" ? "（世界）" : "") + "</option>";
      }).join("") + '</select><select id="ifw-god-disaster-country" aria-label="発生国">' + countryOpts(godSel.disasterCountry) + "</select></div>" +
      '<div class="ifw-actions"><button class="ifw-btn" id="ifw-god-disaster-fire">🌋 発動する</button>' +
      '<button class="ifw-btn" id="ifw-god-disaster-stop">🌱 災害を止めて復興完了</button></div>' +
      "</fieldset></details>" +
      "<details class='ifw-god-sec' data-god-sec='time'><summary>⏳ 時間</summary>" +
      "<fieldset class='ifw-god-fieldset'" + (timeOff ? " disabled" : "") + ">" +
      "<h3>⏳ 時間ジャンプ</h3>" +
      '<div class="ifw-god-row"><input type="number" id="ifw-god-year" min="1800" max="3000" step="1" value="' + state.year + '" aria-label="ジャンプ先の年"><span>年へ</span>' +
      '<button class="ifw-btn" id="ifw-god-jump">⏳ ジャンプ</button>' +
      '<button class="ifw-btn" data-god-jump-delta="10">+10年</button>' +
      '<button class="ifw-btn" data-god-jump-delta="-10">-10年</button>' +
      '<button class="ifw-btn" data-god-jump-delta="50">+50年</button></div>' +
      '<div class="ifw-actions"><button class="ifw-btn" data-god-tickjump="10">⏩ 10年分シミュレーションを進める</button>' +
      '<button class="ifw-btn" data-god-tickjump="50">⏩ 50年分進める</button></div>' +
      "</fieldset></details>" +
      "<details class='ifw-god-sec' data-god-sec='voice'><summary>📣 神の声</summary>" +
      "<h3>📣 神の声</h3>" +
      '<div class="ifw-god-row"><input id="ifw-god-voice" maxlength="120" placeholder="世界に流す言葉（ニュースに出ます）"' + (g.enabled ? "" : " disabled") + ">" +
      '<button class="ifw-btn primary" id="ifw-god-voice-send"' + (g.enabled ? "" : " disabled") + ">📣 流す</button></div>" +
      "</details>" +
      "<p class='ifw-note'>神の介入はすべてニュース・ハイライトに残り、メニューの「取り消し」で戻せます。ランキング登録時は神マークが付きます。AI枠は消費しません。</p>";
    body.innerHTML = html;

    // スライダーと数値入力を同期
    body.querySelectorAll("[data-god-range]").forEach(function (r) {
      r.addEventListener("input", function () {
        var num = body.querySelector('[data-god-num="' + r.dataset.godRange + '"]');
        if (num) num.value = r.value;
      });
    });
    body.querySelectorAll("[data-god-num]").forEach(function (n) {
      n.addEventListener("input", function () {
        var range = body.querySelector('[data-god-range="' + n.dataset.godNum + '"]');
        if (range) range.value = n.value;
      });
    });
    [["ifw-god-climate", "ifw-god-climate-num"], ["ifw-god-space", "ifw-god-space-num"], ["ifw-god-trade", "ifw-god-trade-num"]]
      .forEach(function (pair) {
        var r = document.getElementById(pair[0]), n = document.getElementById(pair[1]);
        if (!r || !n) return;
        r.addEventListener("input", function () { n.value = r.value; });
        n.addEventListener("input", function () { r.value = n.value; });
      });
    function bindSelect(id, key, rerender) {
      var el = document.getElementById(id); if (!el) return;
      el.addEventListener("change", function () { godSel[key] = el.value; if (rerender) renderGodPanel(); });
    }
    bindSelect("ifw-god-country", "country", true);
    bindSelect("ifw-god-company", "company", true);
    bindSelect("ifw-god-person", "person", true);
    bindSelect("ifw-god-rel-a", "relA", false);
    bindSelect("ifw-god-rel-b", "relB", false);
    bindSelect("ifw-god-land", "land", false);
    bindSelect("ifw-god-owner", "owner", false);
    bindSelect("ifw-god-disaster-type", "disasterType", false);
    bindSelect("ifw-god-disaster-country", "disasterCountry", false);

    body.querySelectorAll("[data-god-apply]").forEach(function (b) {
      b.addEventListener("click", function () {
        var type = b.dataset.godApply;
        var id = type === "country" ? godSel.country : type === "company" ? godSel.company : godSel.person;
        var list = type === "country" ? state.countries : type === "company" ? state.companies : state.people;
        var target = find(list, id); if (!target) return;
        var changes = [];
        body.querySelectorAll('[data-god-num^="' + type + ':"]').forEach(function (n) {
          var field = n.dataset.godNum.split(":")[1];
          if (Math.abs(Number(n.value) - target[field]) > 1e-9) changes.push([field, Number(n.value)]);
        });
        if (!changes.length) { pushChat("system", "変更がありません。スライダーか数値を動かしてから適用してください"); return; }
        godDo(function () {
          var msgs = changes.map(function (ch) { return godEdit(state, type, id, ch[0], ch[1]); }).filter(Boolean);
          return msgs.length ? msgs.join("\n") : null;
        });
      });
    });
    var companyAdd = document.getElementById("ifw-god-company-add");
    if (companyAdd) companyAdd.addEventListener("click", function () {
      var name = document.getElementById("ifw-god-new-company").value.trim();
      var sector = document.getElementById("ifw-god-new-company-sector").value.trim();
      if (!name) { pushChat("system", "新会社名を入れてください"); return; }
      godDo(function () {
        var co = godAddCompany(state, { name: name, sector: sector, country: godSel.country });
        if (co) godSel.company = co.id;
        return co ? "⚡ 神の介入: 新会社「" + co.name + "」を創造した" : null;
      });
    });
    var companyDel = document.getElementById("ifw-god-company-del");
    if (companyDel) companyDel.addEventListener("click", function () {
      if (!confirm("この会社を世界から消しますか？（取り消しもできます）")) return;
      godDo(function () { return godRemoveCompany(state, godSel.company); });
    });
    var personAdd = document.getElementById("ifw-god-person-add");
    if (personAdd) personAdd.addEventListener("click", function () {
      var name = document.getElementById("ifw-god-new-person").value.trim();
      var role = document.getElementById("ifw-god-new-person-role").value.trim();
      if (!name) { pushChat("system", "新人物名を入れてください"); return; }
      godDo(function () {
        var pp = godAddPerson(state, { name: name, role: role, country: godSel.country });
        if (pp) godSel.person = pp.id;
        return pp ? "⚡ 神の介入: 新人物「" + pp.name + "」を世界に送り込んだ" : null;
      });
    });
    var personDel = document.getElementById("ifw-god-person-del");
    if (personDel) personDel.addEventListener("click", function () {
      if (!confirm("この人物を世界から消しますか？（取り消しもできます）")) return;
      godDo(function () { return godRemovePerson(state, godSel.person); });
    });
    body.querySelectorAll("[data-god-relation]").forEach(function (b) {
      b.addEventListener("click", function () {
        godDo(function () { return godRelation(state, godSel.relA, godSel.relB, b.dataset.godRelation); });
      });
    });
    var annex = document.getElementById("ifw-god-annex");
    if (annex) annex.addEventListener("click", function () {
      godDo(function () { return godTerritory(state, godSel.land, godSel.owner); });
    });
    var independent = document.getElementById("ifw-god-independent");
    if (independent) independent.addEventListener("click", function () {
      godDo(function () { return godTerritory(state, godSel.land, godSel.land); });
    });
    body.querySelectorAll("[data-god-gdp]").forEach(function (b) {
      b.addEventListener("click", function () {
        godDo(function () { return godWorld(state, "gdp-scale", Number(b.dataset.godGdp)); });
      });
    });
    var unlockAll = document.getElementById("ifw-god-unlock-all");
    if (unlockAll) unlockAll.addEventListener("click", function () {
      godDo(function () { return godWorld(state, "unlock-tech", "all"); });
    });
    var unlock = document.getElementById("ifw-god-unlock");
    if (unlock) unlock.addEventListener("click", function () {
      var techId = document.getElementById("ifw-god-tech").value;
      godDo(function () { return godWorld(state, "unlock-tech", techId); });
    });
    var climateApply = document.getElementById("ifw-god-climate-apply");
    if (climateApply) climateApply.addEventListener("click", function () {
      var v = Number(document.getElementById("ifw-god-climate-num").value);
      godDo(function () { return godWorld(state, "climate", v); });
    });
    var climateReset = document.getElementById("ifw-god-climate-reset");
    if (climateReset) climateReset.addEventListener("click", function () {
      godDo(function () { return godWorld(state, "climate", 1.2); });
    });
    var worldApply = document.getElementById("ifw-god-world-apply");
    if (worldApply) worldApply.addEventListener("click", function () {
      var space = Number(document.getElementById("ifw-god-space-num").value);
      var trade = Number(document.getElementById("ifw-god-trade-num").value);
      godDo(function () {
        var msgs = [godWorld(state, "space", space), godWorld(state, "trade", trade)].filter(Boolean);
        return msgs.length ? msgs.join("\n") : null;
      });
    });
    var disasterFire = document.getElementById("ifw-god-disaster-fire");
    if (disasterFire) disasterFire.addEventListener("click", function () {
      godDo(function () { return godDisaster(state, godSel.disasterType, godSel.disasterCountry); });
    });
    var disasterStop = document.getElementById("ifw-god-disaster-stop");
    if (disasterStop) disasterStop.addEventListener("click", function () {
      godDo(function () { return godStopDisasters(state); });
    });
    var jump = document.getElementById("ifw-god-jump");
    if (jump) jump.addEventListener("click", function () {
      var year = Number(document.getElementById("ifw-god-year").value);
      godDo(function () { return godWorld(state, "jump-year", year); });
    });
    body.querySelectorAll("[data-god-jump-delta]").forEach(function (b) {
      b.addEventListener("click", function () {
        var year = state.year + Number(b.dataset.godJumpDelta);
        godDo(function () { return godWorld(state, "jump-year", year); });
      });
    });
    body.querySelectorAll("[data-god-tickjump]").forEach(function (b) {
      b.addEventListener("click", function () { godJumpYears(Number(b.dataset.godTickjump)); });
    });
    var godCitySel = document.getElementById("ifw-god-city");
    if (godCitySel) {
      var fillCity = function () {
        var city = find(state.cities || [], godCitySel.value); if (!city) return;
        godSel.city = city.id;
        document.getElementById("ifw-god-city-pop").value = Math.round(city.pop);
        document.getElementById("ifw-god-city-gdp").value = Math.round(city.gdp * 100) / 100;
        document.getElementById("ifw-god-city-happy").value = Math.round(city.happy);
        document.getElementById("ifw-god-city-tech").value = Math.round(city.tech);
      };
      godCitySel.addEventListener("change", fillCity); fillCity();
      document.getElementById("ifw-god-city-apply").addEventListener("click", function () {
        var city = find(state.cities || [], godCitySel.value); if (!city) return;
        pushUndo("神モード市編集前");
        city.pop = Math.max(0, Number(document.getElementById("ifw-god-city-pop").value) || city.pop);
        city.gdp = Math.max(0, Number(document.getElementById("ifw-god-city-gdp").value) || city.gdp);
        city.happy = clamp(Number(document.getElementById("ifw-god-city-happy").value) || city.happy, 0, 100);
        city.tech = clamp(Number(document.getElementById("ifw-god-city-tech").value) || city.tech, 0, 130);
        godLog(state, city.name + "市の指標を書き換えた");
        pushChat("system", "⚡ 神の介入: " + city.name + "市の指標を書き換えた");
        save(); renderDynamic();
      });
    }
    var voiceSend = document.getElementById("ifw-god-voice-send");
    if (voiceSend) voiceSend.addEventListener("click", function () {
      var text = document.getElementById("ifw-god-voice").value.trim();
      if (!text) return;
      godDo(function () { return godVoice(state, text); });
    });
  }

  // ---------- ランキング・みんなのIF ----------
  function renderRanking() {
    var el = document.getElementById("ifw-ranking-box"); if (!el) return;
    if (el.innerHTML) { el.innerHTML = ""; return; }
    var ws = worldScore(state);
    el.innerHTML = "<div class='ifw-record'><h2>🏆 ランキング・みんなのIF</h2>" +
      "<div id='ifw-everyone-menu-box'><p class='ifw-note'>みんなのIFを読み込み中……</p></div>" +
      "<h3>🏆 世界スコアランキング</h3><div id='ifw-rank-list'><p class='ifw-note'>読み込み中……</p></div>" +
      "<h3>この世界を登録する</h3>" +
      "<p>今の世界「" + esc(state.title) + "」: スコア <b>" + ws.score + "（ランク" + ws.rank + "）</b> / 乖離 " + ws.divergence +
      " / " + (state.year - state.startYear) + "年進めた世界</p>" +
      "<div class='ifw-form'><input id='ifw-rank-name' maxlength='12' placeholder='ニックネーム（12文字まで、任意）'>" +
      "<button class='ifw-btn primary' id='ifw-rank-submit'>スコアを登録</button></div>" +
      "<label class='ifw-share-check'><input type='checkbox' id='ifw-rank-share' checked> 世界名「" + esc(state.title) +
      "」もみんなに共有する（最近の世界・ランキングに表示）</label>" +
      (state.god && (state.god.enabled || state.god.used) ? "<p class='ifw-note'>⚡ この世界は神モードを使っているため、ランキングに神マークが付きます。</p>" : "") +
      "<p class='ifw-note'>登録されるのはニックネーム・スコア・年数と、共有を選んだ場合だけ世界名です。" +
      "チャット指示文そのものは保存されず、テーマだけ匿名で集計されます。個人情報は送りません。</p></div>";
    function loadList() {
      fetch(WORKER_URL + "/ranking").then(function (r) { return r.json(); }).then(function (data) {
        var everyone = document.getElementById("ifw-everyone-menu-box");
        if (everyone) {
          everyone.innerHTML = everyoneHtml(data, false);
          everyone.querySelectorAll("[data-theme-pick]").forEach(function (b) {
            b.addEventListener("click", function () {
              openSheet("chat");
              var input = document.getElementById("ifw-input");
              if (input) input.value = THEME_EXAMPLES[b.dataset.themePick] || b.dataset.themePick;
            });
          });
          everyone.querySelectorAll("[data-recent-pick]").forEach(function (b) {
            b.addEventListener("click", function () {
              openSheet("chat");
              var input = document.getElementById("ifw-input");
              if (input) input.value = b.dataset.recentPick;
            });
          });
        }
        var box = document.getElementById("ifw-rank-list"); if (!box) return;
        var rows = (data && data.ranking) || [];
        box.innerHTML = rows.length ? "<ol class='ifw-ranking-list'>" + rows.map(function (r) {
          return "<li><b>" + esc(r.name || "名無し") + "</b>" + (r.god ? " ⚡神モード" : "") + " スコア " + r.score + "（" + esc(r.rank || "-") + "）" +
            "<br><small>" + (r.title ? "「" + esc(r.title) + "」" : "（世界名は非公開）") +
            r.years + "年 / 乖離 " + r.divergence + "</small></li>";
        }).join("") + "</ol>" : "<p class='ifw-note'>まだ登録がありません。最初の1人になろう。</p>";
      }).catch(function () {
        var box = document.getElementById("ifw-rank-list");
        if (box) box.innerHTML = "<p class='ifw-note'>ランキングを読み込めませんでした。</p>";
        var everyone = document.getElementById("ifw-everyone-menu-box");
        if (everyone) everyone.innerHTML = "<p class='ifw-note'>みんなのIFを読み込めませんでした。</p>";
      });
    }
    loadList();
    document.getElementById("ifw-rank-submit").addEventListener("click", function () {
      var name = document.getElementById("ifw-rank-name").value.trim().slice(0, 12) || "名無し";
      var shareTitle = document.getElementById("ifw-rank-share").checked;
      var btn = document.getElementById("ifw-rank-submit");
      btn.disabled = true; btn.textContent = "登録中……";
      fetch(WORKER_URL + "/ranking", {
        method: "POST", headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ name: name, score: ws.score, rank: ws.rank,
          share: shareTitle, title: shareTitle ? state.title : "",
          years: state.year - state.startYear, divergence: ws.divergence,
          god: !!(state.god && (state.god.enabled || state.god.used)) })
      }).then(function (r) { return r.json().then(function (d) { return { ok: r.ok, data: d }; }); })
      .then(function (r) {
        btn.disabled = false; btn.textContent = "スコアを登録";
        if (!r.ok) { pushChat("system", "ランキング登録に失敗しました（今日の上限か、値が不正です）"); return; }
        pushChat("system", "ランキングに登録しました" + (r.data && r.data.position ? "（現在" + r.data.position + "位）" : ""));
        loadList();
      }).catch(function () {
        btn.disabled = false; btn.textContent = "スコアを登録";
        pushChat("system", "ランキング登録に失敗しました");
      });
    });
  }

  function share() {
    var snap = snapshot(state);
    var ws = worldScore(state);
    var lines = ["🌐 IF世界「" + state.title + "」" + state.year + "年",
      (isCountryScope(state) ? "経済規模 " : "世界GDP ") + fmt(snap.worldGdp) + moneyUnit(state) +
      " / 経済1位 " + snap.topCountry + " / 最大企業 " + snap.topCompany + " / 🚆路線" + (state.railways || []).length + "本",
      "現実との乖離 " + ws.divergence + " / 世界スコア " + ws.score + "（ランク" + ws.rank + "）" + (state.god && (state.god.enabled || state.god.used) ? " ⚡神モード" : "")];
    state.highlights.slice(-3).forEach(function (h) { lines.push("・" + h); });
    lines.push("https://blayce.f5.si/ja/game-lab/if-world/");
    lines.push("#IF世界シミュレーター #Blayce");
    var text = lines.join("\n");
    window.open("https://twitter.com/intent/tweet?text=" + encodeURIComponent(text), "_blank", "noopener");
  }

  document.addEventListener("keydown", function (ev) {
    if (!state) return;
    var tag = (ev.target && ev.target.tagName) || "";
    if ((ev.ctrlKey || ev.metaKey) && ev.key.toLowerCase() === "z") { ev.preventDefault(); doUndo(); return; }
    if (tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT") return;
    if (ev.code === "Space") { ev.preventDefault(); speed = speed === 0 ? 1 : 0; startTimer(); markSpeed(); }
    else if (ev.key === "ArrowRight") { ev.preventDefault(); stepYears(ev.shiftKey ? 10 : 1); }
    else if (ev.key.toLowerCase() === "c") openSheet(sheet === "chat" ? null : "chat");
    else if (ev.key.toLowerCase() === "m") openSheet(sheet === "menu" ? null : "menu");
    else if (ev.key.toLowerCase() === "g") toggleGodMode();
    else if (ev.key === "Escape") openSheet(null);
  });
  (function boot() {
    try {
      var m = location.search.match(/[?&]world=([A-Za-z0-9_-]+)/);
      if (m) {
        var sharedState = decodeStateUrl(m[1]);
        loadAdmin1(sharedState && sharedState.scope, function () {
          startWorld(sharedState); pushChat("system", "共有URLから世界を読み込みました");
        });
        return;
      }
    } catch (e) {}
    renderStart();
  })();
})();
