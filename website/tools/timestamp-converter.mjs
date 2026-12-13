export default {
  slug: "timestamp-converter",
  section: "tools",
  title: { en: "Unix Timestamp Converter — BLAYCE Tools", ja: "Unixタイムスタンプ変換 — BLAYCE ツール集" },
  desc: {
    en: "Convert Unix timestamps (seconds or milliseconds) to local and UTC dates, and dates back to timestamps. Shows the current time ticking every second.",
    ja: "Unixタイムスタンプ（秒・ミリ秒を自動判定）をローカル時刻とUTCに変換し、日時からタイムスタンプへの逆変換もできます。現在時刻も毎秒表示します。"
  },
  card: {
    en: "Convert between Unix timestamps and human-readable dates.",
    ja: "Unixタイムスタンプと日時を相互に変換します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.ts-wrap{max-width:860px;margin:0 auto}
.ts-back{color:#56e1e9;text-decoration:none;font-size:14px}
.ts-panel{background:rgba(17,22,38,.74);border:1px solid rgba(150,160,181,.25);border-radius:12px;padding:18px;margin:16px 0}
.ts-panel h2{margin:0 0 12px;font-size:18px;color:#eef2ff}
.ts-label{display:block;color:#96a0b5;font-size:13px;margin:12px 0 6px}
.ts-input{width:100%;box-sizing:border-box;padding:12px 14px;border-radius:12px;border:1px solid rgba(150,160,181,.35);background:#0a0d16;color:#eef2ff;font-size:16px;font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;color-scheme:dark}
.ts-input:focus{outline:2px solid #7c8cff;outline-offset:2px}
.ts-now{font-size:30px;color:#56e1e9;font-variant-numeric:tabular-nums;word-break:break-all;line-height:1.4}
.ts-line{color:#dbe2f5;line-height:1.9;font-size:15px;word-break:break-all}
.ts-line b{color:#96a0b5;font-weight:500;margin-right:8px}
.ts-line code{color:#56e1e9;font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace}
.ts-btn{min-height:44px;padding:10px 20px;border-radius:10px;border:1px solid rgba(124,140,255,.6);background:rgba(124,140,255,.15);color:#eef2ff;font-size:15px;cursor:pointer;margin-top:12px}
.ts-btn:hover{background:rgba(124,140,255,.3)}
.ts-error{display:none;margin:12px 0 0;padding:12px 14px;border-radius:12px;border:1px solid rgba(255,110,110,.55);background:rgba(255,110,110,.12);color:#ffb4b4;font-size:14px;line-height:1.6}
.ts-note{color:#96a0b5;font-size:14px;line-height:1.8}
.ts-how{margin-top:36px;line-height:1.9;color:#dbe2f5}
.ts-how h2{color:#eef2ff}
</style>
<div class="ts-wrap">
<a class="ts-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "Unixタイムスタンプ変換" : "Unix Timestamp Converter"}</h1>
<p class="lead">${ja ? "Unixタイムスタンプと日時を相互に変換します。秒とミリ秒は自動で判定します。" : "Convert between Unix timestamps and dates. Seconds and milliseconds are detected automatically."}</p>
<div class="ts-panel">
<h2>${ja ? "現在のUnixタイムスタンプ" : "Current Unix timestamp"}</h2>
<div class="ts-now" id="ts-now-sec">-</div>
<div class="ts-line"><b>${ja ? "ミリ秒" : "Milliseconds"}</b><code id="ts-now-ms">-</code></div>
<div class="ts-line"><b>${ja ? "ローカル時刻" : "Local time"}</b><span id="ts-now-local">-</span></div>
<div class="ts-line"><b>UTC</b><span id="ts-now-utc">-</span></div>
</div>
<div class="ts-panel">
<h2>${ja ? "タイムスタンプ → 日時" : "Timestamp to date"}</h2>
<label class="ts-label" for="ts-ts-input">${ja ? "Unixタイムスタンプ（秒またはミリ秒）" : "Unix timestamp (seconds or milliseconds)"}</label>
<input id="ts-ts-input" class="ts-input" type="text" inputmode="numeric" placeholder="${ja ? "例: 1760000000" : "e.g. 1760000000"}" autocomplete="off" spellcheck="false">
<div class="ts-error" id="ts-ts-error"></div>
<div class="ts-line" style="margin-top:12px"><b>${ja ? "判定" : "Detected unit"}</b><span id="ts-ts-unit">-</span></div>
<div class="ts-line"><b>${ja ? "ローカル時刻" : "Local time"}</b><span id="ts-ts-local">-</span></div>
<div class="ts-line"><b>UTC</b><span id="ts-ts-utc">-</span></div>
<div class="ts-line"><b>ISO 8601</b><code id="ts-ts-iso">-</code></div>
</div>
<div class="ts-panel">
<h2>${ja ? "日時 → タイムスタンプ" : "Date to timestamp"}</h2>
<label class="ts-label" for="ts-date-input">${ja ? "日時（ローカル時刻として扱います）" : "Date and time (treated as local time)"}</label>
<input id="ts-date-input" class="ts-input" type="datetime-local" step="1">
<button type="button" class="ts-btn" id="ts-date-now">${ja ? "現在時刻を入れる" : "Use current time"}</button>
<div class="ts-line" style="margin-top:12px"><b>${ja ? "秒" : "Seconds"}</b><code id="ts-date-sec">-</code></div>
<div class="ts-line"><b>${ja ? "ミリ秒" : "Milliseconds"}</b><code id="ts-date-ms">-</code></div>
<div class="ts-line"><b>UTC</b><span id="ts-date-utc">-</span></div>
</div>
<p class="ts-note">${ja ? "変換はすべてブラウザ内で行われ、入力内容がサーバーへ送信されることはありません。" : "All conversion happens in your browser; nothing is sent to a server."}</p>
<div class="ts-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>Unixタイムスタンプは、1970年1月1日 00:00:00 UTCからの経過秒数です。ログやAPIのレスポンスに出てくる数値を上の欄に貼ると、人間が読める日時に変換できます。</p>
<ul>
<li>絶対値が10の11乗以上の数値はミリ秒、それ以外は秒として自動判定します。</li>
<li>ローカル時刻はお使いの端末のタイムゾーンで表示します。UTC表示と見比べてください。</li>
<li>逆変換では、日時をローカル時刻として解釈してタイムスタンプ（秒・ミリ秒）を出します。</li>
</ul>` : `
<p>A Unix timestamp is the number of seconds since 1970-01-01 00:00:00 UTC. Paste a number from a log file or an API response into the box above to turn it into a readable date.</p>
<ul>
<li>Values with an absolute size of 10^11 or more are treated as milliseconds; smaller values are treated as seconds.</li>
<li>Local time uses your device's time zone; compare it with the UTC line.</li>
<li>The reverse conversion interprets the date you pick as local time and outputs seconds and milliseconds.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  function pad(n) { return (n < 10 ? "0" : "") + n; }
  function fmtLocal(d) {
    return d.getFullYear() + "-" + pad(d.getMonth() + 1) + "-" + pad(d.getDate()) +
      " " + pad(d.getHours()) + ":" + pad(d.getMinutes()) + ":" + pad(d.getSeconds());
  }
  function fmtUtc(d) {
    return d.getUTCFullYear() + "-" + pad(d.getUTCMonth() + 1) + "-" + pad(d.getUTCDate()) +
      " " + pad(d.getUTCHours()) + ":" + pad(d.getUTCMinutes()) + ":" + pad(d.getUTCSeconds()) + " UTC";
  }
  var nowSec = document.getElementById("ts-now-sec");
  var nowMs = document.getElementById("ts-now-ms");
  var nowLocal = document.getElementById("ts-now-local");
  var nowUtc = document.getElementById("ts-now-utc");
  function tick() {
    var now = new Date();
    nowSec.textContent = Math.floor(now.getTime() / 1000);
    nowMs.textContent = now.getTime();
    nowLocal.textContent = fmtLocal(now);
    nowUtc.textContent = fmtUtc(now);
  }
  tick();
  setInterval(tick, 1000);
  var tsInput = document.getElementById("ts-ts-input");
  var tsError = document.getElementById("ts-ts-error");
  function setTs(unit, local, utc, iso) {
    document.getElementById("ts-ts-unit").textContent = unit;
    document.getElementById("ts-ts-local").textContent = local;
    document.getElementById("ts-ts-utc").textContent = utc;
    document.getElementById("ts-ts-iso").textContent = iso;
  }
  function updateTs() {
    var raw = tsInput.value.trim();
    tsError.style.display = "none";
    if (raw === "") { setTs("-", "-", "-", "-"); return; }
    var num = Number(raw);
    if (num !== num || !isFinite(num)) {
      tsError.textContent = JA ? "数値を入力してください。" : "Please enter a number.";
      tsError.style.display = "block";
      setTs("-", "-", "-", "-");
      return;
    }
    var isMs = Math.abs(num) >= 100000000000;
    var ms = isMs ? num : num * 1000;
    var d = new Date(ms);
    if (d.getTime() !== d.getTime()) {
      tsError.textContent = JA ? "その数値は日時に変換できません。" : "That number cannot be converted to a date.";
      tsError.style.display = "block";
      setTs("-", "-", "-", "-");
      return;
    }
    setTs(
      isMs ? (JA ? "ミリ秒" : "milliseconds") : (JA ? "秒" : "seconds"),
      fmtLocal(d),
      fmtUtc(d),
      d.toISOString()
    );
  }
  tsInput.addEventListener("input", updateTs);
  var dateInput = document.getElementById("ts-date-input");
  function updateDate() {
    var secEl = document.getElementById("ts-date-sec");
    var msEl = document.getElementById("ts-date-ms");
    var utcEl = document.getElementById("ts-date-utc");
    if (!dateInput.value) {
      secEl.textContent = "-"; msEl.textContent = "-"; utcEl.textContent = "-";
      return;
    }
    var d = new Date(dateInput.value);
    if (d.getTime() !== d.getTime()) {
      secEl.textContent = "-"; msEl.textContent = "-"; utcEl.textContent = "-";
      return;
    }
    msEl.textContent = d.getTime();
    secEl.textContent = Math.floor(d.getTime() / 1000);
    utcEl.textContent = fmtUtc(d);
  }
  dateInput.addEventListener("input", updateDate);
  dateInput.addEventListener("change", updateDate);
  document.getElementById("ts-date-now").addEventListener("click", function () {
    var now = new Date();
    dateInput.value = now.getFullYear() + "-" + pad(now.getMonth() + 1) + "-" + pad(now.getDate()) +
      "T" + pad(now.getHours()) + ":" + pad(now.getMinutes()) + ":" + pad(now.getSeconds());
    updateDate();
  });
  updateTs();
  updateDate();
})();
</script>
</div></section>`;
  }
};
