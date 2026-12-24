"use strict";
/* 今日の駅 — 毎日1駅をヒントと距離・方角で当てるデイリーゲーム。
   全員同じ問題: 日付（JST）から決定的に選ぶ。サーバー不要。
   駅データ出典: HeartRails Express API（最寄駅当てゲームのデータセットを再利用） */
(function () {
  var PREFS = window.KNE_PREFS, STATIONS = window.KNE_STATIONS, POOL = window.KNE_POOL;
  var MAX = 6;
  var REGIONS = ["北海道","東北","東北","東北","東北","東北","東北","関東","関東","関東","関東","関東","関東","関東",
    "中部","中部","中部","中部","中部","中部","中部","中部","中部","近畿","近畿","近畿","近畿","近畿","近畿","近畿",
    "中国","中国","中国","中国","中国","四国","四国","四国","四国","九州・沖縄","九州・沖縄","九州・沖縄","九州・沖縄","九州・沖縄","九州・沖縄","九州・沖縄","九州・沖縄"];
  var root = document.getElementById("kne-root");
  if (!root || !STATIONS) return;

  function jstToday() {
    var parts = new Intl.DateTimeFormat("en-CA", { timeZone: "Asia/Tokyo", year: "numeric", month: "2-digit", day: "2-digit" }).formatToParts(new Date());
    var o = {}; parts.forEach(function (p) { o[p.type] = p.value; });
    return o.year + "-" + o.month + "-" + o.day;
  }
  function parseDate(s) {
    var m = /^(\d{4})-(\d{2})-(\d{2})$/.exec(s || "");
    if (!m) return null;
    var d = new Date(Date.UTC(+m[1], +m[2] - 1, +m[3]));
    return d.toISOString().slice(0, 10) === s ? s : null;
  }
  function shiftDate(s, days) {
    var p = s.split("-"), d = new Date(Date.UTC(+p[0], +p[1] - 1, +p[2] + days));
    return d.toISOString().slice(0, 10);
  }
  var today = jstToday();
  var qsDate = parseDate(new URLSearchParams(location.search).get("date"));
  var dateStr = qsDate && qsDate <= today ? qsDate : today;
  var isToday = dateStr === today;

  // Deterministic daily pick: fixed-seed shuffle of the pool, index by day.
  function mulberry32(a) {
    return function () {
      a |= 0; a = (a + 0x6D2B79F5) | 0;
      var t = Math.imul(a ^ (a >>> 15), 1 | a);
      t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
      return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
    };
  }
  var order = POOL.map(function (_, i) { return i; });
  var rand = mulberry32(20261225);
  for (var i = order.length - 1; i > 0; i--) {
    var j = Math.floor(rand() * (i + 1)), tmp = order[i]; order[i] = order[j]; order[j] = tmp;
  }
  var p = dateStr.split("-");
  var dayNum = Math.floor(Date.UTC(+p[0], +p[1] - 1, +p[2]) / 86400000);
  var poolEntry = POOL[order[((dayNum % order.length) + order.length) % order.length]];
  var answerIdx = poolEntry[0];
  var answer = STATIONS[answerIdx]; // [name, prefIdx, latE4, lonE4]
  var aLines = poolEntry[1], aFlags = poolEntry[2], aDens = poolEntry[3],
      aCoastKm = poolEntry[4] / 10, aElev = poolEntry[5];

  function distKm(a, b) {
    var lat1 = a[2] / 10000, lon1 = a[3] / 10000, lat2 = b[2] / 10000, lon2 = b[3] / 10000;
    var dx = (lon1 - lon2) * 111.32 * Math.cos(((lat1 + lat2) / 2) * Math.PI / 180);
    var dy = (lat1 - lat2) * 110.57;
    return Math.hypot(dx, dy);
  }
  function arrow(from, to) { // direction of the answer seen from the guess
    var dx = (to[3] - from[3]) * Math.cos(((from[2] + to[2]) / 20000) * Math.PI / 180);
    var dy = to[2] - from[2];
    var ang = Math.atan2(dx, dy) * 180 / Math.PI; // 0=N, clockwise
    var arrows = ["⬆️", "↗️", "➡️", "↘️", "⬇️", "↙️", "⬅️", "↖️"];
    return arrows[Math.round(((ang + 360) % 360) / 45) % 8];
  }
  function heat(d) { return d === 0 ? "🟩" : d < 10 ? "🟨" : d < 50 ? "🟧" : d < 200 ? "🟥" : "⬛"; }

  var kinds = [];
  if (aFlags & 4) kinds.push("新幹線が停まる");
  if (aFlags & 1) kinds.push("JR");
  if (aFlags & 2) kinds.push("地下鉄");
  if (aFlags & 16) kinds.push("私鉄など");
  var nameChars = Array.from(answer[0]);
  var hints = [
    "地方は「" + REGIONS[answer[1]] + "」、乗り入れる路線は" + aLines + "路線くらい",
    aDens >= 30 ? "駅前はかなりにぎやかな都会" : aDens >= 12 ? "駅前はそれなりににぎやか" : aDens >= 4 ? "駅前は落ち着いた町" : "駅前はのんびりした雰囲気",
    aCoastKm < 1 ? "海がすぐそこ" : aCoastKm < 10 ? "海まで10km以内" : aCoastKm < 40 ? "海まで数十km" : "海からはかなり内陸",
    (kinds.length ? kinds.join("・") + "の駅" : "鉄道駅") + "、標高はおよそ" + Math.round(aElev / 10) * 10 + "m",
    "都道府県は「" + PREFS[answer[1]] + "」、駅名は" + nameChars.length + "文字",
    "駅名の頭文字は「" + nameChars[0] + "」",
  ];

  // ---- persistent state ----
  var LS_KEY = "kne-stats-v1";
  function loadStats() {
    try { return JSON.parse(localStorage.getItem(LS_KEY)) || { results: {} }; }
    catch (e) { return { results: {} }; }
  }
  function saveStats(s) { try { localStorage.setItem(LS_KEY, JSON.stringify(s)); } catch (e) {} }
  var stats = loadStats();
  var saved = stats.results[dateStr];
  var guesses = saved && Array.isArray(saved.guesses) ? saved.guesses.slice() : []; // station indices
  var finished = guesses.indexOf(answerIdx) >= 0 || guesses.length >= MAX;

  root.innerHTML =
    '<div class="kne-head"><h1>🚉 今日の駅</h1>' +
    '<p class="kne-date">' + dateStr.replace(/-/g, "/") + (isToday ? " の駅" : " の駅（アーカイブ）") +
    '　<a href="?date=' + shiftDate(dateStr, -1) + '">◀ 前の日</a>' +
    (isToday ? "" : '　<a href="?date=' + shiftDate(dateStr, 1) + '">次の日 ▶</a>　<a href="?">今日へ</a>') + "</p>" +
    '<p class="kne-lead">今日の1駅を6回以内に当てよう。外れるたびにヒントが増えて、距離と方角も分かるよ。</p></div>' +
    '<div class="kne-hints" id="kne-hints"></div>' +
    '<div class="kne-guesses" id="kne-guesses"></div>' +
    '<form class="kne-form" id="kne-form" autocomplete="off">' +
    '<div class="kne-inputwrap"><input id="kne-input" type="text" placeholder="駅名を入力（例：新宿）" aria-label="駅名">' +
    '<ul class="kne-suggest" id="kne-suggest" hidden></ul></div>' +
    '<button type="submit" class="kne-primary" id="kne-submit">当てる</button></form>' +
    '<p class="kne-msg" id="kne-msg" role="status"></p>' +
    '<div class="kne-result" id="kne-result" hidden></div>';

  var hintsEl = root.querySelector("#kne-hints"), guessesEl = root.querySelector("#kne-guesses"),
      form = root.querySelector("#kne-form"), input = root.querySelector("#kne-input"),
      suggestEl = root.querySelector("#kne-suggest"), msgEl = root.querySelector("#kne-msg"),
      resultEl = root.querySelector("#kne-result"), submitBtn = root.querySelector("#kne-submit");
  var selectedIdx = -1;

  function esc(s) { return s.replace(/[&<>"']/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]; }); }

  function renderHints() {
    var n = Math.min(1 + guesses.length, hints.length);
    if (finished) n = hints.length;
    var html = "<h2>ヒント</h2><ol>";
    for (var k = 0; k < hints.length; k++) {
      html += k < n ? "<li>" + esc(hints[k]) + "</li>" : '<li class="kne-locked">？？？（外れると開く）</li>';
    }
    hintsEl.innerHTML = html + "</ol>";
  }
  function renderGuesses() {
    if (!guesses.length) { guessesEl.innerHTML = ""; return; }
    guessesEl.innerHTML = guesses.map(function (gi, k) {
      var g = STATIONS[gi], d = distKm(g, answer);
      var right = gi === answerIdx;
      return '<div class="kne-guess' + (right ? " kne-right" : "") + '"><span class="kne-num">' + (k + 1) + "</span>" +
        "<b>" + esc(g[0]) + "駅</b><span class=\"kne-pref\">" + esc(PREFS[g[1]]) + "</span>" +
        '<span class="kne-dist">' + (right ? "🎯 正解！" : heat(d) + " 約" + (d < 10 ? d.toFixed(1) : Math.round(d)) + "km " + arrow(g, answer)) + "</span></div>";
    }).join("");
  }
  function shareText(won) {
    var grid = guesses.map(function (gi) { return heat(distKm(STATIONS[gi], answer)); }).join("");
    return "今日の駅 " + dateStr + " " + (won ? guesses.length : "X") + "/" + MAX + "\n" + grid +
      "\nhttps://blayce.f5.si/ja/game-lab/kyou-no-eki/\n#今日の駅 #Blayce";
  }
  function streakInfo() {
    var results = stats.results, played = 0, wins = 0;
    Object.keys(results).forEach(function (d) {
      if (results[d].done) { played++; if (results[d].won) wins++; }
    });
    var streak = 0, cur = today;
    if (!(results[cur] && results[cur].done && results[cur].won)) cur = shiftDate(today, -1);
    while (results[cur] && results[cur].done && results[cur].won) { streak++; cur = shiftDate(cur, -1); }
    return { played: played, wins: wins, streak: streak };
  }
  function renderResult() {
    if (!finished) { resultEl.hidden = true; return; }
    var won = guesses.indexOf(answerIdx) >= 0;
    var st = streakInfo();
    resultEl.hidden = false;
    resultEl.innerHTML =
      '<p class="kne-verdict">' + (won ? "🎉 " + guesses.length + "回で正解！" : "残念……正解は") + "</p>" +
      '<p class="kne-answer">' + esc(answer[0]) + "駅<span>（" + esc(PREFS[answer[1]]) + "）</span></p>" +
      '<p class="kne-stats">プレイ ' + st.played + "日 ／ 正解 " + st.wins + "日 ／ 勝率 " +
      (st.played ? Math.round(st.wins / st.played * 100) : 0) + "% ／ 連続正解 " + st.streak + "日</p>" +
      '<div class="kne-actions"><a class="kne-share" target="_blank" rel="noopener" href="https://twitter.com/intent/tweet?text=' +
      encodeURIComponent(shareText(won)) + '">結果をシェア</a>' +
      '<button type="button" id="kne-copy">結果をコピー</button>' +
      (isToday ? '<a class="kne-share" href="?date=' + shiftDate(dateStr, -1) + '">昨日の駅にも挑戦</a>' : '<a class="kne-share" href="?">今日の駅へ</a>') +
      "</div>" +
      (isToday ? '<p class="kne-note">明日の駅は日付が変わると登場します。</p>' : "");
    var copyBtn = resultEl.querySelector("#kne-copy");
    copyBtn.addEventListener("click", function () {
      var text = shareText(won);
      if (navigator.clipboard) navigator.clipboard.writeText(text).then(function () { copyBtn.textContent = "コピーした！"; });
    });
    form.hidden = true;
  }
  function render() { renderHints(); renderGuesses(); renderResult(); }

  function persist() {
    var won = guesses.indexOf(answerIdx) >= 0;
    stats.results[dateStr] = { guesses: guesses, done: finished, won: won };
    saveStats(stats);
  }

  function findCandidates(q) {
    q = q.trim().replace(/駅$/, "");
    if (!q) return [];
    var starts = [], includes = [];
    for (var k = 0; k < STATIONS.length; k++) {
      var name = STATIONS[k][0];
      if (name === q) starts.unshift(k);
      else if (name.indexOf(q) === 0) starts.push(k);
      else if (name.indexOf(q) > 0) includes.push(k);
      if (starts.length >= 8 && includes.length >= 8) break;
    }
    return starts.concat(includes).slice(0, 8);
  }
  function showSuggest() {
    var cands = findCandidates(input.value);
    selectedIdx = -1;
    if (!cands.length) { suggestEl.hidden = true; suggestEl.innerHTML = ""; return; }
    suggestEl.innerHTML = cands.map(function (k) {
      return '<li data-idx="' + k + '"><b>' + esc(STATIONS[k][0]) + "駅</b><span>" + esc(PREFS[STATIONS[k][1]]) + "</span></li>";
    }).join("");
    suggestEl.hidden = false;
    Array.prototype.forEach.call(suggestEl.children, function (li) {
      li.addEventListener("mousedown", function (ev) {
        ev.preventDefault();
        selectedIdx = +li.getAttribute("data-idx");
        input.value = STATIONS[selectedIdx][0];
        suggestEl.hidden = true;
        input.focus();
      });
    });
  }
  input.addEventListener("input", showSuggest);
  input.addEventListener("focus", showSuggest);
  document.addEventListener("click", function (ev) {
    if (!form.contains(ev.target)) suggestEl.hidden = true;
  });

  form.addEventListener("submit", function (ev) {
    ev.preventDefault();
    if (finished) return;
    var q = input.value.trim().replace(/駅$/, "");
    var idx = selectedIdx;
    if (idx < 0 || STATIONS[idx][0] !== q) {
      var exact = [];
      for (var k = 0; k < STATIONS.length; k++) if (STATIONS[k][0] === q) exact.push(k);
      if (exact.length === 1) idx = exact[0];
      else if (exact.length > 1) { msgEl.textContent = "同じ名前の駅が複数あるよ。候補から都道府県を選んでね。"; showSuggest(); return; }
      else { msgEl.textContent = "その駅は見つからなかった。候補から選んでね。"; return; }
    }
    if (guesses.indexOf(idx) >= 0) { msgEl.textContent = "その駅はもう答えたよ。"; return; }
    msgEl.textContent = "";
    guesses.push(idx);
    finished = idx === answerIdx || guesses.length >= MAX;
    persist();
    input.value = ""; selectedIdx = -1; suggestEl.hidden = true;
    render();
    if (!finished) input.focus();
  });

  render();
})();
