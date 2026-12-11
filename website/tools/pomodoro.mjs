export default {
  slug: "pomodoro",
  section: "tools",
  title: { en: "Pomodoro Timer — BLAYCE Tools", ja: "ポモドーロタイマー — BLAYCE ツール集" },
  desc: {
    en: "A simple Pomodoro timer in your browser: 25-minute focus sessions, 5-minute breaks, progress bar, session counter and a gentle chime.",
    ja: "ブラウザで使えるシンプルなポモドーロタイマー。集中25分・休憩5分、進捗バー、セッション数カウント、控えめな通知音付き。"
  },
  card: {
    en: "Focus 25 min, break 5 min. A gentle in-browser Pomodoro timer.",
    ja: "集中25分・休憩5分。ブラウザで使えるポモドーロタイマー。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
  <p><a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a></p>
  <h1>${ja ? "ポモドーロタイマー" : "Pomodoro Timer"}</h1>
  <p class="lead">${ja ? "25分集中して、5分休む。その繰り返しで作業を進めよう。" : "Focus for 25 minutes, rest for 5. Repeat and get things done."}</p>

  <style>
    .pm-wrap{display:grid;gap:18px;max-width:560px;margin:0 auto;text-align:center}
    .pm-phase{font-size:18px;font-weight:700;letter-spacing:.08em;color:#56e1e9}
    .pm-phase.pm-break{color:#7c8cff}
    .pm-time{font-size:clamp(64px,18vw,110px);font-weight:800;line-height:1;font-variant-numeric:tabular-nums;color:#eef2ff}
    .pm-bar{height:12px;border-radius:999px;background:rgba(255,255,255,.1);overflow:hidden}
    .pm-fill{height:100%;width:0%;border-radius:999px;background:linear-gradient(90deg,#7c8cff,#56e1e9);transition:width .3s linear}
    .pm-buttons{display:flex;gap:10px;justify-content:center;flex-wrap:wrap}
    .pm-btn{min-height:52px;padding:10px 28px;border-radius:12px;border:1px solid rgba(124,140,255,.55);background:rgba(124,140,255,.16);color:#eef2ff;font-size:17px;font-weight:700;cursor:pointer}
    .pm-btn:active{background:rgba(124,140,255,.34)}
    .pm-btn.pm-sub{background:rgba(17,22,38,.74);border-color:rgba(255,255,255,.2);font-weight:400}
    .pm-settings{display:flex;gap:14px;justify-content:center;flex-wrap:wrap;color:#96a0b5;font-size:15px}
    .pm-settings label{display:flex;align-items:center;gap:8px}
    .pm-num{width:76px;min-height:48px;font-size:17px;padding:8px;background:#0a0d16;color:#eef2ff;border:1px solid rgba(255,255,255,.18);border-radius:10px;box-sizing:border-box;text-align:center}
    .pm-sessions{color:#96a0b5;font-size:16px}
    .pm-dots{font-size:20px;letter-spacing:.3em;color:#56e1e9;min-height:28px}
  </style>

  <div class="pm-wrap">
    <div class="pm-phase" id="pm-phase">${ja ? "集中" : "FOCUS"}</div>
    <div class="pm-time" id="pm-time">25:00</div>
    <div class="pm-bar"><div class="pm-fill" id="pm-fill"></div></div>
    <div class="pm-buttons">
      <button type="button" class="pm-btn" id="pm-toggle">${ja ? "開始" : "Start"}</button>
      <button type="button" class="pm-btn pm-sub" id="pm-reset">${ja ? "リセット" : "Reset"}</button>
    </div>
    <div class="pm-settings">
      <label>${ja ? "集中" : "Focus"} <input type="number" class="pm-num" id="pm-focus-min" value="25" min="1" max="180"> ${ja ? "分" : "min"}</label>
      <label>${ja ? "休憩" : "Break"} <input type="number" class="pm-num" id="pm-break-min" value="5" min="1" max="60"> ${ja ? "分" : "min"}</label>
    </div>
    <div class="pm-sessions">${ja ? "完了した集中セッション" : "Completed focus sessions"}: <span id="pm-count">0</span></div>
    <div class="pm-dots" id="pm-dots"></div>
  </div>

  <h2>${ja ? "使い方" : "How to use"}</h2>
  ${ja
    ? `<p>「開始」を押すと集中タイマーが動き出します。25分経つと控えめな通知音が鳴って休憩タイマーに切り替わり、休憩が終わると次の集中セッションが始まります。集中・休憩の長さは入力欄で変更できます（変更は次のフェーズから反映されます）。</p>
  <p>残り時間はタブのタイトルにも表示されるので、別のタブで作業していても確認できます。完了した集中セッション数はドットと数字で表示されます。</p>`
    : `<p>Press Start to begin a focus session. After 25 minutes a gentle chime plays and the break timer takes over; when the break ends, the next focus session begins. You can change the focus and break lengths in the inputs (changes apply from the next phase).</p>
  <p>The remaining time also shows in the tab title, so you can keep an eye on it while working in another tab. Completed focus sessions are shown as dots and a counter.</p>`}

  <script>
  (function () {
    var JA = ${ja};
    var phaseEl = document.getElementById("pm-phase");
    var timeEl = document.getElementById("pm-time");
    var fillEl = document.getElementById("pm-fill");
    var toggleBtn = document.getElementById("pm-toggle");
    var resetBtn = document.getElementById("pm-reset");
    var focusInput = document.getElementById("pm-focus-min");
    var breakInput = document.getElementById("pm-break-min");
    var countEl = document.getElementById("pm-count");
    var dotsEl = document.getElementById("pm-dots");
    var originalTitle = document.title;

    var phase = "focus";
    var totalSec = 25 * 60;
    var remainSec = totalSec;
    var running = false;
    var timerId = null;
    var endAt = 0;
    var sessions = 0;
    var audioCtx = null;

    function clampMin(input, fallback) {
      var v = parseInt(input.value, 10);
      if (!Number.isFinite(v) || v < 1) return fallback;
      if (v > 180) return 180;
      return v;
    }
    function phaseMinutes(p) {
      return p === "focus" ? clampMin(focusInput, 25) : clampMin(breakInput, 5);
    }
    function fmt(sec) {
      var m = Math.floor(sec / 60);
      var s = sec % 60;
      return (m < 10 ? "0" : "") + m + ":" + (s < 10 ? "0" : "") + s;
    }
    function phaseLabel() {
      return phase === "focus" ? (JA ? "集中" : "FOCUS") : (JA ? "休憩" : "BREAK");
    }
    function render() {
      timeEl.textContent = fmt(Math.max(0, remainSec));
      phaseEl.textContent = phaseLabel();
      phaseEl.classList.toggle("pm-break", phase === "break");
      var pct = totalSec > 0 ? (1 - remainSec / totalSec) * 100 : 0;
      fillEl.style.width = Math.min(100, Math.max(0, pct)) + "%";
      toggleBtn.textContent = running ? (JA ? "一時停止" : "Pause") : (JA ? "開始" : "Start");
      countEl.textContent = String(sessions);
      var dots = "";
      for (var i = 0; i < sessions; i++) dots += "●";
      dotsEl.textContent = dots;
      if (running || remainSec !== totalSec) {
        document.title = fmt(Math.max(0, remainSec)) + " " + phaseLabel() + " — " + originalTitle;
      } else {
        document.title = originalTitle;
      }
    }
    function chime() {
      if (!audioCtx) return;
      var notes = phase === "focus" ? [880, 1174.66] : [659.25, 880];
      notes.forEach(function (freq, i) {
        var osc = audioCtx.createOscillator();
        var gain = audioCtx.createGain();
        osc.type = "sine";
        osc.frequency.value = freq;
        var t = audioCtx.currentTime + i * 0.22;
        gain.gain.setValueAtTime(0.0001, t);
        gain.gain.exponentialRampToValueAtTime(0.12, t + 0.03);
        gain.gain.exponentialRampToValueAtTime(0.0001, t + 0.6);
        osc.connect(gain);
        gain.connect(audioCtx.destination);
        osc.start(t);
        osc.stop(t + 0.65);
      });
    }
    function switchPhase() {
      if (phase === "focus") {
        sessions += 1;
        phase = "break";
      } else {
        phase = "focus";
      }
      totalSec = phaseMinutes(phase) * 60;
      remainSec = totalSec;
      endAt = Date.now() + remainSec * 1000;
    }
    function tick() {
      remainSec = Math.round((endAt - Date.now()) / 1000);
      if (remainSec <= 0) {
        chime();
        switchPhase();
      }
      render();
    }
    function start() {
      if (!audioCtx) {
        var AC = window.AudioContext || window.webkitAudioContext;
        if (AC) audioCtx = new AC();
      }
      if (audioCtx && audioCtx.state === "suspended") audioCtx.resume();
      running = true;
      endAt = Date.now() + remainSec * 1000;
      timerId = setInterval(tick, 250);
      render();
    }
    function pause() {
      running = false;
      if (timerId) clearInterval(timerId);
      timerId = null;
      remainSec = Math.max(0, Math.round((endAt - Date.now()) / 1000));
      render();
    }
    toggleBtn.addEventListener("click", function () {
      if (running) pause(); else start();
    });
    resetBtn.addEventListener("click", function () {
      running = false;
      if (timerId) clearInterval(timerId);
      timerId = null;
      phase = "focus";
      totalSec = phaseMinutes("focus") * 60;
      remainSec = totalSec;
      render();
    });
    [focusInput, breakInput].forEach(function (input) {
      input.addEventListener("change", function () {
        if (!running && remainSec === totalSec) {
          totalSec = phaseMinutes(phase) * 60;
          remainSec = totalSec;
        }
        render();
      });
    });
    render();
  })();
  </script>
</div></section>`;
  }
};
