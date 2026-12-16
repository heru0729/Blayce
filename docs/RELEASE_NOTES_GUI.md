# NEXUS v1.2.0

## English

NEXUS v1.2.0 builds on v1.1.1 with model-switching, GUI, and reply
quality fixes found in real use. Switching between two 7B models no
longer leaves the new model mostly on CPU, the GUI model selector
lists every installed model, DeepSeek-style think output is folded
away, and replies follow the conversation instead of reciting the
system prompt. Your models, conversations, and settings under
`%LOCALAPPDATA%\NEXUS` are preserved across the upgrade.

### What's new

- **Model switching frees VRAM first**: previously the new model was
  loaded while the previous engine was still alive, so switching
  from one 7B model to another left only the leftover VRAM for the
  new model — on an 8 GB card a DeepSeek-R1-Distill-Qwen-7B switch
  could end up with only 5 of 28 layers on GPU and the rest on CPU,
  which made generation several times slower. The previous model is
  now unloaded before the new one loads, so the new model gets the
  full GPU placement it would get on a fresh start. The trade-off:
  during a switch no model is loaded, and if the new load fails the
  GUI shows the error with no model loaded (you can load again from
  the selector). GPU placement details (heap, reserve, usable
  budget, per-layer cost, chosen layer count) are now always written
  to the server log for diagnosis.
- **Installed models in the top selector**: the model selector at
  the top of the GUI now lists every installed model. The loaded
  model is marked as in use; picking another installed model starts
  loading it right there, with progress and cancel. CPU-only models
  (Gemma 2 / Phi-3.5) and unsupported models are labelled as such.
- **Think output folded**: DeepSeek-R1-style reasoning is separated
  from the answer into a collapsible "thinking process" section —
  open while generating, closed when done. Copy, reply-quote, and
  the history sent on the next turn contain only the answer text.
- **Message actions**: user messages gain resend (replaces that
  point onward with a fresh reply), reply (quotes the message into
  the input box), copy, and delete. Assistant messages gain
  regenerate, reply, copy, and delete. Actions are disabled while
  generating.
- **Connection status no longer sticks**: the status refresh ran
  six follow-up requests with no timeout, in series, and only
  redrew the connection badge after all of them finished — one hung
  request froze the badge on "unconnected" and blocked every later
  check, even though chat itself worked. Follow-up requests now
  have 5-second timeouts and run in parallel, the badge redraws as
  soon as the health check answers, and a recent successful API
  call keeps the status connected through a transient health
  failure.
- **Replies follow the conversation**: the default system prompt
  had accumulated so many clauses that smaller models recited them
  back instead of answering. It is now short ("You are NEXUS, a
  helpful local AI assistant. Reply in the user's language, briefly
  and directly."). Server sampling defaults are unified with the
  GUI/engine defaults: top_p 0.95, top_k 40, and a repetition
  penalty of 1.1 (send 1.0 in a request to disable it).
- **Installer update choice**: when an older version is installed,
  the installer maintenance page now offers **Update (v-old to
  v-new)** as the default choice, alongside repair / modify /
  uninstall. When a newer version is installed, it warns that
  proceeding is a downgrade and defaults to the file-safe modify
  option.

### Carried over from v1.1.x and v1.0.0

- Installer maintenance mode (repair / modify / uninstall over an
  existing install), server listening before the remembered model
  loads, flushed server log, exclusive bind on Windows, tray
  auto-restart with an open-log menu item, and GUI connection
  diagnostics.
- GUI update check (once after startup, dismissible banner, can be
  turned off in Settings), light GUI theme matching the BLAYCE site,
  and the "nexus-server unreachable" banner fix.
- Resumable model downloads with automatic retry, speed/ETA display,
  and a free-disk-space check before starting.
- Tray-resident app and `NEXUS-Setup.exe` installer (no administrator
  rights; SmartScreen may warn because the installer is not
  code-signed — choose "More info", then "Run anyway").
- One-click startup, last-model auto-reload, 10-model catalog with
  one-click download, installed-model list.
- llama / qwen2 on Vulkan; Gemma 2 / Phi-3.5 on CPU;
  DeepSeek-R1-Distill-Qwen support; default context cap 8192 with
  GUI decode tok/s and time-to-first-token display.

### Your data

- Models (`%LOCALAPPDATA%\NEXUS\models`), saved conversations
  (`%LOCALAPPDATA%\NEXUS\conversations`), and settings
  (`%LOCALAPPDATA%\NEXUS\preferences.ini`) are unchanged and are kept on
  upgrade, repair, modify, and uninstall by default.
- GUI conversations and settings are stored in the browser's
  localStorage.
- Model weights are not bundled; download them from the GUI catalog or
  place a compatible GGUF file in the model folder.

### Requirements

- Windows 11 x64 (the packaged release), with either the CPU backend
  or a compatible Vulkan device and driver.
- A modern browser on the same PC (the server binds to localhost by
  default).
- Internet access for catalog downloads and the optional update
  check. Linux is covered by CPU builds and CI tests but has no
  official package in this release. CUDA / HIP / Metal / ARM64 /
  multi-GPU are out of scope for v1.2.0.

### Security and privacy

- Inference runs entirely locally; no cloud account is needed.
- Catalog downloads come only from the built-in catalog entries, are
  fetched over HTTPS, and are verified against the catalog SHA-256
  before use.
- The update check sends a single request to the GitHub API and can
  be disabled in Settings.
- GUI static files are served without an API key so the page can
  load; API routes keep their existing authentication (`--api-key`).
- Keep the API server on localhost unless you deliberately configure
  authentication and a safe network setup.
- The server never executes model-generated tool calls automatically.

### Known limitations

- Gemma 2 and Phi-3.5 run on CPU only, and their generation quality
  with the catalog files is still being validated on real hardware.
  For Phi-3.5, starting with a smaller context (for example
  `--context 4096`) is recommended.
- The model-switch unload, the installer update choice, and the new
  GUI message actions have passed automated tests and CI, but final
  confirmation on a real Windows machine (switching between two 7B
  models and checking GPU layer counts and tok/s in the log, running
  the built installer over an older version) is still in progress.
  Large-vocabulary models (DeepSeek-R1-Distill-Qwen, Qwen2.5) still
  read logits back to the CPU for sampling; GPU sampling for large
  vocabularies is future work.
- Session rename, in-session backend switching, and MCP / log
  management in the GUI are not yet available.
- The GUI runs in the browser; the tray app is a launcher and status
  menu, not a separate chat window.

### Assets

- `NEXUS-Setup.exe` — Windows x64 installer (tray app included)
- `NEXUS-windows-x64.zip` — Windows x64 package (GUI and tray app included)
- `checksums.txt` — SHA-256 checksums
- `RELEASE_NOTES.md` — these notes

---

## 日本語

NEXUS v1.2.0 は v1.1.1 の上に、実使用で見つかったモデル切替・GUI・
応答品質の問題修正を積んだリリースです。7Bモデル同士を切り替えても
新モデルが大半CPU実行になることはなくなり、GUIのモデル選択欄には
インストール済みモデルが全部並び、DeepSeek系の思考過程は折りたたみ
表示に分離され、応答はシステムプロンプトの復唱ではなく会話に沿う
ようになりました。`%LOCALAPPDATA%\NEXUS` のモデル・会話・設定は
アップグレードでも保持されます。

### 新しい内容

- **モデル切替時に先にVRAMを解放**：従来は旧エンジンが生きている
  状態で新モデルをロードしていたため、7Bモデル同士の切替では残りの
  VRAMしか使えず、8GBカードではDeepSeek-R1-Distill-Qwen-7Bへの切替で
  GPUに5/28層しか載らず残りがCPU実行になり、生成が数倍遅くなる
  ことがありました。旧モデルを先に解放するよう変更したので、新モデルは
  起動直後と同じフルGPU配置になります。トレードオフとして、切替中は
  モデル未ロード状態になり、新モデルの読み込みに失敗した場合はGUIに
  エラーを表示して未ロードのままになります（選択欄から再読み込み
  できます）。GPU配置の内訳（ヒープ・reserve・使用可能予算・1層あたり
  のコスト・選択層数）は診断用に常時サーバーログへ出力されます。
- **上部選択欄にインストール済みモデル全部**：GUI上部のモデル選択欄に
  インストール済みモデルが全部表示されます。読み込み中のモデルには
  「使用中」表示が付き、別のインストール済みモデルを選ぶとその場で
  読み込みが始まります（進捗・キャンセル付き）。CPUのみのモデル
  （Gemma 2 / Phi-3.5）や推論未対応モデルはその旨を表示します。
- **思考過程の折りたたみ**：DeepSeek-R1系の思考過程を回答本文から
  分離し、「思考過程」の折りたたみセクションに表示します。生成中は
  開いた状態、完了後は閉じた状態が既定です。コピー・返信引用・
  次ターンへ送る履歴には回答本文のみが含まれます。
- **メッセージ操作**：ユーザーメッセージに再送信（その位置以降を
  置き換えて新しい応答を取得）、返信（引用を入力欄へ差し込み）、
  コピー、削除を追加。アシスタントメッセージには再生成、返信、
  コピー、削除を追加しました。生成中は操作ボタンが無効化されます。
- **接続表示が固まらない**：状態確認は後続の6リクエストをタイム
  アウト無しで直列実行し、全部終わってから接続バッジを描画していた
  ため、1つでも詰まるとバッジが「未接続」のまま固まり、以降の定期
  確認も全部止まっていました（チャット自体は動くのに、です）。
  後続リクエストに5秒タイムアウトを付けて並行化し、バッジはhealth
  判定直後に描画、直近のAPI成功があれば一時的なhealth失敗で未接続に
  戻らないようにしました。
- **応答が会話に沿うように**：デフォルトシステムプロンプトに条項が
  溜まりすぎて、小さいモデルが条項を復唱して答えなくなっていました。
  「You are NEXUS, a helpful local AI assistant. Reply in the user's
  language, briefly and directly.」まで短縮しました。サーバーの
  sampling既定値もGUI/エンジン既定に統一し、top_p 0.95、top_k 40、
  repetition penalty 1.1（リクエストで1.0を指定すれば無効化可能）に
  しました。
- **インストーラーの更新選択肢**：旧バージョンが入っている場合、
  メンテナンス画面に**更新（v旧→v新）**が既定選択肢として出るように
  なりました（修復 / 変更 / アンインストールも併記）。新しい
  バージョンが入っている場合はダウングレードになる旨を警告し、
  既定はファイルに触らない「変更」になります。

### v1.1.x / v1.0.0 から引き継ぐ内容

- インストーラーのメンテナンスモード（既存インストールへの
  修復 / 変更 / アンインストール）、記憶モデルの読み込みより先に
  サーバーが立ち上がる起動順序、サーバーログのflush、Windowsでの
  排他bind、トレイの自動再起動とログメニュー、GUIの接続診断表示。
- GUIアップデート確認（起動時に一度だけ、閉じられるバナー、設定で
  無効化可能）、BLAYCEサイトと統一したライトテーマ、
  「nexus-server に接続できません」バナーの修正。
- モデルダウンロードのレジューム、自動リトライ、速度・残り時間表示、
  開始前の空き容量チェック。
- トレイ常駐アプリと `NEXUS-Setup.exe` インストーラー（管理者権限不要。
  未署名のためSmartScreen警告が出る場合があります。その場合は
  「詳細情報」→「実行」で進めてください）。
- ワンクリック起動、前回モデルの自動再開、全10モデルのカタログ
  ワンクリックダウンロード、インストール済みモデル一覧。
- llama / qwen2 はVulkan、Gemma 2 / Phi-3.5 はCPU実行。
  DeepSeek-R1-Distill-Qwen 対応。既定コンテキスト上限8192、GUIへの
  生成 tok/s と初回応答時間の表示。

### データについて

- モデル（`%LOCALAPPDATA%\NEXUS\models`）、保存済み会話
  （`%LOCALAPPDATA%\NEXUS\conversations`）、設定
  （`%LOCALAPPDATA%\NEXUS\preferences.ini`）は従来通りで、
  アップグレード・修復・変更・アンインストールでも既定では
  保持されます。
- GUIの会話履歴と設定はブラウザの localStorage に保存されます。
- モデル重みは同梱されません。GUIカタログからダウンロードするか、
  互換GGUFファイルをモデルフォルダへ置いてください。

### 必要環境

- Windows 11 x64（パッケージ配布対象）。CPUバックエンド、または
  互換性のあるVulkanデバイスとドライバ。
- GUI表示用のモダンブラウザ（サーバーと同じPCで開く想定。既定では
  localhost バインド）。
- カタログダウンロードと任意のアップデート確認にはインターネット
  接続が必要です。LinuxはCPUビルドとCIテストの対象ですが、本リリース
  の公式パッケージ配布はありません。CUDA / HIP / Metal / ARM64 /
  マルチGPUも v1.2.0 の範囲外です。

### セキュリティとプライバシー

- 推論はローカルで完結し、クラウドアカウントは不要です。
- カタログダウンロードは組み込みカタログのエントリのみを対象とし、
  HTTPSで取得してカタログのSHA-256で検証してから使用します。
- アップデート確認はGitHub APIへの1回のリクエストのみで、設定で
  無効化できます。
- GUIの静的ファイルはページ表示のためAPIキーなしで配信されますが、
  APIルートの認証は従来通りです（`--api-key` 指定時）。
- APIサーバーは、認証と安全なネットワーク構成を意図的に設定した場合
  を除き、localhost のままにしてください。
- モデルが生成したツール呼び出しをサーバーが自動実行することは
  ありません。

### 既知の制限

- Gemma 2 と Phi-3.5 はCPU実行のみで、カタログファイルでの生成品質は
  実機検証を継続中です。Phi-3.5 は小さい context（例：
  `--context 4096`）から始めることを推奨します。
- モデル切替時の先行解放、インストーラーの更新選択肢、新しいGUI
  メッセージ操作は自動テストとCIを通過していますが、実Windows
  マシンでの最終確認（7Bモデル同士を切り替えてログのGPU層数と
  tok/sを見る、旧バージョン環境でビルド済みインストーラーを実行する）
  は継続中です。大語彙モデル（DeepSeek-R1-Distill-Qwen、Qwen2.5）は
  samplingのためにlogitsをCPUへ読み戻しており、大語彙向けGPU
  サンプリングは今後の作業です。
- セッションのリネーム、セッション内バックエンド切替、MCP・ログ表示の
  GUI操作は未実装です。
- GUIはブラウザで開く形です。トレイアプリは起動と状態表示のための
  もので、別のチャットウィンドウではありません。

### 配布ファイル

- `NEXUS-Setup.exe` — Windows x64 インストーラー（トレイアプリ同梱）
- `NEXUS-windows-x64.zip` — Windows x64 パッケージ（GUI・トレイアプリ同梱）
- `checksums.txt` — SHA-256 チェックサム
- `RELEASE_NOTES.md` — 本リリースノート
