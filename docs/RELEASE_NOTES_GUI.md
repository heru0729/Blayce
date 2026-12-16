# NEXUS v1.3.0

## English

NEXUS v1.3.0 adds in-app updates. When a newer release is available,
the GUI banner now offers an **Update now** button that downloads,
verifies, and installs the update without a trip to the release page.
Your models, conversations, and settings under `%LOCALAPPDATA%\NEXUS`
are preserved across the upgrade.

### What's new

- **In-app update**: when the update check finds a newer release,
  the banner shows an **Update now** button next to a link to the
  BLAYCE changelog. Confirming starts the update in place: the
  official `NEXUS-Setup.exe` is downloaded with progress display
  (resumable, with automatic retry), its SHA-256 is verified against
  the release `checksums.txt`, and only then is the installer run
  silently. When the update finishes, the tray app restarts and the
  GUI reopens automatically. If anything fails, the banner shows the
  error and falls back to a link to the GitHub release page.
- **Fixed download source**: the update is always fetched from the
  official `heru0729/NEXUS` GitHub release. The server accepts no
  URL input for updates, and an installer whose checksum does not
  match is deleted and never executed. Downgrades are refused.
- **Safe timing**: an update cannot start while a reply is
  generating or a model download is in progress; the request is
  refused with an explanation instead of interrupting your work.
  Your auto-start and desktop-shortcut settings are kept as they
  are; the silent update does not reset them to installer defaults.

### Carried over from v1.2.0 and earlier

- Model switching unloads the previous model first, so switching
  between two 7B models no longer leaves the new model mostly on
  CPU because the old model still held VRAM. GPU placement details
  are written to the server log.
- The top model selector lists every installed model and loads the
  one you pick; DeepSeek-style think output is folded into a
  collapsible section; messages have resend / reply / copy / delete
  and assistant messages have regenerate.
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
  localStorage.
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
  ARM64 / multi-GPU are out of scope for v1.3.0.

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
  (`--api-key`), including the update endpoint.
- Keep the API server on localhost unless you deliberately
  configure authentication and a safe network setup.
- The server never executes model-generated tool calls
  automatically.

### Known limitations

- The in-app update path has passed automated tests (download,
  checksum verification, refusal on mismatch, installer launch
  sequencing), but a complete real-machine update can only be
  exercised once a release newer than v1.3.0 exists: updating
  **from** v1.3.0 **to** that next release is the first full
  end-to-end test. Until then, if an in-app update fails, download
  `NEXUS-Setup.exe` from the release page and run it over your
  existing install as before.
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

NEXUS v1.3.0 はアプリ内アップデートを追加したリリースです。新しい
リリースがある場合、GUIのバナーに表示される**「今すぐ更新」**
ボタンから、リリースページを経由せずにダウンロード・検証・
インストールまで完了できます。`%LOCALAPPDATA%\NEXUS` のモデル・
会話・設定はアップグレードでも保持されます。

### 新しい内容

- **アプリ内アップデート**：アップデート確認で新しいリリースが
  見つかると、バナーにBLAYCE変更履歴へのリンクと並んで
  **「今すぐ更新」**ボタンが表示されます。確認ダイアログで進めると、
  公式の `NEXUS-Setup.exe` を進捗表示付きでダウンロードし
  （レジューム・自動リトライ付き）、リリースの `checksums.txt` と
  SHA-256を照合してから、インストーラーをサイレント実行します。
  更新が終わるとトレイアプリが再起動し、GUIが自動で開きます。
  失敗した場合はバナーにエラーを表示し、GitHubリリースページへの
  リンクにフォールバックします。
- **ダウンロード先の固定**：アップデートは常に公式
  `heru0729/NEXUS` GitHubリリースから取得します。サーバーは更新用の
  URL入力を一切受け付けず、チェックサムが一致しないインストーラーは
  削除され、実行されることはありません。ダウングレードも拒否されます。
- **安全なタイミング**：応答の生成中やモデルダウンロード中は更新を
  開始できず、作業を中断させる代わりに理由を表示して拒否します。
  自動起動・デスクトップショートカットの設定はそのまま保持され、
  サイレント更新でインストーラーの既定値に戻ることはありません。

### v1.2.0 以前から引き継ぐ内容

- モデル切替時に旧モデルを先に解放するようになり、7Bモデル同士の
  切替で旧モデルのVRAM予約が残って新モデルが大半CPU実行になる
  問題を修正。GPU配置の内訳はサーバーログに出力されます。
- 上部モデル選択欄にインストール済みモデルを全部表示し、選ぶと
  その場で読み込み。DeepSeek系の思考過程は折りたたみ表示に分離。
  メッセージに再送信 / 返信 / コピー / 削除、アシスタントに
  再生成を追加。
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
  CUDA / HIP / Metal / ARM64 / マルチGPUも v1.3.0 の範囲外です。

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

- アプリ内アップデートの経路は自動テスト（ダウンロード、チェック
  サム検証、不一致時の拒否、インストーラー起動の順序）を通過して
  いますが、実機での完全な更新実行は、v1.3.0 より新しいリリースが
  出て初めて確認できます。つまり v1.3.0 **から**次版**へ**の更新が
  最初の完全な実地テストになります。それまでの間にアプリ内更新が
  失敗した場合は、従来通りリリースページから `NEXUS-Setup.exe` を
  ダウンロードして既存インストールへ上書き実行してください。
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
