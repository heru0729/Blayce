# NEXUS v1.0.0

## English

NEXUS v1.0.0 is a GUI-first release. The main interface is now a
**Web GUI** served by the local API server `nexus-server` and opened in
your browser, replacing the interactive terminal CLI. The inference
runtime itself — NEXUS's own C++20 engine with CPU / Vulkan backends and
GGUF support — is unchanged, and your model files and user data keep
their existing formats and locations.

### Highlights

- **Web GUI**: start the server with `nexus server --model <file.gguf>`
  and open `http://127.0.0.1:8080/`. No extra installation or build step
  is required; the frontend is dependency-free static files bundled in
  the package (`bin/gui/`).
- **Chat**: conversation history in the sidebar, model selection,
  streaming replies, stop generation, Markdown rendering, copy button,
  token usage and measured tok/s, text-file attachments, and
  Markdown / text export of conversations.
- **Models**: view the loaded model, load / cancel / unload by GGUF
  path, and browse the built-in model catalog with search. Inference
  support is clearly marked: llama and qwen2 family GGUFs can run;
  mistral / gemma / phi entries are metadata browsing only.
- **Legacy sessions**: session files from the old interactive CLI
  (`%LOCALAPPDATA%\NEXUS\conversations\*.txt`) are listed in the sidebar
  and can be imported into the GUI history, or deleted all at once with
  the delete-all button (with confirmation). Importing does not modify
  the original files.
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

### Removed: interactive terminal CLI

Running `nexus` with no arguments no longer opens an interactive
screen; it prints help and GUI startup guidance. Developer and
administrator commands remain available: `info` / `status` / `doctor` /
`config` / `runtime` / `models` / `generate` / `benchmark` / `server` /
`sessions` / `update` / `uninstall`.

### Your data

- Models (`%LOCALAPPDATA%\NEXUS\models`), legacy conversations
  (`%LOCALAPPDATA%\NEXUS\conversations`), and settings
  (`%LOCALAPPDATA%\NEXUS\preferences.ini`) are unchanged and are kept on
  uninstall by default.
- GUI conversations are stored in the browser's localStorage.
- Model weights are not bundled; bring a compatible GGUF file
  (llama or qwen2 family).

### Requirements

- Windows 11 x64 (the packaged release), with either the CPU backend
  or a compatible Vulkan device and driver.
- A modern browser on the same PC (the server binds to localhost by
  default).
- A compatible GGUF model file. Linux is covered by CPU builds and CI
  tests but has no official package in this release. CUDA / HIP /
  Metal / ARM64 / multi-GPU are out of scope for v1.0.0.

### Security and privacy

- Inference runs entirely locally; no cloud account is needed.
- GUI static files are served without an API key so the page can load;
  API routes keep their existing authentication (`--api-key`).
- Keep the API server on localhost unless you deliberately configure
  authentication and a safe network setup.
- The server never executes model-generated tool calls automatically.

### Known limitations

- Catalog downloads are not implemented in the GUI; use the distributor
  links in the catalog, place the GGUF in the model folder, and load it
  by path.
- Session rename, agent mode (Plan/Build), in-session backend
  switching, and MCP / log management in the GUI are not yet available.
- There is no desktop-app wrapper yet; the GUI runs in the browser.

### Assets

- `NEXUS-windows-x64.zip` — Windows x64 package (GUI included)
- `checksums.txt` — SHA-256 checksums
- `RELEASE_NOTES.md` — these notes

---

## 日本語

NEXUS v1.0.0 は GUI ファーストのリリースです。主インターフェースが
対話型ターミナルCLIから、ローカルAPIサーバー `nexus-server` が配信し
ブラウザで開く **Web GUI** に変わりました。推論Runtime自体
（NEXUS独自のC++20エンジン、CPU / Vulkan バックエンド、GGUF対応）は
従来通りで、モデルファイルやユーザーデータの形式・保存場所も
変更ありません。

### 主な内容

- **Web GUI**：`nexus server --model <file.gguf>` でサーバーを起動し、
  ブラウザで `http://127.0.0.1:8080/` を開くだけで使えます。追加の
  インストールやビルドは不要です（依存なしの静的フロントエンドを
  パッケージに同梱、`bin/gui/`）。
- **チャット**：サイドバーの会話履歴、モデル選択、ストリーミング表示、
  生成停止、Markdown表示、コピーボタン、トークン使用量と実測 tok/s、
  テキストファイル添付、会話の Markdown / テキスト書き出し。
- **モデル**：読み込み中モデルの表示、GGUFパス指定での
  load / cancel / unload、組み込みカタログの一覧・検索。推論対応は
  明示され、llama 系と qwen2 系のGGUFが実行可能で、mistral / gemma /
  phi 系はメタデータ閲覧のみです。
- **旧セッション**：旧対話CLIの会話ファイル
  （`%LOCALAPPDATA%\NEXUS\conversations\*.txt`）をサイドバーに一覧表示し、
  GUIの会話履歴へ取り込めます。全削除ボタン（確認あり）で一括削除も
  可能です。取り込みでは元のファイルは変更されません。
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

### 廃止：対話型ターミナルCLI

`nexus` を引数なしで起動しても対話画面は開かず、ヘルプとGUI起動案内を
表示します。開発者・管理者向けコマンドは従来通り使えます：
`info` / `status` / `doctor` / `config` / `runtime` / `models` /
`generate` / `benchmark` / `server` / `sessions` / `update` /
`uninstall`。

### データについて

- モデル（`%LOCALAPPDATA%\NEXUS\models`）、旧会話ファイル
  （`%LOCALAPPDATA%\NEXUS\conversations`）、設定
  （`%LOCALAPPDATA%\NEXUS\preferences.ini`）は従来通りで、
  アンインストールでも既定では保持されます。
- GUIの会話履歴はブラウザの localStorage に保存されます。
- モデル重みは同梱されません。互換GGUFファイル
  （llama系 / qwen2系）を別途用意してください。

### 必要環境

- Windows 11 x64（パッケージ配布対象）。CPUバックエンド、または
  互換性のあるVulkanデバイスとドライバ。
- GUI表示用のモダンブラウザ（サーバーと同じPCで開く想定。
  既定では localhost バインド）。
- 互換GGUFモデルファイル。LinuxはCPUビルドとCIテストの対象ですが、
  本リリースの公式パッケージ配布はありません。CUDA / HIP / Metal /
  ARM64 / マルチGPUも v1.0.0 の範囲外です。

### セキュリティとプライバシー

- 推論はローカルで完結し、クラウドアカウントは不要です。
- GUIの静的ファイルはページ表示のためAPIキーなしで配信されますが、
  APIルートの認証は従来通りです（`--api-key` 指定時）。
- APIサーバーは、認証と安全なネットワーク構成を意図的に設定した場合を
  除き、localhost のままにしてください。
- モデルが生成したツール呼び出しをサーバーが自動実行することは
  ありません。

### 既知の制限

- カタログからのダウンロードはGUI未実装です。カタログの配布元リンク
  から入手し、GGUFをモデルフォルダへ置いてパス指定で読み込んで
  ください。
- セッションのリネーム、エージェントモード（Plan/Build）、
  セッション内バックエンド切替、MCP・ログ表示のGUI操作は未実装です。
- デスクトップアプリ化は未着手で、現行GUIはブラウザで開く形です。

### 配布ファイル

- `NEXUS-windows-x64.zip` — Windows x64 パッケージ（GUI同梱）
- `checksums.txt` — SHA-256 チェックサム
- `RELEASE_NOTES.md` — 本リリースノート
