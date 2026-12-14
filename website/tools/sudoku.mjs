export default {
  slug: "sudoku",
  section: "tools",
  title: { en: "Sudoku — BLAYCE Tools", ja: "数独（ナンプレ） — BLAYCE ツール集" },
  desc: {
    en: "Play Sudoku in your browser with three difficulty levels. Puzzles are generated on the spot, with a check button and conflict highlighting. Everything runs in your browser.",
    ja: "ブラウザで遊べる数独（ナンプレ）です。難易度3段階、問題はその場で生成、チェックボタンと矛盾ハイライト付き。処理はすべてブラウザ内で完結します。"
  },
  card: { en: "Generated Sudoku puzzles with a check button.", ja: "その場で生成される数独。チェック機能付き。" },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.su-wrap{max-width:620px;margin:0 auto}.su-back{color:#0284c7;text-decoration:none;font-size:14px}
.su-panel{background:#fff;border:1px solid #e5e7eb;border-radius:16px;padding:24px 20px;margin:18px 0}
.su-controls{display:flex;gap:12px;flex-wrap:wrap;align-items:center;margin-bottom:16px}
.su-select{min-height:48px;padding:10px 14px;border-radius:10px;border:1px solid #e5e7eb;background:#fff;color:#1f2937;font-size:16px}
.su-btn{min-height:48px;padding:12px 22px;border-radius:10px;border:1px solid #7dd3fc;background:#e0f2fe;color:#1f2937;font-size:16px;cursor:pointer}
.su-btn:hover{background:#bae6fd}
.su-board{display:grid;grid-template-columns:repeat(9,1fr);gap:0;max-width:486px;margin:0 auto;border:3px solid #374151}
.su-cell{aspect-ratio:1;border:1px solid #d1d5db;background:#fff;font-size:22px;text-align:center;padding:0;color:#2563eb;min-height:44px;width:100%;box-sizing:border-box}
.su-cell.given{color:#111827;font-weight:700;background:#f3f4f6}
.su-cell.bad{background:#fef2f2;color:#dc2626}
.su-cell.br{border-right:3px solid #374151}.su-cell.bb{border-bottom:3px solid #374151}
.su-msg{font-size:18px;font-weight:700;margin-top:14px;min-height:28px;text-align:center}
.su-how{margin-top:36px;line-height:1.9;color:#374151}.su-how h2{color:#1f2937}
</style>
<div class="su-wrap">
<a class="su-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "数独（ナンプレ）" : "Sudoku"}</h1>
<p class="lead">${ja ? "縦・横・3×3ブロックのそれぞれに1〜9が1回ずつ入るよう、空きマスを埋めてください。" : "Fill the grid so every row, column and 3×3 box contains 1-9 exactly once."}</p>
<div class="su-panel">
<div class="su-controls">
<label for="su-level">${ja ? "難易度" : "Difficulty"}</label>
<select class="su-select" id="su-level">
<option value="easy" selected>${ja ? "初級" : "Easy"}</option>
<option value="normal">${ja ? "中級" : "Normal"}</option>
<option value="hard">${ja ? "上級" : "Hard"}</option>
</select>
<button type="button" class="su-btn" id="su-new">${ja ? "新しい問題" : "New puzzle"}</button>
<button type="button" class="su-btn" id="su-check">${ja ? "チェック" : "Check"}</button>
</div>
<div class="su-board" id="su-board"></div>
<p class="su-msg" id="su-msg"></p>
</div>
<div class="su-how"><h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `<p>空きマスをタップして1〜9の数字を入力します。同じ行・列・ブロックに同じ数字があると赤く表示されます。「チェック」で正解かどうか確認できます。</p>
<ul><li>問題はその場で生成されるため、毎回違う盤面で遊べます。</li>
<li>初級は空きマス約36、中級約46、上級約54です。</li></ul>`
: `<p>Tap an empty cell and enter a digit from 1 to 9. Duplicates in a row, column or box are highlighted in red. Use Check to see if your solution is correct.</p>
<ul><li>Puzzles are generated on the spot, so every game is different.</li>
<li>Easy has about 36 blanks, Normal 46, Hard 54.</li></ul>`}
</div></div>
<script>
(function () {
  var JA = ${ja};
  var BLANKS = { easy: 36, normal: 46, hard: 54 };
  var levelSel = document.getElementById("su-level");
  var board = document.getElementById("su-board");
  var msg = document.getElementById("su-msg");
  var newBtn = document.getElementById("su-new");
  var checkBtn = document.getElementById("su-check");
  var solution = [], given = [];
  function shuffle(arr) {
    for (var i = arr.length - 1; i > 0; i--) {
      var j = Math.floor(Math.random() * (i + 1));
      var t = arr[i]; arr[i] = arr[j]; arr[j] = t;
    }
    return arr;
  }
  function valid(grid, pos, num) {
    var x = pos % 9, y = Math.floor(pos / 9);
    for (var i = 0; i < 9; i++) {
      if (grid[y * 9 + i] === num || grid[i * 9 + x] === num) return false;
    }
    var bx = Math.floor(x / 3) * 3, by = Math.floor(y / 3) * 3;
    for (var dy = 0; dy < 3; dy++) for (var dx = 0; dx < 3; dx++) {
      if (grid[(by + dy) * 9 + bx + dx] === num) return false;
    }
    return true;
  }
  function fill(grid, pos) {
    if (pos === 81) return true;
    var nums = shuffle([1,2,3,4,5,6,7,8,9]);
    for (var k = 0; k < 9; k++) {
      if (valid(grid, pos, nums[k])) {
        grid[pos] = nums[k];
        if (fill(grid, pos + 1)) return true;
        grid[pos] = 0;
      }
    }
    return false;
  }
  function generate() {
    solution = new Array(81).fill(0);
    fill(solution, 0);
    var puzzle = solution.slice();
    var order = shuffle(Array.from({ length: 81 }, function (_, i) { return i; }));
    var blanks = BLANKS[levelSel.value];
    for (var k = 0; k < blanks; k++) puzzle[order[k]] = 0;
    given = puzzle.map(function (v) { return v !== 0; });
    board.innerHTML = "";
    msg.textContent = "";
    puzzle.forEach(function (value, i) {
      var input = document.createElement("input");
      input.className = "su-cell" + (given[i] ? " given" : "");
      if (i % 9 === 2 || i % 9 === 5) input.classList.add("br");
      if (Math.floor(i / 9) === 2 || Math.floor(i / 9) === 5) input.classList.add("bb");
      input.inputMode = "numeric";
      input.maxLength = 1;
      input.value = value === 0 ? "" : String(value);
      input.readOnly = given[i];
      input.setAttribute("aria-label", (JA ? "マス" : "Cell") + " " + (i + 1));
      input.addEventListener("input", function () {
        input.value = input.value.replace(/[^1-9]/g, "").slice(-1);
        highlight();
      });
      board.appendChild(input);
    });
  }
  function currentGrid() {
    return Array.from(board.children).map(function (input) {
      return input.value === "" ? 0 : parseInt(input.value, 10);
    });
  }
  function highlight() {
    var grid = currentGrid();
    Array.from(board.children).forEach(function (input, i) {
      var bad = false;
      if (grid[i] !== 0) {
        grid[i] = 0;
        bad = !valid(grid, i, parseInt(input.value, 10));
        grid[i] = parseInt(input.value, 10);
      }
      input.classList.toggle("bad", bad);
    });
  }
  checkBtn.addEventListener("click", function () {
    var grid = currentGrid();
    if (grid.indexOf(0) !== -1) {
      msg.style.color = "#92400e";
      msg.textContent = JA ? "まだ空きマスがあります。" : "There are still empty cells.";
      return;
    }
    var correct = grid.every(function (v, i) { return v === solution[i]; });
    msg.style.color = correct ? "#166534" : "#dc2626";
    msg.textContent = correct
      ? (JA ? "正解です！おめでとうございます。" : "Correct! Well done.")
      : (JA ? "どこか間違っています。赤いマスを確認してください。" : "Something is wrong. Check the red cells.");
    highlight();
  });
  newBtn.addEventListener("click", generate);
  levelSel.addEventListener("change", generate);
  generate();
})();
</script>
</div></section>`;
  }
};
