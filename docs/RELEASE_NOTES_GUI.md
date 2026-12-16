# NEXUS v1.1.1

## English

NEXUS v1.1.1 is a patch release on top of v1.1.0. It adds an installer
maintenance mode for existing installs and makes server startup more
robust, so the GUI no longer sits on "unconnected" while the
remembered model is still loading. The inference runtime — NEXUS's own
C++20 engine with CPU / Vulkan backends and GGUF support — is
unchanged, and your models, conversations, and settings under
`%LOCALAPPDATA%\NEXUS` are preserved across the upgrade.

### What's new

- **Installer maintenance mode**: when NEXUS is already installed,
  running `NEXUS-Setup.exe` now first offers **Repair / Modify /
  Uninstall** and shows the installed version. Repair reinstalls the
  files and restarts the tray-resident app. Modify only applies the
  auto-start and desktop-shortcut settings without touching program
  files or stopping the resident app. Uninstall hands off to the
  existing uninstaller. Fresh installs and silent installs keep the
  previous flow (install, tray starts, GUI opens), and user data is
  preserved in every case.
- **Server starts listening before the model loads**: previously the
  remembered model had to finish loading before the HTTP server
  accepted any connection, so a slow, hanging, or crashing load left
  the GUI stuck on "unconnected" even though the process was alive.
  The listener now comes up first and the remembered model loads
  asynchronously; load progress and failures appear in the GUI model
  status.
- **Server log is flushed**: stdout/stderr are now unit-buffered, so
  the tray log (`%LOCALAPPDATA%\NEXUS\logs\nexus-server.log`) shows
  the listening line and startup progress in real time instead of
  stopping at the last flushed block.
- **Exclusive bind on Windows**: the server no longer sets
  `SO_REUSEADDR`, which allowed a second server to bind the same port
  while an old one was still alive and made it unpredictable which
  process answered. It now uses exclusive address use.
- **Tray auto-restart and log menu**: if the server exits
  unexpectedly, the tray app restarts it automatically (up to three
  tries with backoff), and if an adopted external server disappears
  it starts its own again. The tray right-click menu gains an
  "open server log" item.
- **GUI connection diagnostics**: while disconnected, the model
  status card now always shows the connection target and the most
  recent error, so it is clear what the GUI is trying to reach.

### Carried over from v1.1.0 and v1.0.0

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
  multi-GPU are out of scope for v1.1.1.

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
- The installer maintenance mode, the asynchronous remembered-model
  load, and the tray auto-restart have passed automated tests and
  CI, but final confirmation on a real Windows machine (run the
  built installer over an existing install, watch the GUI connect
  during model load) is still in progress.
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

NEXUS v1.1.1 は v1.1.0 の上に積むパッチリリースです。既存インストール
向けのインストーラーメンテナンスモードを追加し、サーバー起動を
堅牢化しました。記憶モデルの読み込み中でもGUIが「未接続」のままに
なることはありません。推論Runtime（NEXUS独自のC++20エンジン、
CPU / Vulkan バックエンド、GGUF対応）は従来通りで、
`%LOCALAPPDATA%\NEXUS` のモデル・会話・設定はアップグレードでも
保持されます。

### 新しい内容

- **インストーラーのメンテナンスモード**：既にNEXUSがインストール
  されている状態で `NEXUS-Setup.exe` を実行すると、最初に
  **修復 / 変更 / アンインストール** を選ぶ画面が出て、インストール
  済みバージョンも表示されます。修復はファイル再配置＋常駐アプリの
  再起動を行います。変更はプログラムファイルに触らず、常駐も止めずに、
  自動起動とデスクトップショートカットの設定だけを適用します。
  アンインストールは既存のアンインストーラーへ引き継ぎます。
  新規インストールとサイレントインストールは従来フロー
  （インストール→トレイ常駐→GUIオープン）のままで、どの場合も
  ユーザーデータは保持されます。
- **モデル読み込みより先にサーバーが立ち上がる**：従来は記憶モデルの
  読み込みが終わるまでHTTPサーバーが接続を受け付けなかったため、
  読み込みが遅い・固まる・落ちると、プロセスが生きていてもGUIは
  「未接続」のままでした。先にlistenして記憶モデルは非同期ロードに
  変更し、進捗と失敗はGUIのモデル状態に表示されます。
- **サーバーログのflush**：stdout/stderrをunitbuf化したので、トレイ
  ログ（`%LOCALAPPDATA%\NEXUS\logs\nexus-server.log`）にlistening行や
  起動進捗がリアルタイムで出ます。バッファに溜まって途中で止まって
  見えることはありません。
- **Windowsでの排他bind**：旧サーバーが生きている状態でも同じポートに
  二重bindできて、どちらのプロセスが応答するか不定になる
  `SO_REUSEADDR` をやめ、排他的なアドレス使用に変更しました。
- **トレイの自動再起動とログメニュー**：サーバーが予期せず終了したら
  トレイアプリが自動で再起動します（最大3回、間隔を伸ばしながら）。
  採用した外部サーバーが消えた場合も自前で起動し直します。
  右クリックメニューに「サーバーログを開く」を追加しました。
- **GUIの接続診断表示**：未接続の間、モデル状態カードに接続先と
  直近のエラーを常時表示するので、GUIがどこに繋ごうとしているかが
  分かります。

### v1.1.0 / v1.0.0 から引き継ぐ内容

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
  マルチGPUも v1.1.1 の範囲外です。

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
- インストーラーのメンテナンスモード、記憶モデルの非同期ロード、
  トレイの自動再起動は自動テストとCIを通過していますが、実Windows
  マシンでの最終確認（既存インストールにビルド済みインストーラーを
  実行する、モデル読み込み中にGUIが接続できるかを見る）は継続中です。
- セッションのリネーム、セッション内バックエンド切替、MCP・ログ表示の
  GUI操作は未実装です。
- GUIはブラウザで開く形です。トレイアプリは起動と状態表示のための
  もので、別のチャットウィンドウではありません。

### 配布ファイル

- `NEXUS-Setup.exe` — Windows x64 インストーラー（トレイアプリ同梱）
- `NEXUS-windows-x64.zip` — Windows x64 パッケージ（GUI・トレイアプリ同梱）
- `checksums.txt` — SHA-256 チェックサム
- `RELEASE_NOTES.md` — 本リリースノート
