# NEXUS v1.0.0

## English

NEXUS v1.0.0 is a GUI-first release. The main interface is a
**Web GUI** served by the local API server `nexus-server` and opened in
your browser. The inference runtime itself — NEXUS's own C++20 engine
with CPU / Vulkan backends and GGUF support — is unchanged, and your
model files and user data keep their existing formats and locations.

### Highlights

- **Tray-resident app and installer**: `NEXUS-Setup.exe` installs
  NEXUS without administrator rights and goes straight from install
  to the GUI in your browser. NEXUS then lives in the Windows system
  tray (`nexus-tray.exe`): click the tray icon to open the GUI,
  right-click for model status, the start-at-login toggle, and quit.
  The server runs in the background with no console window, and
  start-at-login can be turned on or off at any time from the tray
  menu. Your models, conversations, and settings under
  `%LOCALAPPDATA%\NEXUS` are kept across install, upgrade, and
  uninstall. The installer is not code-signed yet, so Windows
  SmartScreen may warn on first run; choose "More info" and then
  "Run anyway" to continue.
- **One-click startup**: double-click the "NEXUS" shortcut, or run
  `nexus server --open`, and the server starts and opens the GUI in
  your browser. No model argument is required: the GUI opens even with
  no model loaded, and the last model you used is remembered in
  `preferences.ini` and reloaded automatically on the next start.
- **Model catalog downloads**: all 10 built-in catalog models can be
  downloaded from the GUI with one click, with progress display,
  cancellation, and SHA-256 verification before the file is placed in
  the model folder. Qwen2.5-7B-Instruct is marked as the recommended
  model. Downloaded models can be loaded immediately after the
  download finishes.
- **Installed models**: GGUF files already in the model folder are
  listed in the GUI with their size and architecture support, and can
  be loaded with one click.
- **Gemma 2 / Phi-3.5 inference**: the runtime now implements the
  gemma2 and phi3 architectures in addition to llama and qwen2, so
  every model in the catalog can run. Gemma 2 and Phi-3.5 currently
  run on the CPU backend; the Vulkan backend covers llama and qwen2,
  and the server falls back to CPU with a stated reason for the other
  architectures. Real-file validation of Gemma 2 / Phi-3.5 generation
  quality is still in progress.
- **Chat**: conversation history in the sidebar, model selection,
  streaming replies, stop generation, Markdown rendering, copy button,
  token usage and measured tok/s, text-file attachments, and
  Markdown / text export of conversations.
- **Saved conversations**: conversation files in
  `%LOCALAPPDATA%\NEXUS\conversations\*.txt` are listed in the sidebar
  when present and can be imported into the GUI history, or deleted all
  at once with the delete-all button (with confirmation). Importing
  does not modify the original files.
- **Dashboard**: real server and node data from `/health` and
  `/v1/node`. Anything that cannot be measured is shown as unavailable
  rather than estimated.
- **Settings**: connection URL, API key, generation parameters
  (temperature / top_p / top_k / max tokens) as sliders with a custom
  toggle for direct numeric entry, system prompt, and response
  language saved to `preferences.ini`. When the response language is
  automatic and the browser language is Japanese, a Japanese-only
  instruction is added automatically; the default prompt itself is
  language-neutral.
- **Mobile layout**: the sidebar becomes a drawer on narrow screens.
  When the server is unreachable, a banner says so explicitly — no
  dummy data is shown.
- **DeepSeek-R1-Distill-Qwen support**: the `deepseek-r1-qwen`
  tokenizer name and the DeepSeek chat template
  (`<｜User｜>` / `<｜Assistant｜>`) are now recognised, so the catalog's
  DeepSeek-R1-Distill-Qwen-7B loads and chats with its native format.
- **Faster first reply**: the implicit default context is now capped
  at 8192 instead of the model maximum (131072 on 7B-class models),
  which previously inflated the KV-cache estimate and pushed GPU
  placement into a slow hybrid/CPU split; the default system prompt
  is shorter, and the GUI now shows generation tok/s plus time to
  first token. Pass `--context` explicitly for longer contexts.

### Your data

- Models (`%LOCALAPPDATA%\NEXUS\models`), saved conversations
  (`%LOCALAPPDATA%\NEXUS\conversations`), and settings
  (`%LOCALAPPDATA%\NEXUS\preferences.ini`) are unchanged and are kept on
  uninstall by default.
- GUI conversations are stored in the browser's localStorage.
- Model weights are not bundled in the package; download them from the
  GUI catalog or place a compatible GGUF file in the model folder.

### Requirements

- Windows 11 x64 (the packaged release), with either the CPU backend
  or a compatible Vulkan device and driver.
- A modern browser on the same PC (the server binds to localhost by
  default).
- Internet access for catalog downloads. Linux is covered by CPU
  builds and CI tests but has no official package in this release.
  CUDA / HIP / Metal / ARM64 / multi-GPU are out of scope for v1.0.0.

### Security and privacy

- Inference runs entirely locally; no cloud account is needed.
- Catalog downloads come only from the built-in catalog entries, are
  fetched over HTTPS, and are verified against the catalog SHA-256
  before use.
- GUI static files are served without an API key so the page can load;
  API routes keep their existing authentication (`--api-key`).
- Keep the API server on localhost unless you deliberately configure
  authentication and a safe network setup.
- The server never executes model-generated tool calls automatically.

### Known limitations

- Gemma 2 and Phi-3.5 run on CPU only in this release, and their
  generation quality with the catalog files is still being validated
  on real hardware. For Phi-3.5, starting with a smaller context
  (for example `--context 4096`) is recommended.
- Catalog downloads cannot be resumed if interrupted; start the
  download again.
- Session rename, in-session backend switching, and MCP / log
  management in the GUI are not yet available.
- The GUI runs in the browser; the tray app is a launcher and
  status menu, not a separate chat window.

### Assets

- `NEXUS-Setup.exe` — Windows x64 installer (tray app included)
- `NEXUS-windows-x64.zip` — Windows x64 package (GUI and tray app included)
- `checksums.txt` — SHA-256 checksums
- `RELEASE_NOTES.md` — these notes

---

## 日本語

NEXUS v1.0.0 は GUI ファーストのリリースです。主インターフェースは
ローカルAPIサーバー `nexus-server` が配信しブラウザで開く
**Web GUI** です。推論Runtime自体（NEXUS独自のC++20エンジン、
CPU / Vulkan バックエンド、GGUF対応）は従来通りで、モデルファイルや
ユーザーデータの形式・保存場所も変更ありません。

### 主な内容

- **トレイ常駐アプリとインストーラー**：`NEXUS-Setup.exe` で
  管理者権限なしにインストールでき、完了後そのままブラウザでGUIが
  開きます。NEXUSはタスクトレイに常駐し（`nexus-tray.exe`）、
  アイコンのクリックでGUI表示、右クリックメニューでモデル状態確認・
  ログイン時自動起動の切替・終了ができます。サーバーはコンソール窓
  なしでバックグラウンド動作し、自動起動はトレイメニューからいつでも
  ON/OFFできます。`%LOCALAPPDATA%\NEXUS` のモデル・会話・設定は
  インストール・アップグレード・アンインストールでも保持されます。
  インストーラーは未署名のため、初回実行時にWindows SmartScreenの
  警告が出る場合があります。その場合は「詳細情報」→「実行」で
  進めてください。
- **ワンクリック起動**：ショートカット「NEXUS」のダブルクリック、
  または `nexus server --open` で、サーバー起動とブラウザでのGUI表示
  まで一気に進みます。モデル引数は不要で、モデル未ロードでもGUIが
  開きます。前回使ったモデルは `preferences.ini` に記憶され、次回起動
  時に自動で再開されます。
- **カタログダウンロード**：組み込みカタログの全10モデルをGUIから
  ワンクリックでダウンロードできます。進捗表示・キャンセルに対応し、
  モデルフォルダへ配置する前にSHA-256検証を行います。
  Qwen2.5-7B-Instruct には「おすすめ」表示があります。ダウンロード
  完了後はそのまま読み込めます。
- **インストール済みモデル**：モデルフォルダ内のGGUFファイルが
  サイズとアーキテクチャ対応付きで一覧表示され、ワンクリックで
  読み込めます。
- **Gemma 2 / Phi-3.5 推論対応**：Runtimeに llama / qwen2 に加えて
  gemma2 / phi3 アーキテクチャを実装し、カタログの全モデルが実行
  可能になりました。Gemma 2 と Phi-3.5 は現時点でCPUバックエンド
  実行です。Vulkanバックエンドは llama / qwen2 対応で、他アーキ
  テクチャでは理由を表示してCPUへフォールバックします。Gemma 2 /
  Phi-3.5 の実ファイルでの生成品質の検証は継続中です。
- **チャット**：サイドバーの会話履歴、モデル選択、ストリーミング
  表示、生成停止、Markdown表示、コピーボタン、トークン使用量と
  実測 tok/s、テキストファイル添付、会話の Markdown / テキスト
  書き出し。
- **保存済み会話**：`%LOCALAPPDATA%\NEXUS\conversations\*.txt` の
  会話ファイルがある場合、サイドバーに一覧表示され、GUIの会話履歴へ
  取り込めます。全削除ボタン（確認あり）で一括削除も可能です。
  取り込みでは元のファイルは変更されません。
- **ダッシュボード**：`/health` と `/v1/node` の実データ表示。
  取得できない項目は推測せず「取得不可」と表示します。
- **設定**：接続先URL、APIキー、生成パラメータ
  （temperature / top_p / top_k / 最大生成トークン）のスライダーと、
  カスタム時の数値直接入力、システムプロンプト、`preferences.ini` に
  保存される応答言語。応答言語が auto でブラウザ言語が日本語の場合は
  日本語固定の指示が自動で追加されます。既定プロンプト自体は
  言語中立です。
- **スマホ表示**：狭い画面ではサイドバーがドロワー表示になります。
  サーバー未接続時はバナーで明示し、ダミーデータは表示しません。
- **DeepSeek-R1-Distill-Qwen 対応**：`deepseek-r1-qwen` トークナイザ名と
  DeepSeek チャットテンプレート（`<｜User｜>` / `<｜Assistant｜>`）を
  認識するようになり、カタログの DeepSeek-R1-Distill-Qwen-7B が
  読み込めて本来の形式で会話できます。
- **初回応答の高速化**：既定コンテキストをモデル最大値（7B系で
  131072）ではなく8192に制限しました。従来はKVキャッシュ見積もりが
  膨らんでGPU配置が遅いハイブリッド／CPU寄りになっていました。
  既定システムプロンプトも短縮し、GUIには生成 tok/s と初回応答までの
  秒数を表示します。長いコンテキストが必要な場合は `--context` を
  明示してください。

### データについて

- モデル（`%LOCALAPPDATA%\NEXUS\models`）、保存済み会話ファイル
  （`%LOCALAPPDATA%\NEXUS\conversations`）、設定
  （`%LOCALAPPDATA%\NEXUS\preferences.ini`）は従来通りで、
  アンインストールでも既定では保持されます。
- GUIの会話履歴はブラウザの localStorage に保存されます。
- モデル重みはパッケージに同梱されません。GUIカタログから
  ダウンロードするか、互換GGUFファイルをモデルフォルダへ置いて
  ください。

### 必要環境

- Windows 11 x64（パッケージ配布対象）。CPUバックエンド、または
  互換性のあるVulkanデバイスとドライバ。
- GUI表示用のモダンブラウザ（サーバーと同じPCで開く想定。
  既定では localhost バインド）。
- カタログダウンロードにはインターネット接続が必要です。Linuxは
  CPUビルドとCIテストの対象ですが、本リリースの公式パッケージ
  配布はありません。CUDA / HIP / Metal / ARM64 / マルチGPUも
  v1.0.0 の範囲外です。

### セキュリティとプライバシー

- 推論はローカルで完結し、クラウドアカウントは不要です。
- カタログダウンロードは組み込みカタログのエントリのみを対象とし、
  HTTPSで取得してカタログのSHA-256で検証してから使用します。
- GUIの静的ファイルはページ表示のためAPIキーなしで配信されますが、
  APIルートの認証は従来通りです（`--api-key` 指定時）。
- APIサーバーは、認証と安全なネットワーク構成を意図的に設定した場合
  を除き、localhost のままにしてください。
- モデルが生成したツール呼び出しをサーバーが自動実行することは
  ありません。

### 既知の制限

- Gemma 2 と Phi-3.5 は本リリースではCPU実行のみで、カタログ
  ファイルでの生成品質は実機検証を継続中です。Phi-3.5 は小さい
  context（例：`--context 4096`）から始めることを推奨します。
- カタログダウンロードは中断時のレジュームに未対応です。再度
  ダウンロードしてください。
- セッションのリネーム、セッション内バックエンド切替、
  MCP・ログ表示のGUI操作は未実装です。
- GUIはブラウザで開く形です。トレイアプリは起動と状態表示の
  ためのもので、別のチャットウィンドウではありません。

### 配布ファイル

- `NEXUS-Setup.exe` — Windows x64 インストーラー（トレイアプリ同梱）
- `NEXUS-windows-x64.zip` — Windows x64 パッケージ（GUI・トレイアプリ同梱）
- `checksums.txt` — SHA-256 チェックサム
- `RELEASE_NOTES.md` — 本リリースノート
