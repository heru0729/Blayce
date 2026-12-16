# NEXUS Web GUI

nexus-server が配信する、依存なしの静的フロントエンドです（HTML/CSS/JS、ビルド不要）。
Runtime には直接触らず、既存の OpenAI 互換 API（`/v1/chat/completions` の SSE 等）
だけを使います。

## 起動方法

通常はタスクトレイ常駐（`nexus-tray.exe`）から起動します。
`NEXUS-Setup.exe` または `install.ps1` でインストールすると、
スタートメニューの「NEXUS」ショートカット（と、任意でWindows
ログイン時の自動起動）がトレイ常駐を起動し、ローカルサーバーを
立ち上げて既定ブラウザに GUI を開きます。終了はトレイアイコンの
メニューから行います。インストーラーは未署名のため SmartScreen
警告が出る場合があります（「詳細情報」→「実行」で続行。詳細は
[docs/INSTALL.md](../docs/INSTALL.md)）。

手動で起動する場合は次のとおりです。

1. nexus-server を起動します（モデル指定は任意）。

   ```powershell
   nexus server --open
   ```

   `--open` で既定ブラウザに GUI が開きます。`--model` を省略すると、
   前回正常に読み込んだモデル（`preferences.ini` の `last_model`）が
   あれば自動で再開し、無ければモデル未読み込みのまま GUI が開きます。
   その場合はモデル画面のカタログからダウンロードするか、
   インストール済みモデルを読み込んでください（おすすめは
   Qwen2.5-7B-Instruct）。明示的に指定する場合は
   `nexus-server --model C:\path\to\model.gguf` も使えます。

   `gui/` ディレクトリが実行ファイルの隣かカレントディレクトリにあり、
   中に `index.html` があれば、GUI 配信は自動で有効になります。
   起動ログに `Web GUI: http://127.0.0.1:8080/` と表示されます。

2. ブラウザで `http://127.0.0.1:8080/` を開きます。

### オプション

| オプション | 意味 |
|---|---|
| `--gui-dir PATH` | GUI ファイルのあるディレクトリを明示指定 |
| `--no-gui` | GUI 配信を無効化（API のみ） |
| `--open` | 起動成功後に既定ブラウザで GUI を開く（Windows。失敗時は開かない） |
| `--model PATH` | 起動時に読み込むモデル（任意。省略時は前回モデルを再開） |
| `--api-key TOKEN` | API 認証。GUI の設定画面で同じキーを入力してください |

- GUI の静的ファイル（`/`、`/gui/*`、`/styles.css` 等）は API キーなしで配信されます。
  API ルートの認証は従来通りです。
- 配信できる拡張子は html/css/js/json/svg/png/jpg/gif/ico/webp/woff/woff2/txt のみ。
  GUI ディレクトリ外へのパストラバーサルは拒否されます。
- 別オリジンで GUI を開く場合（ファイル直接オープン等）は、設定画面の
  「接続先URL」にサーバーURLを入れ、サーバー側に `--cors-origin` の指定が
  必要になる場合があります。通常はサーバー配信のまま使うのが簡単です。

## 画面

- **チャット**: 会話履歴（サイドバー）、モデル選択、SSE ストリーミング表示、
  生成停止、簡易 Markdown（コードブロック/見出し/リスト/太字/インラインコード、
  HTML エスケープ済み）、コピー、usage と実測 tok/s 表示。
  テキストファイル添付（📎、1ファイル256KiB・合計512KiBまで、内容は
  ユーザーメッセージに含めて送信）と、会話の Markdown / テキスト書き出し
  （上部の ⬇ MD / ⬇ TXT）に対応。
- **保存済み会話**: サイドバーに `conversations/*.txt` を一覧表示し、
  「取り込む」で localStorage 会話へインポートできます（取り込みでは
  元ファイルは変更されません）。保存済み会話がある場合は
  「保存済み会話を全削除」ボタンも表示され、確認のうえ全件削除できます
  （元に戻せません）。
- **モデル**: 現在読み込まれているモデルの実データ表示、GGUF パス指定での
  load / cancel / unload、インストール済みモデル（モデルフォルダ内の
  GGUF）の一覧とワンクリック読み込み。組み込みカタログ（全10モデル）の
  一覧・検索と、サーバー経由ダウンロード（進捗バー・キャンセル・
  SHA-256 検証・完了後の読み込みボタン）に対応します。
  推論対応は llama / qwen2 / gemma2 / phi3 系です（gemma2 / phi3 は
  CPU 推論で、Vulkan 指定時は CPU にフォールバックします。実ファイルでの
  動作は未検証です）。Qwen2.5-7B-Instruct には
  「おすすめ」バッジが付きます。ダウンロードは同時1件までで、
  既存ファイルは上書きされません。モデル未読み込み時のチャット
  空状態からもモデル画面へ誘導されます。
- **ダッシュボード**: `/health` と `/v1/node` の実データのみ表示。
  取得できない項目（CPU 使用率など）は「取得不可」と表示します。
- **設定**: 接続先URL、APIキー、temperature / top_p / top_k /
  最大生成トークン（スライダー＋カスタム時の数値直接入力）、
  システムプロンプト（空欄 = 既定プロンプト）、
  応答言語（`preferences.ini` に保存）。
  応答言語以外は localStorage に保存されます。
  応答言語が auto でカスタムプロンプトも無い場合、ブラウザ言語が
  日本語のときだけ日本語固定の指示を既定プロンプトに追加します
  （既定プロンプト自体は言語中立）。

サーバー未接続時はバナーで明示し、ダミーデータは表示しません。

## 未実装・未互換事項

- **会話保存は既存 `conversations` 形式と未互換です。** 現在はブラウザの
  localStorage（キー `nexus.gui.conversations.v1`）に単純な JSON
  （`{id, title, createdAt, updatedAt, model, messages:[{role, content, usage, elapsedMs}]}`）
  で保存しています。保存済み会話ファイルの仕様は下記を参照。
  ファイルからのインポートは実装済み（読み取り専用）ですが、GUI会話を
  その形式で書き戻すことはしません。
- カタログダウンロードは Windows（WinHTTP）のみ対応です。失敗・
  キャンセル時は `.part` ファイルを保持し、次回開始時に続きから
  再開します（一時的な失敗は自動で最大3回まで再試行）。進捗には
  速度と残り時間の目安を表示します。実機での大容量ダウンロード
  確認は未検証です。
  モデルのインポート・削除は GUI 未実装です。
- バックエンド切替（CPU/Vulkan）、MCP 管理、ログ表示は未実装です
  （サーバー再起動時の `--backend` 等で指定してください）。
- ダッシュボードのメトリクスは `/v1/node` が返す範囲のみです。
- Tauri 等のデスクトップアプリ化は未着手です（GUI コードはそのまま流用可能な構成）。

## 保存済み会話ファイル形式

`conversations/` に保存される会話ファイルの形式です。
`nexus sessions` で一覧できます。GUI は
`GET /v1/saved-conversations`（一覧）と
`GET /v1/saved-conversations/{file}`（取得、読み取り専用・
パストラバーサル対策済み）で読み込み、インポートできます。
全削除は `DELETE /v1/saved-conversations`（直下の `.txt` のみ、
非再帰、シンボリックリンクは対象外）です。

- 保存先: `%LOCALAPPDATA%\NEXUS\conversations\<名前>.txt`
  （Linux はデータディレクトリ配下 `conversations/`）。UTF-8 テキスト。
- ファイル名: 名前をサニタイズ（`< > : " / \ | ? *` と制御文字を `-` に
  置換、末尾の空白・ドット除去、80 文字上限、空なら `session`）して
  `.txt` を付与。既定名は `session-<タイムスタンプ>`。
- 先頭ヘッダー3行:
  ```
  # NEXUS session
  # name: <サニタイズ済み名前>
  # created: <日時表示>
  ```
- 本文: ユーザー発言は `You: `、アシスタント応答は `NEXUS: `
  （`Assistant: ` 表記も読み込み可）で始まる行。複数行メッセージは
  そのまま継続行として書かれる。
- エスケープ: 継続行が `You: ` / `NEXUS: ` / `Assistant: ` / `\` で
  始まる場合、行頭に `\` を1つ付けて保存し、読み込み時に外す。
- info/error ロールのメッセージは保存されない。
- 保存のたびに同内容が `conversations/last-chat.txt` にもコピーされる
  （そのファイル自体を保存した場合を除く）。書き込みは `.tmp` 経由の
  置換で行われる。
- 読み込み時: ヘッダー前の `#` 行は読み飛ばし、ロール行でない先頭の
  非空行は info メッセージとして扱う。

## 未実装の機能

- セッションのリネーム
- カタログの recommend/info 詳細とダウンロード実行
- undo/redo、生成キューの保留表示、セッションタブ
- セッション内ベンチマーク（`nexus benchmark` コマンドで可能）、
  セッション内バックエンド切替（サーバー起動時指定のみ）
- ハードウェア/統計表示の一部（ダッシュボードは
  `/health` + `/v1/node` の範囲のみ）
- 発言中の明示的な言語指定の自動検出

## パッケージング

- `scripts/package-release.ps1` は `gui/` 一式を `bin/gui/`
  （nexus-server.exe の隣）に同梱し、`nexus.exe` /
  `nexus-server.exe` / `nexus-tray.exe` の3実行ファイルを必須として
  検証します。SHA-256（checksums.txt）も生成します。トレイ常駐は
  ポータブルテストでは存在確認のみで実行しません。
- `scripts/build-installer.ps1` はステージ済みパッケージから
  Inno Setup（`installer/NEXUS.iss`）で `NEXUS-Setup.exe` をビルドし、
  その SHA-256 を checksums.txt に追記します。
- `scripts/install.ps1` は GUI 入りパッケージを検証し、
  スタートメニューの「NEXUS」ショートカットを `nexus-tray.exe`
  指向で作成、ログイン時自動起動（HKCU Run、既定ON、
  `-NoAutoStart` で無効）を登録して、完了後にトレイ常駐を
  起動します（GUI がブラウザで開きます）。
- 配布IDは `format=2` / `interface=unified-cli` で、`DISTRIBUTION` に
  `gui=web` 行を含みます。既存インストールの `update.ps1` も同じIDを
  要求するため、ID変更はアップデート互換に影響します。
