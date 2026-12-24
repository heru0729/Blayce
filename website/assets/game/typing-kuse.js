"use strict";
/* タイピング癖診断 — 打鍵リズム・速度・ミスの癖からタイプを診断するエンタメゲーム。
   計測データは端末内のみで処理し、送信しない。外部読み込みなし。 */

// ---------- お題 ----------
const PROMPTS = [
  { display: "朝の駅は静かで、電車の音だけが響く", kana: "あさのえきはしずかででんしゃのおとだけがひびく" },
  { display: "新しいキーボードの打鍵感が気持ちいい", kana: "あたらしいきーぼーどのだけんかんがきもちいい" },
  { display: "猫が窓辺で昼寝をしている午後", kana: "ねこがまどべでひるねをしているごご" },
  { display: "週末は山に登って星空を見たい", kana: "しゅうまつはやまにのぼってほしぞらをみたい" },
  { display: "コーヒーを淹れて一息つく時間", kana: "こーひーをいれてひといきつくじかん" },
  { display: "雨上がりの道に水たまりが光る", kana: "あめあがりのみちにみずたまりがひかる" },
  { display: "図書館で借りた本を読み終えた", kana: "としょかんでかりたほんをよみおえた" },
  { display: "夕焼け空を自転車で駆け抜ける", kana: "ゆうやけぞらをじてんしゃでかけぬける" },
];

// ---------- かな→ローマ字（表記ゆれ対応） ----------
// 各モーラ: [代表表記, ...許容表記]
const MORA = {
  "あ": ["a"], "い": ["i"], "う": ["u"], "え": ["e"], "お": ["o"],
  "か": ["ka"], "き": ["ki"], "く": ["ku"], "け": ["ke"], "こ": ["ko"],
  "さ": ["sa"], "し": ["shi", "si"], "す": ["su"], "せ": ["se"], "そ": ["so"],
  "た": ["ta"], "ち": ["chi", "ti"], "つ": ["tsu", "tu"], "て": ["te"], "と": ["to"],
  "な": ["na"], "に": ["ni"], "ぬ": ["nu"], "ね": ["ne"], "の": ["no"],
  "は": ["ha", "wa"], "ひ": ["hi"], "ふ": ["fu", "hu"], "へ": ["he", "e"], "ほ": ["ho"],
  "ま": ["ma"], "み": ["mi"], "む": ["mu"], "め": ["me"], "も": ["mo"],
  "や": ["ya"], "ゆ": ["yu"], "よ": ["yo"],
  "ら": ["ra"], "り": ["ri"], "る": ["ru"], "れ": ["re"], "ろ": ["ro"],
  "わ": ["wa"], "を": ["wo", "o"], "ん": ["nn", "n"],
  "が": ["ga"], "ぎ": ["gi"], "ぐ": ["gu"], "げ": ["ge"], "ご": ["go"],
  "ざ": ["za"], "じ": ["ji", "zi"], "ず": ["zu"], "ぜ": ["ze"], "ぞ": ["zo"],
  "だ": ["da"], "ぢ": ["ji", "di"], "づ": ["zu", "du"], "で": ["de"], "ど": ["do"],
  "ば": ["ba"], "び": ["bi"], "ぶ": ["bu"], "べ": ["be"], "ぼ": ["bo"],
  "ぱ": ["pa"], "ぴ": ["pi"], "ぷ": ["pu"], "ぺ": ["pe"], "ぽ": ["po"],
  "ぁ": ["a", "xa", "la"], "ぃ": ["i", "xi", "li"], "ぅ": ["u", "xu", "lu"],
  "ぇ": ["e", "xe", "le"], "ぉ": ["o", "xo", "lo"],
  "ゃ": ["ya", "xya", "lya"], "ゅ": ["yu", "xyu", "lyu"], "ょ": ["yo", "xyo", "lyo"],
  "きゃ": ["kya"], "きゅ": ["kyu"], "きょ": ["kyo"],
  "しゃ": ["sha", "sya"], "しゅ": ["shu", "syu"], "しょ": ["sho", "syo"],
  "ちゃ": ["cha", "tya", "cya"], "ちゅ": ["chu", "tyu", "cyu"], "ちょ": ["cho", "tyo", "cyo"],
  "にゃ": ["nya"], "にゅ": ["nyu"], "にょ": ["nyo"],
  "ひゃ": ["hya"], "ひゅ": ["hyu"], "ひょ": ["hyo"],
  "みゃ": ["mya"], "みゅ": ["myu"], "みょ": ["myo"],
  "りゃ": ["rya"], "りゅ": ["ryu"], "りょ": ["ryo"],
  "ぎゃ": ["gya"], "ぎゅ": ["gyu"], "ぎょ": ["gyo"],
  "じゃ": ["ja", "jya", "zya"], "じゅ": ["ju", "jyu", "zyu"], "じょ": ["jo", "jyo", "zyo"],
  "びゃ": ["bya"], "びゅ": ["byu"], "びょ": ["byo"],
  "ぴゃ": ["pya"], "ぴゅ": ["pyu"], "ぴょ": ["pyo"],
  "ふぁ": ["fa"], "ふぃ": ["fi"], "ふぇ": ["fe"], "ふぉ": ["fo"],
  "うぃ": ["wi"], "うぇ": ["we"], "うぉ": ["wo"],
  "てぃ": ["ti"], "でぃ": ["di"], "とぅ": ["tu"], "どぅ": ["du"],
};
const SMALL_Y = "ゃゅょぁぃぅぇぉ";

// かな文字列をモーラ配列に分解する。各モーラ {kana, variants}
function parseKana(kana) {
  const chars = Array.from(kana);
  const morae = [];
  for (let i = 0; i < chars.length; i++) {
    const c = chars[i];
    if (c === "っ") {
      // 次モーラの子音を重ねる表記を許容（がっこう = gakkou）
      const next = chars[i + 1] ? (MORA[chars[i + 1] + (SMALL_Y.includes(chars[i + 2] || "") ? chars[i + 2] : "")] || MORA[chars[i + 1]]) : null;
      const consonant = next ? next[0][0] : "";
      morae.push({ kana: "っ", variants: consonant ? [consonant, "xtu", "ltu"] : ["xtu", "ltu"] });
      continue;
    }
    if (c === "ー") {
      const prev = morae[morae.length - 1];
      const vowel = prev ? prev.variants[0].slice(-1) : "";
      morae.push({ kana: "ー", variants: vowel && "aiueo".includes(vowel) ? ["-", vowel] : ["-"] });
      continue;
    }
    const pair = c + (chars[i + 1] || "");
    if (SMALL_Y.includes(chars[i + 1] || "") && MORA[pair]) {
      morae.push({ kana: pair, variants: MORA[pair] });
      i++;
    } else if (MORA[c]) {
      morae.push({ kana: c, variants: MORA[c] });
    }
    // 句読点・空白などは無視
  }
  return morae;
}

function canonicalRomaji(morae) {
  return morae.map((m) => m.variants[0]).join("");
}

// 入力文字列（ローマ字/かな混在）をローマ字に正規化する
function normalizeInput(raw) {
  let s = String(raw || "").toLowerCase();
  // カタカナ→ひらがな
  s = s.replace(/[ァ-ヶ]/g, (ch) => String.fromCharCode(ch.charCodeAt(0) - 0x60));
  let out = "";
  const chars = Array.from(s);
  for (let i = 0; i < chars.length; i++) {
    const c = chars[i];
    if (/[a-z0-9\-]/.test(c)) { out += c; continue; }
    if (c === " " || c === "　") continue;
    // かな部分をまとめて変換
    let kanaRun = "";
    while (i < chars.length && /[ぁ-んー]/.test(chars[i])) { kanaRun += chars[i]; i++; }
    i--;
    if (kanaRun) out += canonicalRomaji(parseKana(kanaRun));
    // その他の文字は無視
  }
  return out;
}

// 正規化済み入力をモーラ列と照合する。
// 戻り値: {matchedMorae, matchedChars, partial, error, complete}
function matchInput(morae, input) {
  let rest = input;
  let matchedChars = 0;
  for (let i = 0; i < morae.length; i++) {
    const variants = [...morae[i].variants].sort((a, b) => b.length - a.length);
    const hit = variants.find((v) => rest.startsWith(v));
    if (hit) {
      // 「ん」の n のように、次モーラの頭と紛れる短い表記でもそのまま進める（寛容判定）
      rest = rest.slice(hit.length);
      matchedChars += hit.length;
      continue;
    }
    if (rest === "") {
      return { matchedMorae: i, matchedChars, partial: false, error: false, complete: false };
    }
    const partial = variants.some((v) => v.startsWith(rest));
    return { matchedMorae: i, matchedChars, partial, error: !partial, complete: false };
  }
  return {
    matchedMorae: morae.length,
    matchedChars,
    partial: false,
    error: rest.length > 0,
    complete: rest.length === 0,
  };
}

// ---------- 計測・診断 ----------
const LEFT_KEYS = new Set("qwertasdfgzxcvb12345".split(""));

function median(arr) {
  if (!arr.length) return 0;
  const s = [...arr].sort((a, b) => a - b);
  const mid = Math.floor(s.length / 2);
  return s.length % 2 ? s[mid] : (s[mid - 1] + s[mid]) / 2;
}
function mean(arr) { return arr.length ? arr.reduce((a, b) => a + b, 0) / arr.length : 0; }
function std(arr) {
  if (arr.length < 2) return 0;
  const m = mean(arr);
  return Math.sqrt(mean(arr.map((x) => (x - m) ** 2)));
}
const clamp100 = (x) => Math.max(0, Math.min(100, Math.round(x)));

// events: [{t: ms, kind: "char"|"error"|"backspace", key?: string}]
// targetChars: 目標ローマ字文字数
function analyze(events, targetChars) {
  const chars = events.filter((e) => e.kind === "char");
  const errors = events.filter((e) => e.kind === "error").length;
  const backspaces = events.filter((e) => e.kind === "backspace").length;
  const durationMs = chars.length > 1 ? chars[chars.length - 1].t - chars[0].t : 0;
  const minutes = durationMs / 60000;
  const cpm = minutes > 0 ? targetChars / minutes : 0;

  const intervals = [];
  for (let i = 1; i < chars.length; i++) intervals.push(chars[i].t - chars[i - 1].t);
  const med = median(intervals);
  const cv = mean(intervals) > 0 ? std(intervals) / mean(intervals) : 0;
  const burstRatio = intervals.length && mean(intervals) > 0
    ? intervals.filter((x) => x < mean(intervals) * 0.7).length / intervals.length : 0;
  const pauses = intervals.filter((x) => x > 800);
  const maxPause = intervals.length ? Math.max(...intervals) : 0;

  // 前半/後半の速度比
  const half = Math.floor(chars.length / 2);
  let accel = 1;
  if (half >= 3 && chars.length - half >= 3) {
    const firstSpan = chars[half - 1].t - chars[0].t;
    const secondSpan = chars[chars.length - 1].t - chars[half].t;
    if (firstSpan > 0 && secondSpan > 0) {
      accel = (half / firstSpan) > 0 ? ((chars.length - half) / secondSpan) / (half / firstSpan) : 1;
    }
  }

  // 左右の手（ローマ字キー入力時のみ）
  const leftIntervals = [], rightIntervals = [];
  for (let i = 1; i < chars.length; i++) {
    const key = (chars[i].key || "").toLowerCase();
    if (!/^[a-z]$/.test(key)) continue;
    (LEFT_KEYS.has(key) ? leftIntervals : rightIntervals).push(chars[i].t - chars[i - 1].t);
  }
  let handGuess = null;
  if (leftIntervals.length >= 8 && rightIntervals.length >= 8) {
    const lm = median(leftIntervals), rm = median(rightIntervals);
    if (lm > 0 && rm > 0 && Math.abs(lm - rm) / Math.max(lm, rm) > 0.12) {
      handGuess = lm < rm ? "左手が速め" : "右手が速め";
    } else {
      handGuess = "左右バランス型";
    }
  }

  const errorRate = targetChars > 0 ? errors / targetChars : 0;
  const scores = {
    speed: clamp100((cpm - 60) / 3.4),                    // 60→0, 400→100
    accuracy: clamp100(100 - errorRate * 320),            // ミス率31%で0
    stability: clamp100(100 - cv * 95),                   // CV 1.05で0
    burst: clamp100(burstRatio * 230),
    focus: clamp100(100 - pauses.length * 14 - Math.max(0, maxPause - 800) / 90),
    stamina: clamp100(50 + (accel - 1) * 130),
  };

  return {
    cpm: Math.round(cpm),
    durationMs,
    errors,
    backspaces,
    errorRate,
    cv,
    burstRatio,
    pauseCount: pauses.length,
    maxPause,
    accel,
    handGuess,
    scores,
    type: diagnoseType({ cpm, errorRate, cv, burstRatio, pauseCount: pauses.length, accel, backspaces, targetChars }),
  };
}

const TYPES = {
  shippu: { name: "疾風型", emoji: "🌪️", desc: "指が先に走るスピードスター。考えるより先に打って、勢いで文章を運ぶタイプ。" },
  shokunin: { name: "職人型", emoji: "🛠️", desc: "正確さと安定感が光る職人肌。一打一打が丁寧で、ミスの少なさが信頼感につながるタイプ。" },
  shincho: { name: "慎重型", emoji: "🦉", desc: "打つ前にしっかり考える慎重派。間の取り方に思慮深さが出るタイプ。" },
  naminori: { name: "波乗り型", emoji: "🏄", desc: "一気に打つ波と、考える凪のリズム。ノッたときの爆発力が魅力のタイプ。" },
  kikansha: { name: "機関車型", emoji: "🚂", desc: "一定のリズムで着実に進む機関車。速度と安定感のバランスが取れたタイプ。" },
  tanken: { name: "探検家型", emoji: "🧭", desc: "試行錯誤しながら進む探検家。ミスも訂正も、前に進むための材料にするタイプ。" },
  makikaeshi: { name: "巻き返し型", emoji: "🔥", desc: "後半にかけて加速する巻き返し型。エンジンが温まってからが本領発揮のタイプ。" },
  mypace: { name: "マイペース型", emoji: "🐢", desc: "自分のペースを守って着実に進むタイプ。焦らず一定のリズムを刻めるのが強み。" },
};

function diagnoseType(m) {
  const fast = m.cpm >= 260;
  const midFast = m.cpm >= 170;
  const accurate = m.errorRate <= 0.04;
  const stable = m.cv <= 0.55;
  const bursty = m.burstRatio >= 0.3;
  const thoughtful = m.pauseCount >= 3;
  const messy = m.errorRate > 0.12 || (m.targetChars > 0 && m.backspaces / m.targetChars > 0.15);

  if (m.accel >= 1.35 && !fast) return TYPES.makikaeshi;
  if (fast && bursty) return TYPES.shippu;
  if (fast && stable) return TYPES.kikansha;
  if (fast) return TYPES.shippu;
  if (accurate && stable && midFast) return TYPES.shokunin;
  if (bursty && !stable) return TYPES.naminori;
  if (accurate && thoughtful) return TYPES.shincho;
  if (messy) return TYPES.tanken;
  if (accurate && stable) return TYPES.mypace;
  if (thoughtful) return TYPES.shincho;
  if (midFast && stable) return TYPES.kikansha;
  return TYPES.mypace;
}

// ---------- ブラウザUI ----------
function initGame(root) {
  let promptIndex = Math.floor(Math.random() * PROMPTS.length);
  let morae = [];
  let target = "";
  let events = [];
  let startedAt = null;
  let finished = false;
  let prevNormalized = "";
  let prevMatch = null;

  function esc(s) {
    return String(s).replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
  }

  function showIntro() {
    root.innerHTML = `
      <div class="tk-card">
        <div class="tk-emoji" aria-hidden="true">⌨️</div>
        <h1>タイピング癖診断</h1>
        <p class="tk-lead">お題文を打つだけ。打鍵のリズム・速度・ミスの癖から、あなたのタイピングタイプを診断します。</p>
        <ul class="tk-points">
          <li>PCはローマ字入力、スマホはフリックでもローマ字でもOK</li>
          <li>速度・正確さ・リズムなど6つの指標を計測</li>
          <li>計測データはこの端末の中だけで処理します</li>
        </ul>
        <button class="tk-primary" id="tk-start" type="button">診断をはじめる</button>
        <p class="tk-note">性格や利き手の推測はエンタメ診断です。断定するものではありません。</p>
      </div>`;
    root.querySelector("#tk-start").addEventListener("click", startRound);
  }

  function startRound() {
    const prompt = PROMPTS[promptIndex];
    morae = parseKana(prompt.kana);
    target = canonicalRomaji(morae);
    events = [];
    startedAt = null;
    finished = false;
    prevNormalized = "";
    prevMatch = matchInput(morae, "");

    root.innerHTML = `
      <div class="tk-card tk-play">
        <p class="tk-label">お題を打ってください</p>
        <p class="tk-prompt">${esc(prompt.display)}</p>
        <p class="tk-kana">${esc(prompt.kana)}</p>
        <p class="tk-target" id="tk-target" aria-hidden="true"></p>
        <div class="tk-progress"><div id="tk-bar"></div></div>
        <input id="tk-input" type="text" autocomplete="off" autocapitalize="off"
               autocorrect="off" spellcheck="false" enterkeyhint="done"
               aria-label="お題の入力欄" placeholder="ここに入力">
        <p class="tk-status" id="tk-status">入力をはじめると計測がスタートします</p>
        <button class="tk-ghost" id="tk-quit" type="button">やめる</button>
      </div>`;

    const input = root.querySelector("#tk-input");
    renderTarget(prevMatch, "");
    input.focus();
    root.querySelector("#tk-quit").addEventListener("click", showIntro);

    input.addEventListener("keydown", (ev) => {
      if (finished) return;
      if (ev.key === "Backspace") {
        events.push({ t: performance.now(), kind: "backspace", key: ev.key });
      }
    });

    input.addEventListener("input", () => {
      if (finished) return;
      const now = performance.now();
      const normalized = normalizeInput(input.value);
      const match = matchInput(morae, normalized);

      if (normalized.length > prevNormalized.length) {
        if (startedAt === null) startedAt = now;
        const added = normalized.slice(prevNormalized.length);
        // 増えた分が正しい前進か、ミスかを判定
        const progressed = match.matchedChars > prevMatch.matchedChars || match.partial;
        for (const ch of added) {
          events.push({
            t: now,
            kind: progressed && !match.error ? "char" : "error",
            key: ch,
          });
        }
        if (match.error && progressed) {
          // 正しい部分とミスが混ざった場合は最後の1文字をミスとして数える
          const last = events[events.length - 1];
          if (last) last.kind = "error";
        }
      } else if (normalized.length < prevNormalized.length) {
        // スマホ等でkeydownが取れない環境の訂正も数える
        if (!events.length || events[events.length - 1].kind !== "backspace" ||
            now - events[events.length - 1].t > 30) {
          events.push({ t: now, kind: "backspace" });
        }
      }
      prevNormalized = normalized;
      prevMatch = match;
      renderTarget(match, normalized);
      updateStatus(match, now);

      if (match.complete) {
        finished = true;
        input.blur();
        setTimeout(() => showResult(analyze(events, target.length)), 350);
      }
    });
  }

  function renderTarget(match, normalized) {
    const el = root.querySelector("#tk-target");
    if (!el) return;
    const done = target.slice(0, match.matchedChars);
    const rest = target.slice(match.matchedChars);
    const errClass = match.error ? " tk-err" : "";
    el.innerHTML = `<span class="tk-done">${esc(done)}</span><span class="tk-rest${errClass}">${esc(rest)}</span>`;
    const bar = root.querySelector("#tk-bar");
    if (bar) bar.style.width = `${Math.min(100, (match.matchedMorae / morae.length) * 100)}%`;
    void normalized;
  }

  function updateStatus(match, now) {
    const el = root.querySelector("#tk-status");
    if (!el || startedAt === null) return;
    const sec = (now - startedAt) / 1000;
    const cpm = sec > 1 ? Math.round((match.matchedChars / sec) * 60) : 0;
    el.textContent = match.error
      ? "ミス！ Backspaceで直してね"
      : `進捗 ${match.matchedMorae}/${morae.length}　${cpm ? `いま ${cpm} 文字/分` : ""}`;
  }

  function radarSvg(scores) {
    const axes = [
      ["速度", scores.speed], ["正確さ", scores.accuracy], ["安定感", scores.stability],
      ["瞬発力", scores.burst], ["集中力", scores.focus], ["粘り", scores.stamina],
    ];
    const cx = 110, cy = 100, r = 72;
    const point = (i, v) => {
      const ang = (Math.PI * 2 * i) / axes.length - Math.PI / 2;
      return [cx + Math.cos(ang) * r * (v / 100), cy + Math.sin(ang) * r * (v / 100)];
    };
    const grid = [25, 50, 75, 100].map((v) =>
      `<polygon points="${axes.map((_, i) => point(i, v).join(",")).join(" ")}" fill="none" stroke="#e3d9c2" stroke-width="1"/>`
    ).join("");
    const shape = axes.map((a, i) => point(i, Math.max(4, a[1])).join(",")).join(" ");
    const labels = axes.map((a, i) => {
      const [x, y] = point(i, 122);
      return `<text x="${x.toFixed(1)}" y="${y.toFixed(1)}" text-anchor="middle" dominant-baseline="middle" font-size="12" fill="#555b73">${a[0]} ${a[1]}</text>`;
    }).join("");
    return `<svg class="tk-radar" viewBox="0 0 220 200" role="img" aria-label="指標レーダーチャート">${grid}<polygon points="${shape}" fill="rgba(37,99,235,.25)" stroke="#2563eb" stroke-width="2"/>${labels}</svg>`;
  }

  function showResult(result) {
    const type = result.type;
    const shareText = `タイピング癖診断の結果は「${type.name}」${type.emoji} 速度${result.cpm}文字/分でした⌨️`;
    const shareUrl = "https://twitter.com/intent/tweet?text=" +
      encodeURIComponent(shareText) + "&url=" +
      encodeURIComponent("https://blayce.f5.si/ja/game-lab/typing-kuse/") +
      "&hashtags=" + encodeURIComponent("タイピング癖診断");
    const sec = (result.durationMs / 1000).toFixed(1);
    root.innerHTML = `
      <div class="tk-card tk-result">
        <p class="tk-label">あなたのタイプは</p>
        <div class="tk-type-emoji" aria-hidden="true">${type.emoji}</div>
        <h2 class="tk-type">${esc(type.name)}</h2>
        <p class="tk-desc">${esc(type.desc)}</p>
        ${radarSvg(result.scores)}
        <dl class="tk-metrics">
          <div><dt>速度</dt><dd>${result.cpm} 文字/分</dd></div>
          <div><dt>タイム</dt><dd>${sec} 秒</dd></div>
          <div><dt>ミス</dt><dd>${result.errors} 回</dd></div>
          <div><dt>訂正</dt><dd>${result.backspaces} 回</dd></div>
          <div><dt>長考</dt><dd>${result.pauseCount} 回（最大 ${(result.maxPause / 1000).toFixed(1)} 秒）</dd></div>
          <div><dt>リズムの波</dt><dd>${result.cv <= 0.45 ? "かなり一定" : result.cv <= 0.7 ? "ほどよい波" : "大きな波"}</dd></div>
          ${result.handGuess ? `<div><dt>手の速さ</dt><dd>${esc(result.handGuess)}（エンタメ推測）</dd></div>` : ""}
        </dl>
        <div class="tk-actions">
          <a class="tk-primary tk-share" href="${shareUrl}" target="_blank" rel="noopener">結果をシェア</a>
          <button class="tk-ghost" id="tk-retry" type="button">もう一回（別のお題）</button>
        </div>
        <p class="tk-note">エンタメ診断です。計測データは端末内だけで処理し、送信していません。</p>
      </div>`;
    root.querySelector("#tk-retry").addEventListener("click", () => {
      let next = Math.floor(Math.random() * PROMPTS.length);
      if (PROMPTS.length > 1 && next === promptIndex) next = (next + 1) % PROMPTS.length;
      promptIndex = next;
      startRound();
    });
  }

  showIntro();
}

if (typeof document !== "undefined") {
  const rootEl = document.getElementById("tk-root");
  if (rootEl) initGame(rootEl);
}
if (typeof module !== "undefined" && module.exports) {
  module.exports = { PROMPTS, parseKana, canonicalRomaji, normalizeInput, matchInput, analyze, diagnoseType, TYPES };
}
