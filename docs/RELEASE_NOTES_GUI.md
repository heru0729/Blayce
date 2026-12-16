# NEXUS v1.4.1

## English

NEXUS v1.4.1 fixes the in-app update path, expands the tray
right-click menu, and polishes reasoning levels. Your models,
conversations, and settings under `%LOCALAPPDATA%\NEXUS` are
preserved across the upgrade.

**Important:** updating from v1.3.0 or earlier to v1.4.1 with the
**Update now** button will not work, because the old code starts
the installer inside the tray's job object and the installer is
terminated together with the tray before it can replace any files.
Run `NEXUS-Setup.exe` from this release manually once; from
v1.4.1 onward, in-app updates work as intended.

### What's new

- **In-app update fixed**: the installer is now launched with
  `CREATE_BREAKAWAY_FROM_JOB` so it survives the tray shutdown it
  performs as its first step, and the tray job allows breakaway.
  Every update stage (start, latest-release check, checksums
  fetch, download attempts, SHA-256 verification, installer
  launch, failure reason) is written to the server log with an
  `[update]` prefix, and the installer writes its own log to
  `%LOCALAPPDATA%\NEXUS\logs\nexus-setup-update.log`. The server
  log is append-only (8 MiB cap, start-time separators) instead
  of being truncated on every start. If an update does not
  complete, the GUI reports it again on the next start with the
  reason and a pointer to the logs. A metadata-only
  `GET /v1/update/check` endpoint was added for the tray menu.
- **Tray right-click menu expanded**: restart / stop / start the
  server in one click (greyed out with an explanation when the
  server was started externally), check for updates, update now
  (confirmation dialog, progress polling, balloon notification),
  open Settings (the GUI gains a `#settings` entry point), open
  the server log, toggle auto-start, and quit — without opening
  the GUI first.
- **Reasoning level fixes**: with the level set to "none", the
  answer no longer renders inside the thinking block; the GUI
  now treats the server's separated reasoning result (including
  an empty one) as final instead of falling back to tag
  splitting. The reasoning level selector moved from Settings
  into the chat composer bar, next to the attachment button.

### Carried over from v1.4.0 and earlier

- **Reasoning separated from the reply**: think output is
  detected at the token level and returned separately
  (`message.reasoning_content` / `delta.reasoning_content`),
  folded in the GUI, and excluded from copy, reply quotes, and
  next-turn history. Reasoning effort levels (none / low /
  medium / high) cap thinking at 0 / 128 / 512 / 2048 tokens,
  via the GUI, the API `reasoning_effort` field, or the CLI
  `--reasoning-effort` option.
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
  settings are preserved.
- Model switching unloads the previous model first, so switching
  between two 7B models no longer leaves the new model mostly on
  CPU because the old model still held VRAM. GPU placement details
  are written to the server log.
- The top model selector lists every installed model and loads the
  one you pick; messages have resend / reply / copy / delete and
  assistant messages have regenerate.
- Connection status no longer sticks on "unconnected"; the default
  system prompt is short and sampling defaults are unified
  (top_p 0.95, top_k 40, repetition penalty 1.1).
- Installer maintenance mode (update / repair / modify / uninstall
  over an existing install, with a downgrade warning), server
  listening before the remembered model loads, flushed server log,
  exclusive bind on Windows, tray auto-restart with an open-log
  menu item, and GUI connection diagnostics.
- GUI update check (once after startup, dismissible banner, can be
  turned off in Settings), light GUI theme matching the BLAYCE
  site, and resumable model downloads with automatic retry,
  speed/ETA display, and a free-disk-space check.
- Tray-resident app and `NEXUS-Setup.exe` installer (no
  administrator rights; SmartScreen may warn because the installer
  is not code-signed — choose "More info", then "Run anyway").
- One-click startup, last-model auto-reload, 10-model catalog with
  one-click download, installed-model list.
- llama / qwen2 on Vulkan; Gemma 2 / Phi-3.5 on CPU;
  DeepSeek-R1-Distill-Qwen support; default context cap 8192 with
  GUI decode tok/s and time-to-first-token display.

### Your data

- Models (`%LOCALAPPDATA%\NEXUS\models`), saved conversations
  (`%LOCALAPPDATA%\NEXUS\conversations`), and settings
  (`%LOCALAPPDATA%\NEXUS\preferences.ini`) are unchanged and are kept
  on upgrade, repair, modify, and uninstall by default.
- GUI conversations and settings are stored in the browser's
  localStorage. Conversations saved by earlier versions still load;
  reasoning is stored alongside the reply when present.
- Model weights are not bundled; download them from the GUI catalog
  or place a compatible GGUF file in the model folder.

### Requirements

- Windows 11 x64 (the packaged release), with either the CPU
  backend or a compatible Vulkan device and driver.
- A modern browser on the same PC (the server binds to localhost by
  default).
- Internet access for catalog downloads, the optional update check,
  and in-app updates. Linux is covered by CPU builds and CI tests
  but has no official package in this release. CUDA / HIP / Metal /
  ARM64 / multi-GPU are out of scope for v1.4.1.

### Security and privacy

- Inference runs entirely locally; no cloud account is needed.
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
- Keep the API server on localhost unless you deliberately
  configure authentication and a safe network setup.
- The server never executes model-generated tool calls
  automatically.

### Known limitations

- The in-app update fix is covered by automated tests (download,
  checksum verification, refusal on mismatch, installer launch
  sequencing, stage logging), but the tray, installer launch, and
  `.iss` script are Windows-only code verified by review, not yet
  on real hardware. Updating from v1.4.1 to the next release with
  **Update now** is its first full real-machine exercise; the
  `[update]` lines in the server log and
  `nexus-setup-update.log` show exactly where it stops if it
  fails. Updating from v1.3.0 or earlier to v1.4.1 requires one
  manual run of `NEXUS-Setup.exe`, as noted at the top.
- Reasoning separation and the effort levels pass automated tests
  with synthetic think-token models, but the feel on real hardware
  with a real DeepSeek file — folded display during streaming,
  "none" answering immediately, "low" cutting thinking short —
  is still being verified. Models that spell out `<think>` as
  ordinary text instead of special tokens still rely on the GUI's
  tag-splitting fallback.
- Gemma 2 and Phi-3.5 run on CPU only, and their generation
  quality with the catalog files is still being validated on real
  hardware. For Phi-3.5, starting with a smaller context (for
  example `--context 4096`) is recommended.
- Large-vocabulary models (DeepSeek-R1-Distill-Qwen, Qwen2.5)
  still read logits back to the CPU for sampling; GPU sampling for
  large vocabularies is future work.
- Session rename, in-session backend switching, and MCP / log
  management in the GUI are not yet available.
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

NEXUS v1.4.1 は、アプリ内アップデートの不具合修正、トレイ
右クリックメニューの拡充、推論レベルの改善を行ったリリースです。
`%LOCALAPPDATA%\NEXUS` のモデル・会話・設定はアップグレードでも
保持されます。

**重要**：v1.3.0以前からv1.4.1へは**「今すぐ更新」**ボタンでは
更新できません。旧コードはインストーラーをトレイのJob Object内で
起動するため、インストーラーが常駐トレイを止めた時点で自身も
道連れで終了し、ファイル置換前に止まってしまいます。本リリースの
`NEXUS-Setup.exe` を一度だけ手動実行してください。v1.4.1以降の
更新からは、アプリ内アップデートが意図通り動作します。

### 新しい内容

- **アプリ内アップデートの修正**：インストーラーを
  `CREATE_BREAKAWAY_FROM_JOB` で起動し、最初の手順である常駐
  トレイ停止で自身が終了しないようにしました。トレイ側のJobも
  離脱を許可します。更新の全段階（開始、最新版確認、checksums
  取得、ダウンロード試行、SHA-256検証、インストーラー起動、
  失敗理由）を `[update]` プレフィックスでサーバーログに記録し、
  インストーラーも `%LOCALAPPDATA%\NEXUS\logs\nexus-setup-update.log`
  にログを出します。サーバーログは起動ごとの切り捨てをやめ、
  追記式（8MiB上限、開始時刻セパレータ）に変更しました。更新が
  完了しなかった場合は、次回GUI起動時に理由とログ確認の案内を
  再表示します。トレイメニュー用に、メタデータのみを返す
  `GET /v1/update/check` も追加しました。
- **トレイ右クリックメニューの拡充**：サーバーの再起動 / 停止 /
  起動をワンクリックで実行できます（外部起動時はグレーアウト＋
  説明表示）。アップデート確認、今すぐ更新（確認ダイアログ、
  進捗ポーリング、バルーン通知）、設定を開く（GUIに `#settings`
  入口を追加）、サーバーログを開く、自動起動の切り替え、終了を、
  GUIを開かずに操作できます。
- **推論レベルの改善**：レベル「なし」で本文が思考過程ブロック側に
  表示される問題を修正しました。GUIはサーバーの分離結果（空の
  思考を含む）を確定として扱い、タグ分割フォールバックには回り
  ません。推論レベルの選択は設定画面からチャット入力バーの
  添付ボタン隣へ移設しました。

### v1.4.0 以前から引き継ぐ内容

- **思考過程と本文の分離**：think出力はトークンレベルで検出され、
  分離して返されます（`message.reasoning_content` /
  `delta.reasoning_content`）。GUIでは折りたたみ表示になり、
  コピー・返信引用・次ターンへの履歴送信は本文のみが対象です。
  推論レベル（なし / 低 / 中 / 高）で思考トークン上限を
  0 / 128 / 512 / 2048 に制御でき、GUI、APIの `reasoning_effort`、
  CLIの `--reasoning-effort` から指定できます。
- **アプリ内アップデート**：新しいリリースがある場合、GUIのバナーに
  BLAYCE変更履歴へのリンクと並んで**「今すぐ更新」**ボタンが表示
  されます。公式の `NEXUS-Setup.exe` を進捗表示付きでダウンロードし
  （レジューム・自動リトライ付き）、リリースの `checksums.txt` と
  SHA-256を照合してから、インストーラーをサイレント実行します。
  更新が終わるとトレイアプリが再起動し、GUIが自動で開きます。
  ダウンロード先は公式 `heru0729/NEXUS` GitHubリリースに固定され、
  ダウングレードは拒否されます。応答の生成中やモデルダウンロード中は
  更新を開始できません。自動起動・デスクトップショートカットの設定は
  保持されます。
- モデル切替時に旧モデルを先に解放するようになり、7Bモデル同士の
  切替で旧モデルのVRAM予約が残って新モデルが大半CPU実行になる
  問題を修正。GPU配置の内訳はサーバーログに出力されます。
- 上部モデル選択欄にインストール済みモデルを全部表示し、選ぶと
  その場で読み込み。メッセージに再送信 / 返信 / コピー / 削除、
  アシスタントに再生成を追加。
- 接続表示が「未接続」のまま固まる問題を修正。デフォルトシステム
  プロンプトを短縮し、sampling既定値を統一（top_p 0.95、top_k 40、
  repetition penalty 1.1）。
- インストーラーのメンテナンスモード（既存インストールへの
  更新 / 修復 / 変更 / アンインストール、ダウングレード警告付き）、
  記憶モデルの読み込みより先にサーバーが立ち上がる起動順序、
  サーバーログのflush、Windowsでの排他bind、トレイの自動再起動と
  ログメニュー、GUIの接続診断表示。
- GUIアップデート確認（起動時に一度だけ、閉じられるバナー、設定で
  無効化可能）、BLAYCEサイトと統一したライトテーマ、モデル
  ダウンロードのレジューム・自動リトライ・速度/残り時間表示・
  空き容量チェック。
- トレイ常駐アプリと `NEXUS-Setup.exe` インストーラー（管理者権限
  不要。未署名のためSmartScreen警告が出る場合があります。その場合は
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
  旧バージョンで保存した会話も読み込め、思考がある場合は本文と
  一緒に保存されます。
- モデル重みは同梱されません。GUIカタログからダウンロードするか、
  互換GGUFファイルをモデルフォルダへ置いてください。

### 必要環境

- Windows 11 x64（パッケージ配布対象）。CPUバックエンド、または
  互換性のあるVulkanデバイスとドライバ。
- GUI表示用のモダンブラウザ（サーバーと同じPCで開く想定。既定では
  localhost バインド）。
- カタログダウンロード、任意のアップデート確認、アプリ内
  アップデートにはインターネット接続が必要です。LinuxはCPUビルドと
  CIテストの対象ですが、本リリースの公式パッケージ配布はありません。
  CUDA / HIP / Metal / ARM64 / マルチGPUも v1.4.1 の範囲外です。

### セキュリティとプライバシー

- 推論はローカルで完結し、クラウドアカウントは不要です。
- カタログダウンロードは組み込みカタログのエントリのみを対象とし、
  HTTPSで取得してカタログのSHA-256で検証してから使用します。
- アップデート確認はGitHub APIへの1回のリクエストのみで、設定で
  無効化できます。アプリ内アップデートは公式 `heru0729/NEXUS`
  リリースからのみHTTPSで取得し、SHA-256がリリースのチェックサムと
  一致した場合にだけインストーラーを実行します。
- GUIの静的ファイルはページ表示のためAPIキーなしで配信されますが、
  APIルートの認証は従来通りで、更新エンドポイントもその内側です
  （`--api-key` 指定時）。
- APIサーバーは、認証と安全なネットワーク構成を意図的に設定した
  場合を除き、localhost のままにしてください。
- モデルが生成したツール呼び出しをサーバーが自動実行することは
  ありません。

### 既知の制限

- アプリ内アップデートの修正は自動テスト（ダウンロード、チェック
  サム検証、不一致時の拒否、インストーラー起動の順序、段階ログ）を
  通過していますが、トレイ・インストーラー起動・`.iss` スクリプトは
  Windows専用コードで、実機ではなくレビューでの検証です。
  v1.4.1から次版への**「今すぐ更新」**が、その最初の完全な実地
  テストになります。失敗した場合は、サーバーログの `[update]` 行と
  `nexus-setup-update.log` で停止箇所を確認できます。v1.3.0以前から
  v1.4.1への更新は、冒頭に記載の通り `NEXUS-Setup.exe` の手動実行が
  一度必要です。
- 思考分離と推論レベルは、think特殊トークン入り合成モデルでの
  自動テストを通過していますが、実機でDeepSeek実ファイルを使った
  体感（ストリーミング中の折りたたみ表示、「なし」で即本文になるか、
  「低」で思考が短く切れるか）は検証を継続中です。`<think>` を
  特殊トークンではなく通常テキストとして綴るモデルは、従来通り
  GUI側のタグ分割フォールバックに依存します。
- Gemma 2 と Phi-3.5 はCPU実行のみで、カタログファイルでの生成品質は
  実機検証を継続中です。Phi-3.5 は小さい context（例：
  `--context 4096`）から始めることを推奨します。
- 大語彙モデル（DeepSeek-R1-Distill-Qwen、Qwen2.5）は sampling の
  ためにlogitsをCPUへ読み戻しており、大語彙向けGPUサンプリングは
  今後の作業です。
- セッションのリネーム、セッション内バックエンド切替、MCP・ログ
  表示のGUI操作は未実装です。
- GUIはブラウザで開く形です。トレイアプリは起動と状態表示のための
  もので、別のチャットウィンドウではありません。

### 配布ファイル

- `NEXUS-Setup.exe` — Windows x64 インストーラー（トレイアプリ同梱）
- `NEXUS-windows-x64.zip` — Windows x64 パッケージ（GUI・トレイ
  アプリ同梱）
- `checksums.txt` — SHA-256 チェックサム
- `RELEASE_NOTES.md` — 本リリースノート
