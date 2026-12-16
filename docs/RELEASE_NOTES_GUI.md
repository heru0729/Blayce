# NEXUS v1.1.0

## English

NEXUS v1.1.0 is a quality-of-life update on top of v1.0.0. The Web GUI
gets a light redesign and an update check, model downloads can resume
and retry, and the installer artwork is fixed. The inference runtime —
NEXUS's own C++20 engine with CPU / Vulkan backends and GGUF support —
keeps its existing model formats, and your models, conversations, and
settings under `%LOCALAPPDATA%\NEXUS` are preserved across the upgrade.

### What's new

- **GUI update check**: once after the GUI starts and connects, it
  checks the latest release of `heru0729/NEXUS` on GitHub. When a newer
  version exists, a dismissible banner links to the release page;
  closing it hides that version for good. The only thing sent is that
  one ordinary HTTPS request — no conversations or settings leave your
  PC. It can be turned off in Settings ("Check for updates"), and if
  the check fails (for example offline) nothing is shown.
- **Light GUI redesign**: the Web GUI now uses the same light theme as
  the BLAYCE site — white background, blue accent, simple and readable
  instead of the previous dark look. Layout and features are unchanged.
- **"nexus-server unreachable" banner fix**: the banner could stay on
  screen even while chat worked. Causes were a saved connection URL
  whose origin no longer matched the page (for example
  `localhost:8080` vs `127.0.0.1:8080`, which the browser blocks) and
  overlapping status checks overwriting each other. Loopback URLs on
  the same port are now treated as the same origin, a stale saved URL
  repairs itself when the same origin answers, the banner disappears
  as soon as a response arrives, it only appears after two consecutive
  failures, and it can be dismissed.
- **Resumable model downloads**: cancelling or losing a catalog
  download no longer throws the partial file away. The button becomes
  "Resume download" and the transfer continues with an HTTP Range
  request; if the server ignores Range, it safely restarts from the
  beginning. Transient failures retry automatically up to three times
  with growing intervals (HTTP 4xx other than 408/429 are not
  retried). The progress display now shows transfer speed and
  estimated time remaining, and free disk space is checked before a
  download starts, so it fails immediately with a clear error instead
  of after gigabytes of transfer. Size and SHA-256 verification are
  unchanged.
- **Installer image fix**: the image in the top-right of the installer
  wizard was a wide 150×57 logo squeezed into a near-square frame. It
  is now a square logo composition, and both wizard images ship in
  100%–400% sizes so they stay sharp on high-DPI displays.
- **RAM estimate fix**: weights placed on the GPU were also counted
  toward system RAM, so full-GPU loads could be rejected by
  `--ram-budget-mib` on an inflated estimate. Only CPU-resident memory
  is counted now. The budget-exceeded error shows a breakdown (CPU
  weights / KV cache / workspace) in GiB with suggested remedies, and
  the load log reports the backend, GPU layer count, and estimated
  RAM.

### Carried over from v1.0.0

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
  upgrade and uninstall by default.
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
  multi-GPU are out of scope for v1.1.0.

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
- The new download resume path, the banner self-healing with a stale
  saved URL, and the installer artwork have passed automated tests
  and CI, but final confirmation on a real Windows machine (interrupt
  and resume a real download, run the built installer) is still in
  progress. If Range resume is not honored by the network path, the
  download restarts from the beginning instead of failing.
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

NEXUS v1.1.0 は v1.0.0 の上に積む使い勝手の改善リリースです。Web GUIの
ライトテーマ刷新とアップデート確認、モデルダウンロードのレジュームと
リトライ、インストーラー画像の修正が中心です。推論Runtime（NEXUS独自の
C++20エンジン、CPU / Vulkan バックエンド、GGUF対応）のモデル形式は
従来通りで、`%LOCALAPPDATA%\NEXUS` のモデル・会話・設定は
アップグレードでも保持されます。

### 新しい内容

- **GUIアップデート確認**：GUI起動後、サーバー接続が取れた時点で一度だけ
  GitHubの `heru0729/NEXUS` 最新リリースを確認します。新しいバージョンが
  あれば、閉じられるバナーでリリースページへ案内し、閉じるとその
  バージョンでは再表示しません。送信するのはその通常のHTTPSリクエスト
  のみで、会話や設定がPCの外に出ることはありません。設定画面の
  「アップデートを確認する」で無効化でき、オフライン等で確認に失敗した
  場合は何も表示しません。
- **GUIライトテーマ刷新**：Web GUIをBLAYCEサイトと同じライトテーマ
  （白地・青アクセント）に変更しました。従来のダークな見た目から、
  明るくシンプルで分かりやすい画面になっています。レイアウトと機能は
  従来通りです。
- **「nexus-server に接続できません」バナーの修正**：チャットが動いている
  のにバナーが残ることがありました。原因は、保存済み接続先URLの
  オリジンがページと食い違う場合（例：`localhost:8080` と
  `127.0.0.1:8080` はブラウザが別オリジンとしてブロックします）と、
  状態確認の競合で古い結果が上書きすることでした。同一ポートの
  ループバックURLは同一オリジンとして扱い、古い保存済みURLは
  同一オリジンが応答すれば自動で修復されます。バナーは応答が返った
  瞬間に消え、2回連続で失敗した場合にだけ表示され、✕で閉じられます。
- **モデルダウンロードのレジューム**：カタログダウンロードをキャンセル
  したり途中で切れたりしても、途中までのファイルは保持されます。
  ボタンが「続きからダウンロード」になり、HTTP Rangeで続きから再開
  します。サーバーがRangeを受け付けない場合は安全に最初からやり直し
  ます。一時的な失敗は間隔を伸ばしながら最大3回まで自動リトライします
  （408/429以外のHTTP 4xxは再試行しません）。進捗には転送速度と残り
  時間が表示され、開始前に空き容量を確認するので、数GB転送してから
  落ちるのではなく、足りなければ即座に分かりやすいエラーになります。
  サイズとSHA-256の検証は従来通りです。
- **インストーラー画像の修正**：インストーラー右上の画像は、150×57の
  横長ロゴがほぼ正方形の枠に潰されて表示されていました。正方形構図の
  ロゴに作り直し、ウィザード画像は両方とも100%〜400%の複数サイズを
  同梱するので、高DPI表示でもぼやけません。
- **RAM見積もりの修正**：GPUに配置した重みまでシステムRAMに数えて
  いたため、フルGPUロードが `--ram-budget-mib` で過大な見積もりに
  よって弾かれることがありました。CPU常駐分だけを数えるよう修正
  しました。予算超過エラーは内訳（CPU重み／KVキャッシュ／
  ワークスペース）をGiB表記と対処法付きで表示し、ロード完了ログには
  バックエンド・GPUレイヤー数・推定RAMが出ます。

### v1.0.0 から引き継ぐ内容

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
  アップグレード・アンインストールでも既定では保持されます。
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
  マルチGPUも v1.1.0 の範囲外です。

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
- 新しいダウンロードレジューム、古い保存済みURLでのバナー自己修復、
  インストーラー画像は自動テストとCIを通過していますが、実Windows
  マシンでの最終確認（実ダウンロードの中断→再開、ビルド済み
  インストーラーの実行）は継続中です。経路上でRange再開が効かない
  場合は、失敗ではなく最初からの再ダウンロードにフォールバックします。
- セッションのリネーム、セッション内バックエンド切替、MCP・ログ表示の
  GUI操作は未実装です。
- GUIはブラウザで開く形です。トレイアプリは起動と状態表示のための
  もので、別のチャットウィンドウではありません。

### 配布ファイル

- `NEXUS-Setup.exe` — Windows x64 インストーラー（トレイアプリ同梱）
- `NEXUS-windows-x64.zip` — Windows x64 パッケージ（GUI・トレイアプリ同梱）
- `checksums.txt` — SHA-256 チェックサム
- `RELEASE_NOTES.md` — 本リリースノート
