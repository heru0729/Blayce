export default {
  slug: "voice-recorder",
  section: "tools",
  title: { en: "Voice Recorder — BLAYCE Tools", ja: "ボイスレコーダー — BLAYCE ツール集" },
  desc: {
    en: "Free online voice recorder. Record from your microphone, play it back, and download as WAV or WebM. Audio never leaves your device.",
    ja: "無料のボイスレコーダー。マイクで録音して再生、WAV/WebMで保存できます。音声が端末の外に出ることはありません。"
  },
  card: {
    en: "Record your voice and download it as WAV or WebM.",
    ja: "マイク録音してWAV/WebMで保存。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "ボイスレコーダー" : "Voice Recorder"}</h1>
<p class="lead">${ja ? "マイクで録音して、その場で再生・保存。音声は端末の外に送信されません。" : "Record from your microphone, play it back, and save the file. Audio never leaves your device."}</p>
<style>
.vr-panel{margin-top:24px;padding:28px 20px;text-align:center;border:1px solid #bfdbfe;border-radius:16px;background:#ffffff}
.vr-time{font-size:44px;font-weight:700;color:#1f2937;font-variant-numeric:tabular-nums}
.vr-state{margin-top:6px;font-size:15px;color:#6b7280;min-height:22px}
.vr-dot{display:inline-block;width:12px;height:12px;border-radius:50%;background:#d1d5db;margin-right:8px;vertical-align:middle}
.vr-dot.vr-rec{background:#e11d48;animation:vr-blink 1s infinite}
@keyframes vr-blink{50%{opacity:.25}}
.vr-row{display:flex;flex-wrap:wrap;gap:10px;justify-content:center;margin-top:20px}
.vr-btn{min-height:44px;padding:10px 22px;font-size:16px;border-radius:999px;border:1px solid #93c5fd;background:#dbeafe;color:#1f2937;cursor:pointer}
.vr-btn:hover{background:#bfdbfe}
.vr-btn-main{background:#e11d48;color:#ffffff;font-weight:700;border-color:#e11d48}
.vr-btn-main:hover{background:#be123c}
.vr-btn:disabled{opacity:.45;cursor:not-allowed}
.vr-audio{width:100%;margin-top:20px;display:none}
.vr-error{display:none;margin-top:14px;padding:12px 16px;border-radius:12px;background:rgba(225,29,72,.12);border:1px solid rgba(225,29,72,.5);color:#be123c;font-size:15px}
.vr-how{margin-top:40px;color:#4b5563;line-height:1.9}
.vr-how h2{color:#1f2937}
</style>
<div class="vr-panel">
  <div class="vr-time" id="vr-time">00:00</div>
  <div class="vr-state"><span id="vr-dot" class="vr-dot"></span><span id="vr-state">${ja ? "録音ボタンを押すとマイクの許可を求められます" : "Press record and allow microphone access"}</span></div>
  <div class="vr-row">
    <button id="vr-record" class="vr-btn vr-btn-main" type="button">${ja ? "● 録音開始" : "● Start recording"}</button>
    <button id="vr-stop" class="vr-btn" type="button" disabled>${ja ? "■ 停止" : "■ Stop"}</button>
  </div>
  <audio id="vr-audio" class="vr-audio" controls></audio>
  <div class="vr-row">
    <button id="vr-save-wav" class="vr-btn" type="button" disabled>${ja ? "WAVで保存" : "Save as WAV"}</button>
    <button id="vr-save-webm" class="vr-btn" type="button" disabled>${ja ? "WebMで保存" : "Save as WebM"}</button>
  </div>
</div>
<div id="vr-error" class="vr-error"></div>
<div class="vr-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>「録音開始」を押してマイクの使用を許可すると録音が始まります。「停止」を押すと再生プレーヤーが表示され、WAVまたはWebM形式で保存できます。</p>
<ul>
<li>録音データはブラウザ内でのみ処理され、サーバーに送信されることはありません。</li>
<li>WAVは無圧縮でファイルサイズが大きくなりますが、ほとんどのソフトで開けます。WebMは圧縮形式で軽量です。</li>
<li>マイクが使えない場合は、ブラウザのサイト設定でマイク許可が有効か、他のアプリがマイクを使っていないか確認してください。</li>
</ul>` : `
<p>Press "Start recording" and allow microphone access. When you stop, a player appears and you can save the recording as WAV or WebM.</p>
<ul>
<li>Audio is processed only in your browser and is never sent to a server.</li>
<li>WAV is uncompressed and larger, but opens almost everywhere. WebM is compressed and lightweight.</li>
<li>If the microphone does not work, check that mic permission is allowed in your browser site settings and that no other app is using it.</li>
</ul>`}
</div>
<script>
(function(){
var JA = ${ja};
var recordBtn = document.getElementById("vr-record");
var stopBtn = document.getElementById("vr-stop");
var saveWavBtn = document.getElementById("vr-save-wav");
var saveWebmBtn = document.getElementById("vr-save-webm");
var timeEl = document.getElementById("vr-time");
var stateEl = document.getElementById("vr-state");
var dotEl = document.getElementById("vr-dot");
var audioEl = document.getElementById("vr-audio");
var errorEl = document.getElementById("vr-error");
var recorder = null;
var stream = null;
var chunks = [];
var blob = null;
var startedAt = 0;
var timerId = 0;

function fmt(ms){
  var sec = Math.floor(ms / 1000);
  var m = String(Math.floor(sec / 60)).padStart(2, "0");
  var s = String(sec % 60).padStart(2, "0");
  return m + ":" + s;
}
function showError(msg){
  errorEl.textContent = msg;
  errorEl.style.display = "block";
}
recordBtn.addEventListener("click", function(){
  errorEl.style.display = "none";
  if (!navigator.mediaDevices || !navigator.mediaDevices.getUserMedia || !window.MediaRecorder){
    showError(JA
      ? "このブラウザはマイク録音（MediaRecorder）に対応していません。"
      : "This browser does not support microphone recording (MediaRecorder).");
    return;
  }
  navigator.mediaDevices.getUserMedia({ audio: true }).then(function(s){
    stream = s;
    chunks = [];
    recorder = new MediaRecorder(s);
    recorder.ondataavailable = function(e){
      if (e.data && e.data.size > 0) chunks.push(e.data);
    };
    recorder.onstop = function(){
      blob = new Blob(chunks, { type: recorder.mimeType || "audio/webm" });
      audioEl.src = URL.createObjectURL(blob);
      audioEl.style.display = "block";
      saveWavBtn.disabled = false;
      saveWebmBtn.disabled = false;
      stateEl.textContent = JA
        ? "録音完了（" + Math.round(blob.size / 1024) + " KB）。再生・保存できます。"
        : "Recording finished (" + Math.round(blob.size / 1024) + " KB). Play it back or save it.";
      if (stream) stream.getTracks().forEach(function(t){ t.stop(); });
    };
    recorder.start();
    startedAt = Date.now();
    timeEl.textContent = "00:00";
    timerId = setInterval(function(){ timeEl.textContent = fmt(Date.now() - startedAt); }, 250);
    recordBtn.disabled = true;
    stopBtn.disabled = false;
    dotEl.classList.add("vr-rec");
    stateEl.textContent = JA ? "録音中…" : "Recording...";
  }, function(err){
    var denied = err && (err.name === "NotAllowedError" || err.name === "SecurityError");
    showError(denied
      ? (JA ? "マイクの使用が許可されませんでした。ブラウザのサイト設定でマイクを許可してから再度お試しください。"
            : "Microphone access was denied. Allow the microphone in your browser site settings and try again.")
      : (JA ? "マイクを開始できませんでした。他のアプリが使用中でないか確認してください。"
            : "Could not start the microphone. Check that no other app is using it."));
  });
});
stopBtn.addEventListener("click", function(){
  if (recorder && recorder.state !== "inactive") recorder.stop();
  clearInterval(timerId);
  recordBtn.disabled = false;
  stopBtn.disabled = true;
  dotEl.classList.remove("vr-rec");
});
function download(url, name){
  var a = document.createElement("a");
  a.href = url;
  a.download = name;
  document.body.appendChild(a);
  a.click();
  a.remove();
}
saveWebmBtn.addEventListener("click", function(){
  if (!blob) return;
  var url = URL.createObjectURL(blob);
  download(url, "recording.webm");
  setTimeout(function(){ URL.revokeObjectURL(url); }, 4000);
});
function encodeWav(audioBuffer){
  var channels = Math.min(2, audioBuffer.numberOfChannels);
  var rate = audioBuffer.sampleRate;
  var frames = audioBuffer.length;
  var bytesPerSample = 2;
  var blockAlign = channels * bytesPerSample;
  var dataSize = frames * blockAlign;
  var buffer = new ArrayBuffer(44 + dataSize);
  var view = new DataView(buffer);
  function writeStr(offset, str){
    for (var i = 0; i < str.length; i++) view.setUint8(offset + i, str.charCodeAt(i));
  }
  writeStr(0, "RIFF");
  view.setUint32(4, 36 + dataSize, true);
  writeStr(8, "WAVE");
  writeStr(12, "fmt ");
  view.setUint32(16, 16, true);
  view.setUint16(20, 1, true);
  view.setUint16(22, channels, true);
  view.setUint32(24, rate, true);
  view.setUint32(28, rate * blockAlign, true);
  view.setUint16(32, blockAlign, true);
  view.setUint16(34, 16, true);
  writeStr(36, "data");
  view.setUint32(40, dataSize, true);
  var channelData = [];
  for (var c = 0; c < channels; c++) channelData.push(audioBuffer.getChannelData(c));
  var offset = 44;
  for (var i = 0; i < frames; i++){
    for (var ch = 0; ch < channels; ch++){
      var sample = Math.max(-1, Math.min(1, channelData[ch][i]));
      view.setInt16(offset, sample < 0 ? sample * 0x8000 : sample * 0x7FFF, true);
      offset += 2;
    }
  }
  return new Blob([buffer], { type: "audio/wav" });
}
saveWavBtn.addEventListener("click", function(){
  if (!blob) return;
  saveWavBtn.disabled = true;
  blob.arrayBuffer().then(function(buf){
    var AC = window.AudioContext || window.webkitAudioContext;
    var ac = new AC();
    return ac.decodeAudioData(buf).then(function(audioBuffer){
      var wav = encodeWav(audioBuffer);
      var url = URL.createObjectURL(wav);
      download(url, "recording.wav");
      setTimeout(function(){ URL.revokeObjectURL(url); }, 4000);
      ac.close();
    });
  }).catch(function(){
    showError(JA ? "WAVへの変換に失敗しました。WebMで保存してください。" : "WAV conversion failed. Please save as WebM instead.");
  }).then(function(){ saveWavBtn.disabled = false; });
});
})();
</script>
</div></section>`;
  }
};
