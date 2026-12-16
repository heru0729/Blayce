# NEXUS v2.0.0

## English

NEXUS v2.0.0 is a major release across the Web GUI, the local API
server, and the inference engine: conversation search/pin/rename and
Markdown/JSON export/import, presets and per-model settings, opt-in
LAN access, usage statistics, automatic backups, an MCP management
API, a 15-model catalog, engine performance work, an opt-in F16 KV
cache, and a minimal speculative decoding mode. Your models,
conversations, and settings under `%LOCALAPPDATA%\NEXUS` are
preserved across the upgrade.

**Important:** updating from v1.3.0 or earlier to v2.0.0 with the
**Update now** button will not work, because the old code starts
the installer inside the tray's job object and the installer is
terminated together with the tray before it can replace any files.
Run `NEXUS-Setup.exe` from this release manually once. The in-app
update works from v1.4.1 onward, so v1.4.1 users can update to
v2.0.0 with **Update now**.

### What's new

#### Web GUI

- **Conversation management**: search conversations by title and
  body, pin them to the top of the sidebar, and rename them inline
  (a name you set manually is not overwritten by automatic titles).
- **Export / import**: export the current conversation as Markdown,
  text, or JSON, export all conversations as JSON or Markdown, and
  import JSON/Markdown files back (validated, up to 10 MiB; a bad
  file leaves existing conversations untouched).
- **Presets**: system-prompt presets (default / translate / code /
  summarize, plus your own saved presets) and generation-parameter
  presets (balanced / precise-deterministic / creative / code, plus
  custom presets).
- **Attachments**: text/code file attachments with type checks
  (256 KiB per file, 512 KiB total), shown as removable chips and
  included in the message as language-tagged code blocks.
- **Per-model memory**: reasoning level, generation parameters, and
  system-prompt choice are remembered per model and restored when
  you switch back. The GUI also records each model's recent/average
  decode tok/s and average time-to-first-token and shows them on
  the model card, model page, and installed-model list.
- **Server panels in Settings**: usage statistics, LAN access
  (with a confirmation dialog and the access URL / API-key
  requirement shown), MCP management (status, tool list, enable and
  allow-chat toggles), and backups (create, list, automatic
  interval). If a server does not implement an endpoint, the panel
  says so and the rest of the GUI keeps working.

#### Server

- **LAN access (opt-in)**: off by default; the server stays on
  loopback until you enable it. When enabled, clients from other
  devices on your network must present the generated API key.
  Changing the setting takes effect on the next server restart.
- **Usage statistics**: persistent counters (total requests/tokens,
  uptime, per-model requests/tokens) stored in `usage-stats.json`
  and served at `GET /v1/stats`.
- **Automatic backups**: conversations, preferences, statistics,
  and sessions are backed up automatically every 24 hours by
  default (configurable, 0 disables), keeping 10 generations;
  manual backup creation and listing are available in the GUI and
  API. Backups never delete your live user data.
- **MCP management API**: `GET /v1/mcp/status` and
  `POST /v1/mcp/config` (enable / allow-chat), honoured by the
  bundled MCP server, which also gains a read-only `nexus_stats`
  tool.
- **OpenAI-compatible tool calling**: streaming `tool_calls`
  deltas, content parts, developer/function roles, legacy
  `functions`/`function_call`, `max_completion_tokens`, and the
  Qwen `<tool_call>` output format.
- **Per-model context settings**: a context length can be stored
  per model (`GET/POST /v1/model-settings`) and is applied when
  that model loads; a load request can also override it.
- **Catalog expanded to 15 models**: Qwen2.5-3B-Instruct,
  Qwen2.5-Coder-3B-Instruct, DeepSeek-R1-Distill-Qwen-1.5B,
  Gemma-2-2b-it, and Phi-3-mini-4k-instruct were added after their
  Hugging Face file size/SHA-256 and GGUF architecture/tokenizer
  headers were verified. Qwen3 and Llama 3.1 are **not** in the
  catalog because the engine does not support their
  architecture/tokenizer yet.

#### Engine

- **Performance work**: CPU Q4_K unpack vectorized with AVX2 and a
  caller-participating thread pool; fewer GPU descriptor writes,
  barriers, and pipeline binds with coalesced prefill KV copies;
  large-vocabulary GPU sampling via a global mask buffer, so
  Qwen2.5/DeepSeek-class vocabularies no longer read logits back
  to the CPU for sampling; and a Vulkan out-of-memory fix (32 MiB
  chunked staging, `VK_EXT_memory_budget` placement cap, full KV
  pool allocated at load, and hybrid layer-halving retry instead
  of failing mid-generation).
- **Benchmark options**: `--runs`, `--warmup`, and
  `--prompt-tokens`; the prefix cache is off by default so runs
  measure cold inference unless you ask otherwise.
- **F16 KV cache (opt-in)**: `--kv-cache-dtype f16` stores CPU KV
  rows as IEEE half precision, halving the KV footprint while
  attention math stays F32. The default remains F32 because the
  numerics change; GPU KV stays F32.
- **Speculative decoding (minimal, opt-in)**: a draft model with
  the same tokenizer (checked at load) proposes tokens and the
  target model verifies them in one batched forward pass
  (`--draft-model`, `--draft-tokens`). Greedy decoding on CPU
  only, disabled by default; non-greedy sampling, repetition
  penalty, reasoning caps, and explicit Vulkan requests are
  rejected with explicit errors. See
  `docs/SPECULATIVE_DECODING.md` for the design and limits.

### Carried over from v1.4.1 and earlier

- **Reasoning separated from the reply**: think output is
  detected at the token level and returned separately
  (`message.reasoning_content` / `delta.reasoning_content`),
  folded in the GUI, and excluded from copy, reply quotes, and
  next-turn history. Reasoning effort levels (none / low /
  medium / high) cap thinking at 0 / 128 / 512 / 2048 tokens,
  via the GUI, the API `reasoning_effort` field, or the CLI
  `--reasoning-effort` option. The reasoning selector sits in the
  chat composer bar.
- **In-app update**: when a newer release is available, the GUI
  banner offers an **Update now** button next to a link to the
  BLAYCE changelog. The official `NEXUS-Setup.exe` is downloaded
  with progress display (resumable, automatic retry), its SHA-256
  is verified against the release `checksums.txt`, and only then
  is the installer run silently; the tray app restarts and the GUI
  reopens when the update finishes. The download source is fixed
  to the official `heru0729/NEXUS` GitHub release, downgrades are
  refused, and updates cannot start while a reply is generating or
  a model download is in progress. Auto-start and desktop-shortcut
  settings are preserved. Update stages are logged with an
  `[update]` prefix, and a failed update is reported again on the
  next GUI start.
- **Tray right-click menu**: restart / stop / start the server,
  check for updates, update now, open Settings and the server log,
  toggle auto-start, and quit — without opening the GUI first.
- Model switching unloads the previous model first, so switching
  between two 7B models no longer leaves the new model mostly on
  CPU because the old model still held VRAM. GPU placement details
  are written to the server log.
- The top model selector lists every installed model and loads the
  one you pick; messages have inline edit / reply / copy / delete
  and assistant messages have regenerate.
- Connection status no longer sticks on "unconnected"; the default
  system prompt is short and sampling defaults are unified
  (top_p 0.95, top_k 40, repetition penalty 1.1).
- Installer maintenance mode (update / repair / modify / uninstall
  over an existing install, with a downgrade warning), server
  listening before the remembered model loads, flushed append-only
  server log, exclusive bind on Windows, tray auto-restart with an
  open-log menu item, and GUI connection diagnostics.
- GUI update check (once after startup, dismissible banner, can be
  turned off in Settings), light GUI theme matching the BLAYCE
  site, and resumable model downloads with automatic retry,
  speed/ETA display, and a free-disk-space check.
- Tray-resident app and `NEXUS-Setup.exe` installer (no
  administrator rights; SmartScreen may warn because the installer
  is not code-signed — choose "More info", then "Run anyway").
- One-click startup, last-model auto-reload, 15-model catalog with
  one-click download, installed-model list.
- llama / qwen2 on Vulkan; Gemma 2 / Phi-3.5 on CPU;
  DeepSeek-R1-Distill-Qwen support; default context cap 8192 with
  GUI decode tok/s and time-to-first-token display.

### Your data

- Models (`%LOCALAPPDATA%\NEXUS\models`), saved conversations
  (`%LOCALAPPDATA%\NEXUS\conversations`), and settings
  (`%LOCALAPPDATA%\NEXUS\preferences.ini`) are unchanged and are kept
  on upgrade, repair, modify, and uninstall by default. New files
  (usage statistics, backups, server settings) live alongside them
  under `%LOCALAPPDATA%\NEXUS`.
- GUI conversations and settings are stored in the browser's
  localStorage. Conversations saved by earlier versions still load;
  reasoning is stored alongside the reply when present.
- Model weights are not bundled; download them from the GUI catalog
  or place a compatible GGUF file in the model folder.

### Requirements

- Windows 11 x64 (the packaged release), with either the CPU
  backend or a compatible Vulkan device and driver.
- A modern browser on the same PC (the server binds to localhost by
  default; LAN access is opt-in, see above).
- Internet access for catalog downloads, the optional update check,
  and in-app updates. Linux is covered by CPU builds and CI tests
  but has no official package in this release. CUDA / HIP / Metal /
  ARM64 / multi-GPU are out of scope for v2.0.0.

### Security and privacy

- Inference runs entirely locally; no cloud account is needed.
- LAN access is off by default. If you enable it, other devices on
  your network can reach the API only with the generated API key,
  and the change applies on the next server restart. Only enable
  it on networks you trust; it is not a substitute for TLS or a
  VPN on untrusted networks.
- Catalog downloads come only from the built-in catalog entries,
  are fetched over HTTPS, and are verified against the catalog
  SHA-256 before use.
- The update check sends a single request to the GitHub API and can
  be disabled in Settings. In-app updates download only from the
  official `heru0729/NEXUS` release over HTTPS and run the installer
  only after its SHA-256 matches the release checksums.
- GUI static files are served without an API key so the page can
  load; API routes keep their existing authentication
  (`--api-key`), including the update endpoints.
- The server never executes model-generated tool calls
  automatically.

### Known limitations

- **GPU performance paths are not yet verified on real hardware.**
  The descriptor/barrier reduction, large-vocabulary GPU sampling,
  and the Vulkan out-of-memory placement fix pass automated tests
  (GPU tests may skip without a device) and review, but their
  speed and the OOM behaviour on a real GPU with a real 7B model
  still need a real-machine run. No speed claim is made for them.
- **F16 KV cache is opt-in and its real-model quality is
  unverified.** Synthetic-model numeric validation shows logits
  staying close to F32 (max abs error 2.3e-4, identical argmax at
  every tested position), but answer quality with real catalog
  files has not been measured. The default remains F32.
- **Speculative decoding is greedy/CPU-only, off by default, and
  its real-model speed is unmeasured.** Synthetic tests confirm
  the output equals plain target-model greedy output (with both a
  wrong draft and an identical draft); whether it is faster with
  real model pairs is not yet measured.
- **LAN access applies on restart**, not immediately: enabling or
  disabling it changes the bind on the next server start.
- **The 5 new catalog models are header-verified, not
  generation-verified.** Their file size, SHA-256, GGUF
  architecture, and tokenizer were checked, and their architecture
  families are supported, but these exact files have not yet been
  run end-to-end here; answer quality must be measured. Qwen3 and
  Llama 3.1 remain unsupported by the engine and are not listed.
- Updating from v1.4.1 to v2.0.0 with **Update now** is the first
  full real-machine exercise of the fixed in-app update path; the
  `[update]` lines in the server log and
  `nexus-setup-update.log` show exactly where it stops if it
  fails. Updating from v1.3.0 or earlier requires one manual run
  of `NEXUS-Setup.exe`, as noted at the top.
- Reasoning separation and the effort levels pass automated tests
  with synthetic think-token models, but the feel on real hardware
  with a real DeepSeek file is still being verified. Models that
  spell out `<think>` as ordinary text instead of special tokens
  still rely on the GUI's tag-splitting fallback.
- Gemma 2 and Phi-3.5 run on CPU only, and their generation
  quality with the catalog files is still being validated on real
  hardware. For Phi-3.5, starting with a smaller context (for
  example `--context 4096`) is recommended.
- In-session backend switching (CPU/Vulkan) and log viewing in the
  GUI are not yet available.
- The GUI runs in the browser; the tray app is a launcher and
  status menu, not a separate chat window.

### Assets

- `NEXUS-Setup.exe` — Windows x64 installer (tray app included)
- `NEXUS-windows-x64.zip` — Windows x64 package (GUI and tray app
  included)
- `checksums.txt` — SHA-256 checksums
- `RELEASE_NOTES.md` — these notes

---

## 日本語

NEXUS v2.0.0 は、Web GUI・ローカルAPIサーバー・推論エンジンの
3領域にわたるメジャーリリースです。会話の検索/ピン留め/名前変更と
Markdown/JSONの書き出し・取り込み、プリセットとモデル別設定、
opt-inのLAN公開、使用統計、自動バックアップ、MCP管理API、
カタログ15件化、エンジン性能改善、opt-inのF16 KVキャッシュ、
投機的デコード最小版を含みます。`%LOCALAPPDATA%\NEXUS` の
モデル・会話・設定はアップグレードでも保持されます。

**重要**：v1.3.0以前からv2.0.0へは**「今すぐ更新」**ボタンでは
更新できません。旧コードはインストーラーをトレイのJob Object内で
起動するため、インストーラーが常駐トレイを止めた時点で自身も
道連れで終了し、ファイル置換前に止まってしまいます。本リリースの
`NEXUS-Setup.exe` を一度だけ手動実行してください。アプリ内
アップデートはv1.4.1以降で動作するため、v1.4.1の方は
**「今すぐ更新」**でv2.0.0へ更新できます。

### 新しい内容

#### Web GUI

- **会話管理**：タイトル・本文で会話を検索し、ピン留めで
  サイドバー上部に固定し、インラインで名前変更できます（手動で
  付けた名前は自動タイトルで上書きされません）。
- **書き出し / 取り込み**：現在の会話をMarkdown/テキスト/JSONで、
  全会話をJSON/Markdownで書き出し、JSON/Markdownファイルを
  取り込めます（形式検証付き、10MiBまで。不正ファイルでは既存
  会話を変更しません）。
- **プリセット**：システムプロンプトプリセット（既定/翻訳/コード/
  要約＋カスタム保存）と、生成パラメータプリセット（バランス/
  正確・決定的/創作/コード＋カスタム保存）。
- **添付強化**：テキスト/コードファイル添付（種類判定付き、
  1ファイル256KiB・合計512KiBまで）。添付チップで確認・削除でき、
  言語付きコードブロックとしてメッセージに含めて送信します。
- **モデル別記憶**：推論レベル・生成パラメータ・システム
  プロンプト選択をモデルごとに記憶し、切り替え時に復元します。
  モデル別の直近/平均 decode tok/s と平均初回応答時間も記録し、
  モデル状態カード・モデル画面・インストール済み一覧に表示します。
- **設定画面のサーバーパネル**：使用統計、LAN公開（確認
  ダイアログとアクセスURL/APIキー要否の表示）、MCP管理（状態・
  ツール一覧・有効化/チャット許可トグル）、バックアップ（作成・
  一覧・自動間隔設定）。サーバー未実装の項目はその旨を表示する
  だけで、GUIの他の機能には影響しません。

#### サーバー

- **LAN公開（opt-in）**：既定は無効で、サーバーはlocalhostの
  ままです。有効化すると、同じネットワークの他端末からは生成
  されたAPIキーが必須になります。設定変更は次回サーバー再起動時に
  適用されます。
- **使用統計**：総リクエスト/総トークン・稼働時間・モデル別
  リクエスト/トークンを `usage-stats.json` に永続化し、
  `GET /v1/stats` で返します。
- **自動バックアップ**：会話・設定・統計・セッションを既定で
  24時間ごとに自動バックアップし（間隔設定可能、0で無効）、
  10世代を保持します。手動作成と一覧はGUI/APIから行えます。
  バックアップが実データを削除することはありません。
- **MCP管理API**：`GET /v1/mcp/status` と `POST /v1/mcp/config`
  （有効化/チャット許可）。同梱MCPサーバーがこれに従い、読み取り
  専用の `nexus_stats` ツールも追加されました。
- **OpenAI互換ツール呼び出しの強化**：ストリーミングの
  `tool_calls` 差分、content parts、developer/functionロール、
  旧形式 `functions`/`function_call`、`max_completion_tokens`、
  Qwen形式 `<tool_call>` 出力に対応します。
- **モデル別context設定**：モデルごとにcontext長を保存でき
  （`GET/POST /v1/model-settings`）、そのモデルの読み込み時に
  適用されます。読み込みリクエストでの上書きも可能です。
- **カタログ15件化**：Qwen2.5-3B-Instruct、
  Qwen2.5-Coder-3B-Instruct、DeepSeek-R1-Distill-Qwen-1.5B、
  Gemma-2-2b-it、Phi-3-mini-4k-instruct を追加しました。いずれも
  Hugging Face上のファイルサイズ/SHA-256とGGUFの
  アーキテクチャ/トークナイザヘッダを検証済みです。Qwen3と
  Llama 3.1はエンジンがアーキテクチャ/トークナイザに未対応のため、
  カタログには**含めていません**。

#### エンジン

- **性能改善**：CPU Q4_K展開のAVX2ベクトル化と呼び出し側参加型
  スレッドプール、GPU descriptor書き込み/バリア/パイプライン
  バインドの削減とprefill KVコピーの集約、大語彙GPUサンプリング
  （グローバルマスクバッファ方式。Qwen2.5/DeepSeek級の語彙でも
  samplingのためにlogitsをCPUへ読み戻しません）、Vulkan OOM修正
  （32MiBチャンク転送、`VK_EXT_memory_budget` による配置上限、
  読み込み時点でのKVプール全確保、生成途中で落ちる代わりに
  GPUレイヤーを半減してhybridで再試行）。
- **benchmark拡張**：`--runs`、`--warmup`、`--prompt-tokens` を
  追加。prefixキャッシュは既定無効になり、指定しない限り
  コールド推論を測定します。
- **F16 KVキャッシュ（opt-in）**：`--kv-cache-dtype f16` でCPUの
  KV行をIEEE半精度で保持し、KVフットプリントを半減します
  （attention計算自体はF32）。数値が変わるため既定はF32のままで、
  GPU側KVもF32です。
- **投機的デコード（最小版、opt-in）**：同一トークナイザの
  ドラフトモデル（読み込み時に検査）がトークンを提案し、対象
  モデルが1回のバッチforwardで検証します（`--draft-model`、
  `--draft-tokens`）。greedy・CPU専用で既定無効です。非greedy
  sampling、repetition penalty、推論上限、明示的なVulkan指定は
  明示エラーで拒否されます。設計と制限は
  `docs/SPECULATIVE_DECODING.md` を参照してください。

### v1.4.1 以前から引き継ぐ内容

- **思考過程と本文の分離**：think出力はトークンレベルで検出され、
  分離して返されます（`message.reasoning_content` /
  `delta.reasoning_content`）。GUIでは折りたたみ表示になり、
  コピー・返信引用・次ターンへの履歴送信は本文のみが対象です。
  推論レベル（なし / 低 / 中 / 高）で思考トークン上限を
  0 / 128 / 512 / 2048 に制御でき、GUI、APIの `reasoning_effort`、
  CLIの `--reasoning-effort` から指定できます。推論レベルの選択は
  チャット入力バーにあります。
- **アプリ内アップデート**：新しいリリースがある場合、GUIのバナーに
  BLAYCE変更履歴へのリンクと並んで**「今すぐ更新」**ボタンが表示
  されます。公式の `NEXUS-Setup.exe` を進捗表示付きでダウンロードし
  （レジューム・自動リトライ付き）、リリースの `checksums.txt` と
  SHA-256を照合してから、インストーラーをサイレント実行します。
  更新が終わるとトレイアプリが再起動し、GUIが自動で開きます。
  ダウンロード先は公式 `heru0729/NEXUS` GitHubリリースに固定され、
  ダウングレードは拒否されます。応答の生成中やモデルダウンロード中は
  更新を開始できません。自動起動・デスクトップショートカットの設定は
  保持されます。更新の各段階は `[update]` プレフィックスでログに
  残り、失敗した更新は次回GUI起動時に再表示されます。
- **トレイ右クリックメニュー**：サーバーの再起動 / 停止 / 起動、
  アップデート確認、今すぐ更新、設定やサーバーログを開く、自動起動の
  切り替え、終了を、GUIを開かずに操作できます。
- モデル切替時に旧モデルを先に解放するようになり、7Bモデル同士の
  切替で旧モデルのVRAM予約が残って新モデルが大半CPU実行になる
  問題を修正。GPU配置の内訳はサーバーログに出力されます。
- 上部モデル選択欄にインストール済みモデルを全部表示し、選ぶと
  その場で読み込み。メッセージにインライン編集 / 返信 / コピー /
  削除、アシスタントに再生成があります。
- 接続表示が「未接続」のまま固まる問題を修正。デフォルトシステム
  プロンプトを短縮し、sampling既定値を統一（top_p 0.95、top_k 40、
  repetition penalty 1.1）。
- インストーラーのメンテナンスモード（既存インストールへの
  更新 / 修復 / 変更 / アンインストール、ダウングレード警告付き）、
  記憶モデルの読み込みより先にサーバーが立ち上がる起動順序、
  追記式サーバーログのflush、Windowsでの排他bind、トレイの
  自動再起動とログメニュー、GUIの接続診断表示。
- GUIアップデート確認（起動時に一度だけ、閉じられるバナー、設定で
  無効化可能）、BLAYCEサイトと統一したライトテーマ、モデル
  ダウンロードのレジューム・自動リトライ・速度/残り時間表示・
  空き容量チェック。
- トレイ常駐アプリと `NEXUS-Setup.exe` インストーラー（管理者権限
  不要。未署名のためSmartScreen警告が出る場合があります。その場合は
  「詳細情報」→「実行」で進めてください）。
- ワンクリック起動、前回モデルの自動再開、全15モデルのカタログ
  ワンクリックダウンロード、インストール済みモデル一覧。
- llama / qwen2 はVulkan、Gemma 2 / Phi-3.5 はCPU実行。
  DeepSeek-R1-Distill-Qwen 対応。既定コンテキスト上限8192、GUIへの
  生成 tok/s と初回応答時間の表示。

### データについて

- モデル（`%LOCALAPPDATA%\NEXUS\models`）、保存済み会話
  （`%LOCALAPPDATA%\NEXUS\conversations`）、設定
  （`%LOCALAPPDATA%\NEXUS\preferences.ini`）は従来通りで、
  アップグレード・修復・変更・アンインストールでも既定では
  保持されます。使用統計・バックアップ・サーバー設定の新規
  ファイルも `%LOCALAPPDATA%\NEXUS` 配下に置かれます。
- GUIの会話履歴と設定はブラウザの localStorage に保存されます。
  旧バージョンで保存した会話も読み込め、思考がある場合は本文と
  一緒に保存されます。
- モデル重みは同梱されません。GUIカタログからダウンロードするか、
  互換GGUFファイルをモデルフォルダへ置いてください。

### 必要環境

- Windows 11 x64（パッケージ配布対象）。CPUバックエンド、または
  互換性のあるVulkanデバイスとドライバ。
- GUI表示用のモダンブラウザ（サーバーと同じPCで開く想定。既定では
  localhost バインド。LAN公開はopt-inで、上記参照）。
- カタログダウンロード、任意のアップデート確認、アプリ内
  アップデートにはインターネット接続が必要です。LinuxはCPUビルドと
  CIテストの対象ですが、本リリースの公式パッケージ配布はありません。
  CUDA / HIP / Metal / ARM64 / マルチGPUも v2.0.0 の範囲外です。

### セキュリティとプライバシー

- 推論はローカルで完結し、クラウドアカウントは不要です。
- LAN公開は既定無効です。有効化した場合、同じネットワークの
  他端末は生成されたAPIキーなしではAPIに到達できず、変更は次回
  サーバー再起動時に適用されます。信頼できるネットワークでのみ
  有効化してください。信頼できないネットワークではTLSやVPNの
  代わりにはなりません。
- カタログダウンロードは組み込みカタログのエントリのみを対象とし、
  HTTPSで取得してカタログのSHA-256で検証してから使用します。
- アップデート確認はGitHub APIへの1回のリクエストのみで、設定で
  無効化できます。アプリ内アップデートは公式 `heru0729/NEXUS`
  リリースからのみHTTPSで取得し、SHA-256がリリースのチェックサムと
  一致した場合にだけインストーラーを実行します。
- GUIの静的ファイルはページ表示のためAPIキーなしで配信されますが、
  APIルートの認証は従来通りで、更新エンドポイントもその内側です
  （`--api-key` 指定時）。
- モデルが生成したツール呼び出しをサーバーが自動実行することは
  ありません。

### 既知の制限

- **GPU性能経路は実機未検証です。** descriptor/バリア削減、
  大語彙GPUサンプリング、Vulkan OOM配置修正は自動テスト
  （GPUテストはデバイスが無い環境ではskipされる場合があります）と
  レビューを通過していますが、実GPU・実7Bモデルでの速度とOOM
  挙動は実機確認が残っています。速度の主張はしていません。
- **F16 KVキャッシュはopt-inで、実モデル品質は未検証です。**
  合成モデルでの数値検証ではlogitsがF32に近く保たれます（最大
  絶対誤差2.3e-4、全テスト位置でargmax一致）が、カタログ実
  ファイルでの回答品質は未測定です。既定はF32のままです。
- **投機的デコードはgreedy/CPU専用・既定無効で、実モデル速度は
  未測定です。** 合成テストでは出力が対象モデルの通常greedy出力と
  一致することを確認しています（外れるドラフト・同一ドラフトの
  両方）。実モデルペアで速くなるかは未測定です。
- **LAN公開は再起動時適用**で、即時反映ではありません。有効化/
  無効化は次回サーバー起動時のbindに反映されます。
- **カタログ追加5件はヘッダ検証済みで、生成未検証です。**
  ファイルサイズ・SHA-256・GGUFアーキテクチャ・トークナイザは
  検証済みで、アーキテクチャ系統も対応済みですが、これらの
  実ファイルを通しで実行した確認はまだなく、回答品質の測定が
  必要です。Qwen3とLlama 3.1はエンジン未対応のため未掲載です。
- v1.4.1からv2.0.0への**「今すぐ更新」**が、修正済みアプリ内
  アップデート経路の最初の完全な実地テストになります。失敗した
  場合は、サーバーログの `[update]` 行と
  `nexus-setup-update.log` で停止箇所を確認できます。v1.3.0以前
  からの更新は、冒頭に記載の通り `NEXUS-Setup.exe` の手動実行が
  一度必要です。
- 思考分離と推論レベルは、think特殊トークン入り合成モデルでの
  自動テストを通過していますが、実機でDeepSeek実ファイルを使った
  体感は検証を継続中です。`<think>` を特殊トークンではなく通常
  テキストとして綴るモデルは、従来通りGUI側のタグ分割
  フォールバックに依存します。
- Gemma 2 と Phi-3.5 はCPU実行のみで、カタログファイルでの生成品質は
  実機検証を継続中です。Phi-3.5 は小さい context（例：
  `--context 4096`）から始めることを推奨します。
- セッション内バックエンド切替（CPU/Vulkan）と、GUIでのログ表示は
  未実装です。
- GUIはブラウザで開く形です。トレイアプリは起動と状態表示のための
  もので、別のチャットウィンドウではありません。

### 配布ファイル

- `NEXUS-Setup.exe` — Windows x64 インストーラー（トレイアプリ同梱）
- `NEXUS-windows-x64.zip` — Windows x64 パッケージ（GUI・トレイ
  アプリ同梱）
- `checksums.txt` — SHA-256 チェックサム
- `RELEASE_NOTES.md` — 本リリースノート
