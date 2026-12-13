export default {
  slug: "dummy-text",
  section: "tools",
  title: { en: "Dummy Text Generator — BLAYCE Tools", ja: "ダミーテキスト生成 — BLAYCE ツール集" },
  desc: {
    en: "Generate Japanese dummy text and Lorem ipsum by character count or paragraph count, for layouts and mockups. Copy with one click.",
    ja: "レイアウトやモックアップ用のダミーテキストを、文字数・段落数を指定して生成します。日本語文とLorem ipsumに対応し、ワンクリックでコピーできます。"
  },
  card: {
    en: "Japanese dummy text and Lorem ipsum by length or paragraphs.",
    ja: "文字数・段落数を指定して日本語ダミー文とLorem ipsumを生成します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.dt-wrap{max-width:860px;margin:0 auto}
.dt-back{color:#0284c7;text-decoration:none;font-size:14px}
.dt-panel{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:18px;margin:18px 0}
.dt-panel label{display:block;color:#6b7280;font-size:14px;margin-bottom:8px}
.dt-row{display:flex;gap:14px;flex-wrap:wrap;align-items:end;margin:14px 0}
.dt-field{display:flex;flex-direction:column;gap:6px}
.dt-field label{margin:0}
.dt-select,.dt-num{min-height:44px;padding:8px 12px;border-radius:10px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px}
.dt-num{width:130px;box-sizing:border-box}
.dt-area{width:100%;box-sizing:border-box;min-height:220px;padding:12px 14px;border-radius:10px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px;line-height:1.8;resize:vertical}
.dt-area:focus{outline:2px solid #2563eb;outline-offset:2px}
.dt-btn{min-height:44px;padding:10px 20px;border-radius:10px;border:1px solid #2563eb;background:#2563eb;color:#ffffff;font-size:15px;cursor:pointer}
.dt-btn:hover{background:#1d4ed8}
.dt-btn-sub{background:#ffffff;color:#2563eb}
.dt-btn-sub:hover{background:#eff6ff}
.dt-note{color:#6b7280;font-size:14px;line-height:1.8}
.dt-how{margin-top:36px;line-height:1.9;color:#374151}
.dt-how h2{color:#1f2937}
</style>
<div class="dt-wrap">
<a class="dt-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "ダミーテキスト生成" : "Dummy Text Generator"}</h1>
<p class="lead">${ja ? "レイアウト確認用のダミーテキストを、文字数または段落数を指定して生成します。日本語文とLorem ipsumが選べます。" : "Generate placeholder text for layouts and mockups, by character count or paragraph count. Choose Japanese text or Lorem ipsum."}</p>
<div class="dt-panel">
<div class="dt-row">
<div class="dt-field">
<label for="dt-kind">${ja ? "種類" : "Type"}</label>
<select id="dt-kind" class="dt-select">
<option value="ja" ${ja ? "selected" : ""}>${ja ? "日本語ダミー文" : "Japanese dummy text"}</option>
<option value="lorem" ${ja ? "" : "selected"}>Lorem ipsum</option>
</select>
</div>
<div class="dt-field">
<label for="dt-mode">${ja ? "指定方法" : "Specify by"}</label>
<select id="dt-mode" class="dt-select">
<option value="chars">${ja ? "文字数" : "Characters"}</option>
<option value="paras">${ja ? "段落数" : "Paragraphs"}</option>
</select>
</div>
<div class="dt-field">
<label for="dt-amount" id="dt-amount-label">${ja ? "文字数" : "Characters"}</label>
<input type="number" id="dt-amount" class="dt-num" value="400" min="1" max="100000">
</div>
<button type="button" class="dt-btn" id="dt-gen">${ja ? "生成する" : "Generate"}</button>
</div>
<label for="dt-output">${ja ? "生成結果" : "Result"}</label>
<textarea id="dt-output" class="dt-area" spellcheck="false"></textarea>
<div class="dt-row">
<button type="button" class="dt-btn dt-btn-sub" id="dt-copy">${ja ? "コピー" : "Copy"}</button>
<span class="dt-note" id="dt-status"></span>
</div>
</div>
<div class="dt-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>種類（日本語ダミー文／Lorem ipsum）と、文字数または段落数を指定して「生成する」を押すだけです。Webサイトや印刷物のレイアウト確認、フォントの見え方チェックなどに使えます。</p>
<ul>
<li>日本語ダミー文は、明治の文豪風の定型文をランダムに組み合わせて生成します。実際の文章の代わりに置くことで、行間や文字量の印象を確認できます。</li>
<li>文字数指定では、指定した文字数ちょうど（句読点・改行を含む）で切り取ります。段落数指定では1段落あたり3〜6文を生成します。</li>
<li>「生成する」を押すたびに組み合わせが変わります。気に入った文章はコピーしてお使いください。</li>
<li>生成はブラウザの中だけで行われ、サーバーへ送信されることは一切ありません。</li>
</ul>` : `
<p>Pick a type (Japanese dummy text or Lorem ipsum), specify a character or paragraph count, and press Generate. Handy for checking layouts, line spacing and font rendering in websites and print mockups.</p>
<ul>
<li>Japanese dummy text combines classic-style stock sentences at random, so you can judge text volume and rhythm realistically.</li>
<li>Character mode trims to exactly the requested length (including punctuation and line breaks). Paragraph mode generates 3–6 sentences per paragraph.</li>
<li>Every press of Generate produces a new combination. Copy the result to use it.</li>
<li>Generation happens only inside your browser; nothing is sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var kindSel = document.getElementById("dt-kind");
  var modeSel = document.getElementById("dt-mode");
  var amount = document.getElementById("dt-amount");
  var amountLabel = document.getElementById("dt-amount-label");
  var output = document.getElementById("dt-output");
  var status = document.getElementById("dt-status");
  var JA_SENTENCES = [
    "吾輩は猫である。名前はまだ無い。",
    "どこで生れたかとんと見当がつかぬ。",
    "何でも薄暗いじめじめした所でニャーニャー泣いていた事だけは記憶している。",
    "吾輩はここで始めて人間というものを見た。",
    "しかもあとで聞くとそれは書生という人間中で一番獰悪な種族であったそうだ。",
    "この書生というのは時々我々を捕えて煮て食うという話である。",
    "しかしその当時は何という考もなかったから別段恐しいとも思わなかった。",
    "ただ彼の掌に載せられてスーと持ち上げられた時何だかフワフワした感じがあったばかりである。",
    "掌の上で少し落ちついて書生の顔を見たのがいわゆる人間というものの見始であろう。",
    "この時妙なものだと思った感じが今でも残っている。",
    "第一毛をもって装飾されべきはずの顔がつるつるしてまるで薬缶だ。",
    "その後猫にもだいぶ逢ったがこんな片輪には一度も出会わした事がない。",
    "のみならず顔の真中があまりに突起している。",
    "そうしてその穴の中から時々ぷうぷうと煙を吹く。",
    "どうも咽せぽくて実に弱った。",
    "これが人間の飲む煙草というものである事はようやくこの頃知った。",
    "この書生の掌の裏でしばらくはよい心持に坐っておったが、しばらくすると非常な速力で運転し始めた。",
    "書生が動くのか自分だけが動くのか分らない。",
    "何だか無暗に眼が廻る。",
    "胸が悪くなる。",
    "到底助からないと思っていると、どさりと音がして眼から火が出た。",
    "それまでは記憶しているがあとは何の事やら幾ら考え出そうとしても分らない。",
    "ふと気が付いて見ると書生はいない。",
    "たくさんいた兄弟が一疋も見えぬ。",
    "肝心の母親さえ姿を隠してしまった。",
    "その上今までの所とは違って無暗に明るい。",
    "眼を明いていられぬ位だ。",
    "はてな何でも容子が変だと思いながら、そろそろ這い出して見ると非常に痛い。",
    "吾輩は藁の上から急に笹原の中へ棄てられたのである。",
    "ようやくの思いで笹原の中から這い出した。",
    "これから先の事はまたの機会に譲る事にしよう。",
    "人間というものは、実に気まぐれな動物である。",
    "朝には機嫌がよくても、昼にはもう不機嫌になっている。",
    "主人の書斎はいつも本の山で、足の踏み場もないほどである。",
    "窓の外では雀が騒ぎ、遠くで汽車の汽笛が聞こえる。",
    "昼寝の心地よさは、猫にしか分からぬ贅沢であろう。",
    "秋の夕暮れは、ことに寂しさが身にしみる。",
    "雨の音を聞きながら、吾輩は縁側で丸くなっていた。",
    "台所からは焼き魚の匂いが漂ってくる。",
    "人間の言葉は便利なようで、存外不自由なものである。",
    "考えてみれば、名前などというものは無くても困らぬ。",
    "しかし人間は、何にでも名前を付けなければ気が済まぬらしい。",
    "庭の梅の木に、今年も白い花が咲いた。",
    "月明かりの下で、吾輩は静かに眼を閉じた。",
    "世の中は広いようで、存外狭いものである。",
    "縁側に腰を下ろして、ぼんやりと空を眺める午後であった。",
    "時計の針の音だけが、静かな部屋に響いている。",
    "猫の身にも、物思いに耽る夜はあるものだ。"
  ];
  var LOREM_WORDS = ("lorem ipsum dolor sit amet consectetur adipiscing elit sed do eiusmod tempor incididunt ut labore et dolore magna aliqua enim ad minim veniam quis nostrud exercitation ullamco laboris nisi aliquip ex ea commodo consequat duis aute irure in reprehenderit voluptate velit esse cillum fugiat nulla pariatur excepteur sint occaecat cupidatat non proident sunt culpa qui officia deserunt mollit anim id est laborum perspiciatis unde omnis iste natus error voluptatem accusantium doloremque laudantium totam rem aperiam eaque ipsa quae ab illo inventore veritatis quasi architecto beatae vitae dicta sunt explicabo nemo enim ipsam voluptatem quia voluptas aspernatur odit aut fugit consequuntur magni dolores eos qui ratione sequi nesciunt neque porro quisquam dolorem numquam eius modi tempora incidunt magnam quaerat").split(" ");
  function rand(n) { return Math.floor(Math.random() * n); }
  function pick(arr) { return arr[rand(arr.length)]; }
  function jaParagraph() {
    var count = 3 + rand(4), parts = [], i;
    for (i = 0; i < count; i++) { parts.push(pick(JA_SENTENCES)); }
    return parts.join("");
  }
  function loremSentence(first) {
    var count = 5 + rand(10), words = [], i;
    for (i = 0; i < count; i++) { words.push(pick(LOREM_WORDS)); }
    if (first) { words = ["Lorem", "ipsum", "dolor", "sit", "amet"].concat(words.slice(5)); }
    var s = words.join(" ");
    return s.charAt(0).toUpperCase() + s.slice(1) + ".";
  }
  function loremParagraph(first) {
    var count = 3 + rand(4), parts = [], i;
    for (i = 0; i < count; i++) { parts.push(loremSentence(first && i === 0)); }
    return parts.join(" ");
  }
  function generate() {
    var kind = kindSel.value, mode = modeSel.value;
    var n = Math.floor(Number(amount.value));
    if (!(n >= 1)) { n = 1; }
    if (mode === "paras") {
      if (n > 200) { n = 200; }
      var paras = [], i;
      for (i = 0; i < n; i++) {
        paras.push(kind === "ja" ? jaParagraph() : loremParagraph(i === 0));
      }
      output.value = paras.join("\\n\\n");
    } else {
      if (n > 100000) { n = 100000; }
      var text = "";
      while (text.length < n) {
        var p = kind === "ja" ? jaParagraph() : loremParagraph(text === "");
        text += (text ? "\\n\\n" : "") + p;
      }
      output.value = text.slice(0, n);
    }
    status.textContent = JA
      ? output.value.length.toLocaleString("ja-JP") + "文字を生成しました。"
      : "Generated " + output.value.length.toLocaleString("en-US") + " characters.";
  }
  function syncLabel() {
    amountLabel.textContent = modeSel.value === "paras"
      ? (JA ? "段落数" : "Paragraphs")
      : (JA ? "文字数" : "Characters");
    if (modeSel.value === "paras" && Number(amount.value) > 200) { amount.value = 5; }
    if (modeSel.value === "chars" && Number(amount.value) < 50) { amount.value = 400; }
  }
  modeSel.addEventListener("change", syncLabel);
  document.getElementById("dt-gen").addEventListener("click", generate);
  document.getElementById("dt-copy").addEventListener("click", function () {
    if (!output.value) { return; }
    function done() { status.textContent = JA ? "コピーしました。" : "Copied."; }
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(output.value).then(done, function () {
        output.select(); document.execCommand("copy"); done();
      });
    } else {
      output.select(); document.execCommand("copy"); done();
    }
  });
  syncLabel();
  generate();
})();
</script>
</div></section>`;
  }
};
