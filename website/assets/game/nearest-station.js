/* 最寄駅当てゲーム — Blayceゲーム研究所
   駅データ: station_database (CC BY 4.0) を加工。海岸線: Natural Earth (public domain)。
   推理も学習もすべて端末内。外部送信なし。 */
(function () {
  "use strict";
  var root = document.getElementById("ns-game");
  if (!root) return;
  var dataUrl = root.getAttribute("data-stations");
  var LEARN_KEY = "blayce-nearest-station-learn-v1";

  // ---------- 学習データ（端末内のみ） ----------
  function loadLearn() {
    try {
      var raw = localStorage.getItem(LEARN_KEY);
      if (raw) return JSON.parse(raw);
    } catch (e) { /* ignore */ }
    return { games: 0, hits: 0, correct: {}, qcal: {}, catBias: {} };
  }
  function saveLearn() {
    try { localStorage.setItem(LEARN_KEY, JSON.stringify(learn)); } catch (e) { /* ignore */ }
  }
  var learn = loadLearn();

  // ---------- 地理ヘルパー ----------
  function km(lat1, lng1, lat2, lng2) {
    var la1 = lat1 * Math.PI / 180, la2 = lat2 * Math.PI / 180;
    var dla = la2 - la1, dlo = (lng2 - lng1) * Math.PI / 180;
    var h = Math.sin(dla / 2) * Math.sin(dla / 2) +
      Math.cos(la1) * Math.cos(la2) * Math.sin(dlo / 2) * Math.sin(dlo / 2);
    return 12742 * Math.asin(Math.sqrt(h));
  }
  function sig(x) { return 1 / (1 + Math.exp(-x)); }
  function clampP(p) { return Math.max(0.02, Math.min(0.98, p)); }

  var TERMINALS = [
    ["東京", 35.681, 139.767], ["新宿", 35.690, 139.700], ["池袋", 35.729, 139.711],
    ["横浜", 35.466, 139.622], ["名古屋", 35.171, 136.881], ["大阪", 34.702, 135.496],
    ["京都", 34.985, 135.758], ["神戸", 34.680, 135.178], ["札幌", 43.068, 141.351],
    ["仙台", 38.260, 140.882], ["広島", 34.397, 132.475], ["博多", 33.590, 130.421],
    ["福岡", 33.590, 130.421], ["金沢", 36.578, 136.648], ["岡山", 34.666, 133.918],
    ["新潟", 37.912, 139.062], ["静岡", 34.972, 138.389], ["千葉", 35.613, 140.113],
    ["大宮", 35.906, 139.624], ["立川", 35.698, 139.414], ["町田", 35.543, 139.446],
    ["川崎", 35.531, 139.697], ["船橋", 35.702, 139.985], ["柏", 35.862, 139.971],
    ["宇都宮", 36.559, 139.898], ["高崎", 36.322, 139.013], ["長野", 36.644, 138.188],
    ["松本", 36.231, 137.964], ["岐阜", 35.409, 136.756], ["奈良", 34.685, 135.819],
    ["姫路", 34.827, 134.691], ["高松", 34.350, 134.047], ["松山", 33.840, 132.750],
    ["熊本", 32.790, 130.689], ["鹿児島", 31.589, 130.541], ["那覇", 26.206, 127.679]
  ];
  var AIRPORTS = [
    ["羽田空港", 35.549, 139.780], ["成田空港", 35.772, 140.392],
    ["関西空港", 34.435, 135.244], ["中部空港", 34.858, 136.805],
    ["新千歳空港", 42.775, 141.692], ["福岡空港", 33.586, 130.451],
    ["伊丹空港", 34.785, 135.438], ["仙台空港", 38.140, 140.917],
    ["那覇空港", 26.196, 127.646], ["広島空港", 34.436, 132.919]
  ];
  var LANDMARKS = [
    ["東京タワー", 35.659, 139.745], ["スカイツリー", 35.710, 139.811],
    ["富士山", 35.361, 138.728], ["大阪城", 34.687, 135.526],
    ["京都タワー", 34.987, 135.759], ["札幌の時計台", 43.062, 141.354],
    ["五稜郭", 41.797, 140.757], ["原爆ドーム", 34.395, 132.454],
    ["首里城", 26.217, 127.719], ["松島", 38.372, 141.062],
    ["日光東照宮", 36.758, 139.599], ["鎌倉の大仏", 35.317, 139.536],
    ["横浜中華街", 35.443, 139.645], ["名古屋城", 35.185, 136.900],
    ["兼六園", 36.562, 136.662], ["琵琶湖", 35.250, 136.100],
    ["姫路城", 34.839, 134.694], ["出雲大社", 35.402, 132.686],
    ["道後温泉", 33.852, 132.786], ["阿蘇山", 32.884, 131.104],
    ["桜島", 31.593, 130.657], ["諏訪湖", 36.050, 138.083],
    ["霞ヶ浦", 36.050, 140.400], ["猪苗代湖", 37.450, 140.100],
    ["田沢湖", 39.720, 140.660], ["洞爺湖", 42.600, 140.850],
    ["摩周湖", 43.570, 144.540], ["十和田湖", 40.460, 140.880],
    ["浜名湖", 34.750, 137.580], ["伊勢神宮", 34.455, 136.725],
    ["高野山", 34.213, 135.585], ["吉野山", 34.370, 135.860],
    ["白川郷", 36.257, 136.906], ["上高地", 36.250, 137.630],
    ["草津温泉", 36.623, 138.597], ["熱海温泉", 35.096, 139.071],
    ["箱根湯本", 35.233, 139.106], ["江の島", 35.300, 139.480],
    ["南町田グランベリーパーク", 35.512, 139.470],
    ["ららぽーとTOKYO-BAY", 35.686, 139.989],
    ["海遊館", 34.654, 135.429], ["ユニバーサル・スタジオ・ジャパン", 34.665, 135.432],
    ["東京ディズニーリゾート", 35.632, 139.880]
  ];

  // flags: 1 JR / 2 新幹線 / 4 地下鉄 / 8 大手私鉄 / 16 モノレール等 / 32 路面電車 / 64 ローカル・第三セクター
  var G = []; // groups
  function feat(g) {
    if (g.f) return g.f;
    var urban = Math.min(1, (g.d3 / 60) * 0.7 + (g.lines / 6) * 0.3);
    var rural = Math.max(0, 1 - g.d3 / 12);
    var term = 999, air = 999, i;
    for (i = 0; i < TERMINALS.length; i++)
      term = Math.min(term, km(g.lat, g.lng, TERMINALS[i][1], TERMINALS[i][2]));
    for (i = 0; i < AIRPORTS.length; i++)
      air = Math.min(air, km(g.lat, g.lng, AIRPORTS[i][1], AIRPORTS[i][2]));
    g.f = {
      urban: urban, rural: rural, termKm: term, airKm: air,
      coast: g.coast, snow: sig((g.lat - 37.5) * 0.9 + (g.pref === 1 ? 2 : 0) +
        ([15, 16, 17, 18].indexOf(g.pref) >= 0 ? 1.2 : 0) - 1),
      jr: !!(g.flags & 1), shin: !!(g.flags & 2), sub: !!(g.flags & 4),
      priv: !!(g.flags & 8), mono: !!(g.flags & 16), tram: !!(g.flags & 32),
      local: !!(g.flags & 64)
    };
    return g.f;
  }

  // ---------- 質問プール（はい/いいえ、間接的な手がかりのみ） ----------
  function Q(id, cat, text, fn, rel) {
    return { id: id, cat: cat, text: text, p: function (g) { return clampP(fn(g, feat(g))); }, rel: rel || 1 };
  }
  var QUESTIONS = [
    Q("sea-smell", "風景", "駅のまわりで、海の匂いがする？", function (g, f) { return sig((3 - f.coast) * 0.9); }),
    Q("sea-view", "風景", "ホームや駅前から、海が見える？", function (g, f) { return sig((1.2 - f.coast) * 1.6) * 0.85; }),
    Q("mountain", "風景", "ホームから山並みが見える？", function (g, f) { return sig((f.coast - 12) * 0.12) * (0.35 + 0.55 * f.rural); }, 0.7),
    Q("snow", "風景", "冬は雪が積もる地域？", function (g, f) { return f.snow; }),
    Q("quiet", "暮らし", "駅前は静かで、のんびりした雰囲気？", function (g, f) { return 0.15 + 0.75 * f.rural; }, 0.7),
    Q("shopping", "暮らし", "改札を出ると商店街やお店が並んでる？", function (g, f) { return 0.1 + 0.8 * f.urban; }, 0.8),
    Q("conveni", "暮らし", "駅前にコンビニが2軒以上ある？", function (g, f) { return sig((g.d1 - 4) * 0.7); }, 0.8),
    Q("crowd", "暮らし", "朝の電車は座れないくらい混む？", function (g, f) { return 0.05 + 0.9 * f.urban; }, 0.8),
    Q("bicycle", "暮らし", "駅前に大きな駐輪場がある？", function (g, f) { return 0.2 + 0.6 * Math.min(1, g.d3 / 30); }, 0.6),
    Q("bus", "暮らし", "駅前からバスがたくさん出てる？", function (g, f) { return sig((g.lines + g.d3 / 10 - 2.5) * 0.9); }, 0.7),
    Q("transfer", "移動", "別の路線に乗り換えできる駅？", function (g) { return g.lines >= 2 ? 0.93 : 0.06; }, 1.2),
    Q("transfer3", "移動", "乗り換えできる路線が3本以上ある？", function (g) { return g.lines >= 3 ? 0.9 : 0.04; }, 1.2),
    Q("jr", "移動", "JRの電車が停まる？", function (g, f) { return f.jr ? 0.95 : 0.04; }, 1.3),
    Q("subway", "移動", "地下鉄が通ってる？", function (g, f) { return f.sub ? 0.93 : 0.05; }, 1.3),
    Q("private-only", "移動", "私鉄だけの駅？（JRも地下鉄もない）", function (g, f) {
      return (!f.jr && !f.sub && (f.priv || f.local)) ? 0.9 : 0.05; }, 1.2),
    Q("shinkansen", "移動", "新幹線が停まる駅？", function (g, f) { return f.shin ? 0.96 : 0.02; }, 1.4),
    Q("mono", "移動", "モノレールや新交通システムが停まる？", function (g, f) { return f.mono ? 0.92 : 0.02; }, 1.3),
    Q("tram", "移動", "路面電車の停留場？", function (g, f) { return f.tram ? 0.9 : 0.02; }, 1.3),
    Q("terminal30", "移動", "大きなターミナル駅まで30分以内で行ける？", function (g, f) { return sig((18 - f.termKm) * 0.25); }),
    Q("terminal10", "移動", "大きなターミナル駅まで10分以内？", function (g, f) { return sig((6 - f.termKm) * 0.6); }),
    Q("airport60", "移動", "空港まで電車で1時間以内？", function (g, f) { return sig((45 - f.airKm) * 0.08); }),
    Q("rapid", "電車", "快速や急行が停まる？", function (g, f) { return sig((g.lines * 1.2 + f.urban * 3 - 2.2)); }, 0.8),
    Q("frequent", "電車", "電車は10分に1本以上来る？", function (g, f) { return sig((f.urban - 0.35) * 6); }, 0.9),
    Q("oneman", "電車", "ワンマン運転の電車が来る？", function (g, f) { return 0.03 + 0.85 * f.rural * (f.jr || f.local ? 1 : 0.4); }, 0.9),
    Q("boxseat", "電車", "ボックス席の車両が来ることがある？", function (g, f) { return 0.05 + 0.7 * f.rural; }, 0.7),
    Q("toilet", "電車", "車両にトイレが付いてる？", function (g, f) { return 0.1 + 0.75 * f.rural; }, 0.7),
    Q("button", "電車", "ドアは押しボタンで開ける？", function (g, f) { return 0.02 + 0.8 * f.rural * f.snow * 1.4; }, 0.8),
    Q("diesel", "電車", "ディーゼル車の音や匂いがする？", function (g, f) { return 0.02 + 0.75 * f.rural * (f.jr ? 1 : 0.3); }, 0.8),
    Q("melody", "感覚", "発車メロディが流れる？", function (g, f) { return 0.1 + 0.8 * Math.max(f.urban, f.priv ? 0.7 : 0); }, 0.7),
    Q("kiosk", "設備", "ホームや改札の近くに売店・キオスクがある？", function (g, f) { return sig((g.lines + f.urban * 4 - 2.4) * 1.1); }, 0.8),
    Q("koban", "設備", "駅前に交番がある？", function (g, f) { return 0.1 + 0.75 * f.urban; }, 0.7),
    Q("underground", "設備", "駅は地下にある？", function (g, f) { return f.sub ? 0.88 : 0.04; }, 1.2),
    Q("elevated", "設備", "駅は高架の上にある？", function (g, f) {
      return f.sub ? 0.08 : 0.15 + 0.55 * f.urban; }, 0.8),
    Q("station-building", "設備", "駅ビルや大きな商業施設がくっついてる？", function (g, f) {
      return sig((g.lines + f.urban * 5 - 4.5) * 1.2); }, 0.8),
    Q("rotary", "設備", "駅前にロータリーとタクシー乗り場がある？", function (g, f) {
      return 0.15 + 0.7 * Math.min(1, g.d3 / 25 + g.lines / 8); }, 0.7),
    Q("unmanned", "設備", "無人駅、または駅員がほとんどいない？", function (g, f) {
      return 0.02 + 0.9 * Math.max(0, 1 - g.d3 / 6) * (g.lines === 1 ? 1 : 0.3); }, 1),
    Q("platforms", "設備", "ホームが3面以上ある大きな駅？", function (g) {
      return g.lines >= 4 ? 0.85 : g.lines === 3 ? 0.45 : 0.05; }, 1),
    Q("neighbor-walk", "暮らし", "隣の駅まで歩いて行ける距離？", function (g) {
      return sig((6 - g.d1) * -0.8 + 0.5) * 0.9; }, 0.8),
    Q("dense", "暮らし", "まわりに駅がたくさんある地域？", function (g) { return sig((g.d3 - 18) * 0.15); }),
    Q("north", "風景", "冬の寒さが厳しい地域？", function (g, f) { return f.snow; }, 0.8),
    Q("warm", "風景", "冬でも比較的あたたかい地域？", function (g) { return sig((35.5 - g.lat) * 0.8); }, 0.8),
    Q("inland", "風景", "海まではかなり遠い内陸？", function (g, f) { return sig((f.coast - 25) * 0.1); })
  ];

  function landmarkQuestions(state) {
    // 候補の重心と広がりから、効きそうなランドマーク質問を動的生成
    var top = state.ranked.slice(0, 300);
    var wsum = 0, clat = 0, clng = 0, i;
    for (i = 0; i < top.length; i++) { wsum += top[i].w; clat += top[i].g.lat * top[i].w; clng += top[i].g.lng * top[i].w; }
    if (!wsum) return [];
    clat /= wsum; clng /= wsum;
    var spread = 0;
    for (i = 0; i < top.length; i++) spread += top[i].w * km(clat, clng, top[i].g.lat, top[i].g.lng);
    spread /= wsum;
    if (spread > 260) return []; // まだ広すぎる
    var cands = LANDMARKS.concat(AIRPORTS).map(function (lm) {
      return { lm: lm, d: km(clat, clng, lm[1], lm[2]) };
    }).filter(function (x) { return x.d < 320; })
      .sort(function (a, b) { return a.d - b.d; }).slice(0, 10);
    var out = [];
    cands.forEach(function (x) {
      [15, 30, 45, 60, 90].forEach(function (min) {
        var id = "lm:" + x.lm[0] + ":" + min;
        if (state.asked[id]) return;
        out.push({
          id: id, cat: "ランドマーク", rel: 1.05,
          text: x.lm[0] + "まで、電車で" + min + "分以内で行ける？",
          p: function (g) {
            var d = km(g.lat, g.lng, x.lm[1], x.lm[2]);
            var estMin = d * 1.35 / 42 * 60 + 6; // 直線距離からの概算
            return clampP(sig((min - estMin) / Math.max(8, min * 0.35)));
          }
        });
      });
    });
    return out;
  }

  // ---------- ゲーム状態 ----------
  var state = null;
  function priorWeight(g) {
    var f = feat(g);
    var w = 0.25 + f.urban * 2.2 + Math.min(2, g.lines * 0.35);
    // 学習: 以前正解だった駅とその近辺を少し優先
    var c = learn.correct[g.name];
    if (c) w *= 1 + Math.min(3, c * 1.2);
    return w;
  }
  function newGame() {
    state = {
      answers: [], // {q, ans} ans: 1 はい / 0.65 たぶんはい / -0.65 / -1
      asked: {}, skipped: {}, announcements: 0, wrong: [],
      phase: "ask", current: null, ranked: [], informative: 0
    };
    recompute();
    nextQuestion();
    render();
  }
  function recompute() {
    var i, j;
    var logw = new Float64Array(G.length);
    for (i = 0; i < G.length; i++) logw[i] = Math.log(priorWeight(G[i]));
    // 学習: 正解駅の近辺ブースト（名前一致以外）
    var correctNames = Object.keys(learn.correct);
    if (correctNames.length) {
      var anchors = G.filter(function (g) { return learn.correct[g.name]; });
      for (i = 0; i < G.length; i++) {
        for (j = 0; j < anchors.length; j++) {
          var d = km(G[i].lat, G[i].lng, anchors[j].lat, anchors[j].lng);
          if (d < 12) logw[i] += 0.55 * Math.exp(-d / 5) * Math.min(2, learn.correct[anchors[j].name]);
        }
      }
    }
    state.answers.forEach(function (a) {
      var cal = learn.qcal[a.q.id];
      var relMul = 1;
      if (cal && cal.n >= 2) relMul = Math.max(0.45, Math.min(1.6, 0.6 + cal.score / cal.n));
      var strength = a.q.rel * relMul * Math.abs(a.ans);
      for (i = 0; i < G.length; i++) {
        var p = a.q.p(G[i]);
        logw[i] += strength * Math.log(a.ans > 0 ? p : 1 - p);
      }
    });
    state.wrong.forEach(function (w) {
      for (i = 0; i < G.length; i++) {
        if (G[i] === w.g) logw[i] -= 9;
        else if (w.near) {
          var d = km(G[i].lat, G[i].lng, w.g.lat, w.g.lng);
          if (d < 3) logw[i] -= 1.2 * Math.exp(-d / 1.5);
        } else {
          var d2 = km(G[i].lat, G[i].lng, w.g.lat, w.g.lng);
          if (d2 < 25) logw[i] -= 2.2 * Math.exp(-d2 / 10);
        }
      }
    });
    var max = -Infinity;
    for (i = 0; i < G.length; i++) if (logw[i] > max) max = logw[i];
    var sum = 0, ws = new Float64Array(G.length);
    for (i = 0; i < G.length; i++) { ws[i] = Math.exp(logw[i] - max); sum += ws[i]; }
    var ranked = G.map(function (g, idx) { return { g: g, w: ws[idx] / sum }; });
    ranked.sort(function (a, b) { return b.w - a.w; });
    state.ranked = ranked;
    state.informative = state.answers.filter(function (a) { return Math.abs(a.ans) >= 0.65; }).length;
  }
  function entropyTop() {
    var h = 0;
    for (var i = 0; i < Math.min(400, state.ranked.length); i++) {
      var w = state.ranked[i].w;
      if (w > 1e-9) h -= w * Math.log2(w);
    }
    return h;
  }
  function pickQuestion() {
    var pool = QUESTIONS.filter(function (q) { return !state.asked[q.id] && !state.skipped[q.id]; })
      .concat(landmarkQuestions(state).filter(function (q) { return !state.skipped[q.id]; }));
    var top = state.ranked.slice(0, 500);
    var wsum = top.reduce(function (s, x) { return s + x.w; }, 0) || 1;
    var best = null, bestScore = -1;
    pool.forEach(function (q) {
      var mean = 0, i, p;
      for (i = 0; i < top.length; i++) mean += top[i].w * q.p(top[i].g);
      mean /= wsum;
      var gain = 0;
      for (i = 0; i < top.length; i++) {
        p = q.p(top[i].g);
        gain += top[i].w * (p * Math.log2(Math.max(p, 1e-6) / Math.max(mean, 1e-6)) +
          (1 - p) * Math.log2(Math.max(1 - p, 1e-6) / Math.max(1 - mean, 1e-6)));
      }
      gain /= wsum;
      // 終盤の対決: 上位2候補を分ける質問を少し優遇
      if (top.length >= 2) {
        var duel = Math.abs(q.p(top[0].g) - q.p(top[1].g));
        gain *= 1 + duel * (state.answers.length > 10 ? 0.9 : 0.3);
      }
      var cal = learn.qcal[q.id];
      if (cal && cal.n >= 2) gain *= Math.max(0.5, Math.min(1.5, 0.65 + cal.score / cal.n));
      if (gain > bestScore) { bestScore = gain; best = q; }
    });
    return best;
  }
  function shouldAnnounce() {
    var top = state.ranked[0];
    var n = state.answers.length;
    if (n < 8) return false;
    if (top.w > 0.42) return true;
    if (n >= 23) return true;
    if (n >= 15 && top.w > 0.22 && entropyTop() < 3.2) return true;
    return false;
  }
  function nextQuestion() {
    if (shouldAnnounce() || state.announcements >= 3) {
      state.phase = state.announcements >= 3 ? "giveup" : "announce";
      state.current = null;
      return;
    }
    state.phase = "ask";
    state.current = pickQuestion();
    if (!state.current) state.phase = "announce";
  }
  function answer(ans) {
    var q = state.current;
    if (!q) return;
    state.asked[q.id] = true;
    if (ans !== 0) state.answers.push({ q: q, ans: ans });
    recompute();
    nextQuestion();
    render();
  }
  function skip() {
    if (!state.current) return;
    state.skipped[state.current.id] = true;
    state.history = state.history || [];
    state.history.push({ type: "skip", id: state.current.id });
    nextQuestion();
    render();
  }
  function back() {
    if (state.answers.length) {
      var a = state.answers.pop();
      delete state.asked[a.q.id];
    } else if (state.history && state.history.length) {
      var h = state.history.pop();
      if (h.type === "skip") delete state.skipped[h.id];
    } else return;
    state.phase = "ask";
    recompute();
    nextQuestion();
    render();
  }
  function announceResult(kind) {
    var top = state.ranked[0].g;
    if (kind === "hit") { finish(top, true); return; }
    state.wrong.push({ g: top, near: kind === "near" });
    state.announcements++;
    recompute();
    if (state.announcements >= 3) { state.phase = "giveup"; render(); return; }
    nextQuestion();
    render();
  }
  function finish(correctGroup, hit) {
    state.phase = "done";
    state.correctGroup = correctGroup;
    state.hit = hit;
    learn.games++;
    if (hit) learn.hits++;
    if (correctGroup) {
      learn.correct[correctGroup.name] = (learn.correct[correctGroup.name] || 0) + 1;
      // 質問ごとの校正: 正解駅に対して、その質問の予測と実際の回答が合っていたか
      state.answers.forEach(function (a) {
        var p = a.q.p(correctGroup);
        var predictedYes = p >= 0.5;
        var actualYes = a.ans > 0;
        var cal = learn.qcal[a.q.id] || { n: 0, score: 0 };
        cal.n++;
        cal.score += predictedYes === actualYes ? Math.abs(p - 0.5) * 2 : -Math.abs(p - 0.5) * 2;
        learn.qcal[a.q.id] = cal;
      });
    }
    saveLearn();
    render();
  }

  // ---------- 描画 ----------
  var esc = function (s) {
    return String(s).replace(/[&<>"]/g, function (c) {
      return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c];
    });
  };
  var LINES = [
    "うーん、どこだろう。", "なるほどなるほど。", "メモメモ……。",
    "だんだん見えてきた気がする。", "その感じ、知ってるかも。",
    "もう少し聞かせて。", "ふむふむ。", "駅前の空気、思い浮かべてみて。"
  ];
  function suspectsHtml() {
    if (state.informative < 6)
      return "<p class='small'>まだ絞れていないよ（あと" + (6 - state.informative) + "問くらい答えると候補が見えてくる）</p>";
    var top = state.ranked.slice(0, 8);
    var cand = state.ranked.filter(function (x) { return x.w > 0.001; }).length;
    return "<p class='small'>候補はおよそ" + cand + "駅グループ</p><ol class='ns-suspects'>" +
      top.map(function (x) {
        var pct = Math.max(1, Math.round(x.w * 100));
        return "<li><span>" + esc(x.g.name) + "</span><span class='ns-bar'><i style='width:" +
          Math.min(100, pct * 2.2) + "%'></i></span><b>" + pct + "%</b></li>";
      }).join("") + "</ol>";
  }
  function mapHtml() {
    return "<canvas id='ns-map' width='520' height='420' style='width:100%;height:auto;background:#f4f8ff;border-radius:12px'></canvas>" +
      "<p class='small'>候補の分布（濃いほど有力）</p>";
  }
  function drawMap() {
    var cv = document.getElementById("ns-map");
    if (!cv) return;
    var ctx = cv.getContext("2d");
    ctx.clearRect(0, 0, cv.width, cv.height);
    // 日本全体の駅を薄く
    ctx.fillStyle = "rgba(120,140,170,0.25)";
    G.forEach(function (g) {
      var x = (g.lng - 129) / (146.5 - 129) * cv.width;
      var y = (45.8 - g.lat) / (45.8 - 30.5) * cv.height;
      ctx.fillRect(x, y, 1.6, 1.6);
    });
    if (state.informative >= 6) {
      state.ranked.slice(0, 200).forEach(function (x) {
        var px = (x.g.lng - 129) / (146.5 - 129) * cv.width;
        var py = (45.8 - x.g.lat) / (45.8 - 30.5) * cv.height;
        var r = 3 + Math.min(16, x.w * 90);
        var grad = ctx.createRadialGradient(px, py, 0, px, py, r);
        grad.addColorStop(0, "rgba(230,80,90," + Math.min(0.85, 0.25 + x.w * 2) + ")");
        grad.addColorStop(1, "rgba(230,80,90,0)");
        ctx.fillStyle = grad;
        ctx.beginPath(); ctx.arc(px, py, r, 0, 7); ctx.fill();
      });
    }
  }
  function learnHtml() {
    var names = Object.keys(learn.correct);
    return "<div class='ns-learn'><h3>この端末の学習</h3>" +
      "<p class='small'>プレイ" + learn.games + "回 / 的中" + learn.hits + "回" +
      (names.length ? " / 覚えた駅: " + names.map(esc).join("、") : "") + "</p>" +
      "<p class='small'>正解を教えてもらうたびに、この端末の中だけで学習します。" +
      "覚えた駅とその近辺を次回から少し優先し、質問ごとの当たり外れから質問の信頼度も調整します。" +
      "データが外部に送られることはありません。</p>" +
      (learn.games ? "<button class='btn ghost' id='ns-learn-reset'>学習をリセット</button>" : "") +
      "</div>";
  }
  function render() {
    var html = "";
    var qn = state.answers.length + 1;
    if (state.phase === "ask" && state.current) {
      html += "<div class='ns-cat'>🐱 よりねこ「" + LINES[state.answers.length % LINES.length] + "」</div>";
      html += "<p class='small'>" + qn + "問目</p>";
      html += "<h3 class='ns-q'>" + esc(state.current.text) + "</h3>";
      html += "<div class='ns-answers'>" +
        [["はい", 1], ["たぶんはい", 0.65], ["わからない", 0], ["たぶんいいえ", -0.65], ["いいえ", -1]]
          .map(function (a) {
            return "<button class='btn' data-ans='" + a[1] + "'>" + a[0] + "</button>";
          }).join("") + "</div>";
      html += "<div class='ns-sub'><button class='btn ghost' id='ns-back'>← 戻る</button>" +
        "<button class='btn ghost' id='ns-skip'>スキップ →</button></div>";
    } else if (state.phase === "announce") {
      var top = state.ranked[0];
      html += "<div class='ns-cat'>🐱 よりねこ「分かった気がする！」</div>";
      html += "<div class='ns-sign'><span>あなたの最寄駅は</span><strong>" + esc(top.g.name) + "</strong><span>駅！</span></div>";
      html += "<div class='ns-answers'>" +
        "<button class='btn primary' id='ns-hit'>正解！</button>" +
        "<button class='btn' id='ns-near'>近いけど違う</button>" +
        "<button class='btn' id='ns-far'>ぜんぜん違う</button></div>";
      html += "<div class='ns-sub'><button class='btn ghost' id='ns-back'>← 質問に戻って答え直す</button></div>";
    } else if (state.phase === "giveup") {
      html += "<div class='ns-cat'>🐱 よりねこ「うう、絞り切れなかった……。正解を教えてくれたら、次はもっと当てられるようになるよ」</div>";
      html += correctInputHtml();
    } else if (state.phase === "done") {
      html += state.hit
        ? "<div class='ns-cat'>🐱 よりねこ「やった、当たった！」</div>"
        : "<div class='ns-cat'>🐱 よりねこ「教えてくれてありがとう。覚えたよ」</div>";
      if (state.correctGroup)
        html += "<p>正解は <strong>" + esc(state.correctGroup.name) + "</strong> 駅でした。" +
          state.answers.length + "問で" + (state.hit ? "的中" : "終了") + "。</p>";
      html += "<button class='btn primary' id='ns-again'>もう一回遊ぶ</button>";
    }
    html += "<div class='ns-tabs'><button class='btn ghost' data-tab='suspects'>怪しい駅</button>" +
      "<button class='btn ghost' data-tab='map'>地図</button></div>";
    html += "<div id='ns-tab-body'>" + (state.tab === "map" ? mapHtml() : suspectsHtml()) + "</div>";
    html += learnHtml();
    root.innerHTML = html;
    bind();
    drawMap();
  }
  function correctInputHtml() {
    return "<label class='small'>正解の駅名（「駅」は付けなくてOK）</label>" +
      "<div class='ns-correct'><input id='ns-correct-name' list='ns-station-list' placeholder='駅名を入力' autocomplete='off'>" +
      "<datalist id='ns-station-list'>" +
      G.slice(0, 4000).map(function (g) { return "<option value='" + esc(g.name.split("/")[0]) + "'>"; }).join("") +
      "</datalist><button class='btn primary' id='ns-correct-submit'>教える</button></div>" +
      "<div class='ns-sub'><button class='btn ghost' id='ns-again'>教えずにもう一回</button></div>";
  }
  function bind() {
    root.querySelectorAll("[data-ans]").forEach(function (b) {
      b.addEventListener("click", function () { answer(parseFloat(b.getAttribute("data-ans"))); });
    });
    root.querySelectorAll("[data-tab]").forEach(function (b) {
      b.addEventListener("click", function () { state.tab = b.getAttribute("data-tab"); render(); });
    });
    var on = function (id, fn) { var el = document.getElementById(id); if (el) el.addEventListener("click", fn); };
    on("ns-back", back);
    on("ns-skip", skip);
    on("ns-hit", function () { announceResult("hit"); });
    on("ns-near", function () { announceResult("near"); });
    on("ns-far", function () { announceResult("far"); });
    on("ns-again", newGame);
    on("ns-learn-reset", function () {
      learn = { games: 0, hits: 0, correct: {}, qcal: {}, catBias: {} };
      saveLearn(); newGame();
    });
    on("ns-correct-submit", function () {
      var v = (document.getElementById("ns-correct-name").value || "").trim().replace(/駅$/, "");
      var found = null;
      for (var i = 0; i < G.length; i++) {
        if (G[i].name.split("/").indexOf(v) >= 0) { found = G[i]; break; }
      }
      if (!found) { alert("その駅名が見つからなかった。表記を確認してみて。"); return; }
      finish(found, false);
    });
  }

  root.innerHTML = "<p>駅データを読み込んでいます……</p>";
  fetch(dataUrl).then(function (r) { return r.json(); }).then(function (data) {
    G = data.groups.map(function (a) {
      return { name: a[0], lat: a[1] / 1000, lng: a[2] / 1000, flags: a[3],
        lines: a[4], d1: a[5], d3: a[6], coast: a[7] / 10, pref: a[8] };
    });
    root.innerHTML =
      "<div class='ns-cat'>🐱 よりねこ「最寄駅をひとつ思い浮かべて。風景とか暮らしの感じを聞いていくから、はい/いいえで答えてね」</div>" +
      "<p class='small'>対象は全国" + data.stations.toLocaleString() + "駅（同じ場所の乗り換え駅をまとめて" +
      G.length.toLocaleString() + "グループ）。位置情報は使いません。</p>" +
      "<button class='btn primary' id='ns-start'>はじめる</button>" + learnHtml();
    document.getElementById("ns-start").addEventListener("click", newGame);
    var rs = document.getElementById("ns-learn-reset");
    if (rs) rs.addEventListener("click", function () {
      learn = { games: 0, hits: 0, correct: {}, qcal: {}, catBias: {} };
      saveLearn(); location.reload();
    });
  }).catch(function () {
    root.innerHTML = "<p>駅データの読み込みに失敗しました。ページを再読み込みしてみてください。</p>";
  });
})();
