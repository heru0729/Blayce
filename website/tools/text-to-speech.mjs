export default {
  slug: "text-to-speech",
  section: "tools",
  title: { en: "Text to Speech — BLAYCE Tools", ja: "テキスト読み上げ — BLAYCE ツール集" },
  desc: {
    en: "Free text-to-speech tool using your browser's built-in voices. Adjust speed and pitch, pick a voice, and listen instantly.",
    ja: "無料のテキスト読み上げツール。ブラウザ内蔵の音声で読み上げ、速度・ピッチ・音声を選べます。"
  },
  card: {
    en: "Read text aloud with adjustable speed and pitch.",
    ja: "速度・ピッチ調整付きでテキストを読み上げ。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "テキスト読み上げ" : "Text to Speech"}</h1>
<p class="lead">${ja ? "ブラウザ内蔵の音声合成でテキストを読み上げます。インストール不要です。" : "Listen to text read aloud by your browser's built-in speech synthesis. No installation needed."}</p>
<style>
.tt-field{margin:24px 0 16px}
.tt-field label{display:block;margin:0 0 8px;font-size:14px;color:#6b7280}
.tt-area{width:100%;box-sizing:border-box;min-height:170px;padding:12px;font-size:16px;line-height:1.7;color:#1f2937;background:#ffffff;border:1px solid #bfdbfe;border-radius:12px;resize:vertical}
.tt-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:16px;margin-bottom:16px}
.tt-select{width:100%;box-sizing:border-box;min-height:44px;padding:10px 12px;font-size:16px;color:#1f2937;background:#ffffff;border:1px solid #bfdbfe;border-radius:12px}
.tt-range{width:100%;height:32px;accent-color:#2563eb}
.tt-row{display:flex;flex-wrap:wrap;gap:10px;margin-top:8px}
.tt-btn{min-height:44px;padding:10px 20px;font-size:16px;border-radius:999px;border:1px solid #93c5fd;background:#dbeafe;color:#1f2937;cursor:pointer}
.tt-btn:hover{background:#bfdbfe}
.tt-btn-main{background:#2563eb;color:#f3f4f6;font-weight:700;border-color:#2563eb}
.tt-btn-main:hover{background:#2563eb}
.tt-error{display:none;margin-top:14px;padding:12px 16px;border-radius:12px;background:rgba(225,29,72,.12);border:1px solid rgba(225,29,72,.5);color:#be123c;font-size:15px}
.tt-status{margin-top:12px;font-size:14px;color:#6b7280;min-height:20px}
.tt-how{margin-top:40px;color:#4b5563;line-height:1.9}
.tt-how h2{color:#1f2937}
</style>
<div class="tt-field">
  <label for="tt-text">${ja ? "読み上げるテキスト" : "Text to read aloud"} (<span id="tt-count">0</span>${ja ? "文字" : " chars"})</label>
  <textarea id="tt-text" class="tt-area" spellcheck="false" placeholder="${ja ? "読み上げたい文章を入力してください" : "Type or paste the text you want to hear"}">${ja ? "こんにちは。テキスト読み上げツールのテストです。" : "Hello. This is a test of the text to speech tool."}</textarea>
</div>
<div class="tt-grid">
  <div class="tt-field" style="margin:0">
    <label for="tt-voice">${ja ? "音声" : "Voice"}</label>
    <select id="tt-voice" class="tt-select"></select>
  </div>
  <div class="tt-field" style="margin:0">
    <label for="tt-rate">${ja ? "速度" : "Speed"}: <span id="tt-rate-val">1.0</span>x</label>
    <input id="tt-rate" class="tt-range" type="range" min="0.5" max="2" step="0.1" value="1">
  </div>
  <div class="tt-field" style="margin:0">
    <label for="tt-pitch">${ja ? "ピッチ" : "Pitch"}: <span id="tt-pitch-val">1.0</span></label>
    <input id="tt-pitch" class="tt-range" type="range" min="0" max="2" step="0.1" value="1">
  </div>
</div>
<div class="tt-row">
  <button id="tt-speak" class="tt-btn tt-btn-main" type="button">${ja ? "▶ 読み上げ" : "▶ Speak"}</button>
  <button id="tt-pause" class="tt-btn" type="button">${ja ? "一時停止" : "Pause"}</button>
  <button id="tt-resume" class="tt-btn" type="button">${ja ? "再開" : "Resume"}</button>
  <button id="tt-stop" class="tt-btn" type="button">${ja ? "停止" : "Stop"}</button>
</div>
<div id="tt-error" class="tt-error"></div>
<div id="tt-status" class="tt-status"></div>
<div class="tt-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>テキストを入力して「読み上げ」を押すと、ブラウザ内蔵の音声で読み上げます。音声の種類・速度・ピッチは再生前に調整できます。長い文章は文ごとに分割して読み上げるので、途中で止まりにくくなっています。</p>
<ul>
<li>使える音声はOSとブラウザによって異なります。日本語の音声が一覧にない場合は、OSの音声パッケージ追加が必要なことがあります。</li>
<li>読み上げは端末内で処理されます。入力した文章が送信されることはありません（ブラウザによってはオンライン音声を使う場合があります）。</li>
</ul>` : `
<p>Type your text and press Speak to hear it read by your browser's built-in voices. Choose the voice, speed, and pitch before playing. Long text is split into sentences so playback does not stall midway.</p>
<ul>
<li>Available voices depend on your OS and browser. If no voice for your language is listed, you may need to install an OS voice pack.</li>
<li>Speech is synthesized on your device. Your text is not sent anywhere (some browsers may use online voices).</li>
</ul>`}
</div>
<script>
(function(){
var JA = ${ja};
var textEl = document.getElementById("tt-text");
var voiceEl = document.getElementById("tt-voice");
var rateEl = document.getElementById("tt-rate");
var pitchEl = document.getElementById("tt-pitch");
var errorEl = document.getElementById("tt-error");
var statusEl = document.getElementById("tt-status");
var voices = [];

if (!("speechSynthesis" in window)){
  errorEl.textContent = JA
    ? "このブラウザは音声合成（Web Speech API）に対応していません。"
    : "This browser does not support speech synthesis (Web Speech API).";
  errorEl.style.display = "block";
}
function loadVoices(){
  if (!("speechSynthesis" in window)) return;
  voices = window.speechSynthesis.getVoices();
  var current = voiceEl.value;
  voiceEl.innerHTML = "";
  voices.forEach(function(voice, i){
    var opt = document.createElement("option");
    opt.value = String(i);
    opt.textContent = voice.name + " (" + voice.lang + ")";
    voiceEl.appendChild(opt);
  });
  if (current && voices[Number(current)]){
    voiceEl.value = current;
  } else {
    var pref = JA ? "ja" : "en";
    for (var i = 0; i < voices.length; i++){
      if (voices[i].lang && voices[i].lang.toLowerCase().indexOf(pref) === 0){
        voiceEl.value = String(i);
        break;
      }
    }
  }
}
if ("speechSynthesis" in window){
  loadVoices();
  window.speechSynthesis.onvoiceschanged = loadVoices;
}
function updateLabels(){
  document.getElementById("tt-count").textContent = textEl.value.length;
  document.getElementById("tt-rate-val").textContent = Number(rateEl.value).toFixed(1);
  document.getElementById("tt-pitch-val").textContent = Number(pitchEl.value).toFixed(1);
}
[textEl, rateEl, pitchEl].forEach(function(el){ el.addEventListener("input", updateLabels); });
updateLabels();
function splitSentences(text){
  var parts = text.replace(/\\s+/g, " ").match(/[^.!?。！？]+[.!?。！？]*/g) || [];
  return parts.map(function(s){ return s.trim(); }).filter(function(s){ return s.length > 0; });
}
document.getElementById("tt-speak").addEventListener("click", function(){
  if (!("speechSynthesis" in window)) return;
  var text = textEl.value.trim();
  if (!text){
    statusEl.textContent = JA ? "テキストを入力してください。" : "Please enter some text first.";
    return;
  }
  window.speechSynthesis.cancel();
  var voice = voices[Number(voiceEl.value)] || null;
  var sentences = splitSentences(text);
  sentences.forEach(function(sentence, i){
    var utter = new SpeechSynthesisUtterance(sentence);
    if (voice){ utter.voice = voice; utter.lang = voice.lang; }
    utter.rate = Number(rateEl.value);
    utter.pitch = Number(pitchEl.value);
    utter.onend = function(){
      if (i === sentences.length - 1){
        statusEl.textContent = JA ? "読み上げが終わりました。" : "Finished speaking.";
      }
    };
    utter.onerror = function(){
      statusEl.textContent = JA ? "読み上げでエラーが発生しました。" : "Speech playback error.";
    };
    window.speechSynthesis.speak(utter);
  });
  statusEl.textContent = JA ? "読み上げ中…" : "Speaking...";
});
document.getElementById("tt-pause").addEventListener("click", function(){
  if ("speechSynthesis" in window) window.speechSynthesis.pause();
});
document.getElementById("tt-resume").addEventListener("click", function(){
  if ("speechSynthesis" in window) window.speechSynthesis.resume();
});
document.getElementById("tt-stop").addEventListener("click", function(){
  if ("speechSynthesis" in window){
    window.speechSynthesis.cancel();
    statusEl.textContent = JA ? "停止しました。" : "Stopped.";
  }
});
})();
</script>
</div></section>`;
  }
};
