# NEXUS Web GUI

nexus-server が配信する、依存なしの静的フロントエンドです（HTML/CSS/JS、ビルド不要）。
Runtime には直接触らず、既存の OpenAI 互換 API（`/v1/chat/completions` の SSE 等）
だけを使います。

## 起動方法

1. nexus-server を起動します（モデルは必須）。

   ```powershell
   nexus-server --model C:\path\to\model.gguf
   ```

   `gui/` ディレクトリが実行ファイルの隣かカレントディレクトリにあり、
   中に `index.html` があれば、GUI 配信は自動で有効になります。
   起動ログに `Web GUI: http://127.0.0.1:8080/` と表示されます。

2. ブラウザで `http://127.0.0.1:8080/` を開きます。

### オプション

| オプション | 意味 |
|---|---|
| `--gui-dir PATH` | GUI ファイルのあるディレクトリを明示指定 |
| `--no-gui` | GUI 配信を無効化（API のみ） |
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
- **旧セッション**: サイドバーに `conversations/*.txt` を一覧表示し、
  「取り込む」で localStorage 会話へインポートできます（取り込みでは
  元ファイルは変更されません）。旧セッションがある場合は
  「旧セッションを全削除」ボタンも表示され、確認のうえ全件削除できます
  （元に戻せません）。
- **モデル**: 現在読み込まれているモデルの実データ表示、GGUF パス指定での
  load / cancel / unload。組み込みカタログの一覧・検索も表示し、
  推論対応（llama / qwen2 系のみ）と閲覧のみ（mistral / gemma / phi 系、
  推論未実装）を区別して明示します。取得済みファイルにはバッジが付きます。
  サーバー経由のダウンロードは未実装です（配布元リンクから入手してください）。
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
  で保存しています。旧形式の仕様は下記「旧会話ファイル形式」を参照。
  旧ファイルからのインポートは実装済み（読み取り専用）ですが、GUI会話を
  旧形式で書き戻すことはしません。
- インストール済みモデルファイルの一覧 API が無いため、モデル画面には
  読み込み中／済みのモデルだけが表示されます（カタログの「取得済み」
  バッジはカタログ記載ファイル名の存在確認のみ）。カタログダウンロード、
  インポート、削除、検証は未実装です。
- バックエンド切替（CPU/Vulkan）、MCP 管理、ログ表示は未実装です
  （サーバー再起動時の `--backend` 等で指定してください）。
- ダッシュボードのメトリクスは `/v1/node` が返す範囲のみです。
- Tauri 等のデスクトップアプリ化は未着手です（GUI コードはそのまま流用可能な構成）。

## Phase 対応表（gui-migration-plan-2026-12-14.md）

| Phase | 内容 | 状態 |
|---|---|---|
| 0 | 土台の再現確認・tui.cpp 棚卸し | 未実施（実機確認待ち） |
| 1 | GUI 基盤（骨格・接続層・デザイン） | 実装済み（本ディレクトリ） |
| 2 | チャット MVP | 実装済み（会話保存は localStorage、既存形式と未互換） |
| 3 | モデル管理 | 部分実装（load/unload/status＋カタログ表示。DL・一覧は未実装） |
| 4 | ダッシュボード＋設定＋開発者サービス | 部分実装（実測表示・生成設定・応答言語） |
| 5 | CLI 簡素化（tui.cpp 削除） | 実装済み（2026-12-14。未移植は下記参照） |
| 6 | パッケージング | スクリプト整備済み（実機検証待ち） |

## 旧会話ファイル形式（旧対話CLI、将来互換のため記録）

旧対話CLI（`cli/src/tui.cpp`、2026-12-14 削除）の `TuiSessionStore` が
使っていた形式。ユーザーデータ保全のため、ファイル自体は削除されず
`nexus sessions` で一覧できます。GUI は
`GET /v1/legacy-conversations`（一覧）と
`GET /v1/legacy-conversations/{file}`（取得、読み取り専用・
パストラバーサル対策済み）で読み込み、インポートできます。
全削除は `DELETE /v1/legacy-conversations`（直下の `.txt` のみ、
非再帰、シンボリックリンクは対象外）です。

- 保存先: `%LOCALAPPDATA%\NEXUS\conversations\<名前>.txt`
  （Linux はデータディレクトリ配下 `conversations/`）。UTF-8 テキスト。
- ファイル名: 名前をサニタイズ（`< > : " / \ | ? *` と制御文字を `-` に
  置換、末尾の空白・ドット除去、80 文字上限、空なら `session`）して
  `.txt` を付与。既定名は `session-<タイムスタンプ>`。
- 先頭ヘッダー3行:
  ```
  # NEXUS CLI session
  # name: <サニタイズ済み名前>
  # created: <日時表示>
  ```
- 本文: ユーザー発言は `You: `、アシスタント応答は `NEXUS: `
  （旧形式の `Assistant: ` も読み込み可）で始まる行。複数行メッセージは
  そのまま継続行として書かれる。
- エスケープ: 継続行が `You: ` / `NEXUS: ` / `Assistant: ` / `\` で
  始まる場合、行頭に `\` を1つ付けて保存し、読み込み時に外す。
- info/error ロールのメッセージは保存されない。
- 保存のたびに同内容が `conversations/last-chat.txt` にもコピーされる
  （そのファイル自体を保存した場合を除く）。書き込みは `.tmp` 経由の
  置換で行われる。
- 読み込み時: ヘッダー前の `#` 行は読み飛ばし、ロール行でない先頭の
  非空行は info メッセージとして扱う。

## 旧対話CLIから未移植の機能（2026-12-14 棚卸し）

削除した `tui.cpp`（6,335行）にあった業務ロジックのうち、GUI/サーバーに
代替が無いもの。勝手に消えたことにせず、ここに明記します。

代替あり（移植済み相当）:
- チャット（ストリーミング、生成停止、コピー、Markdown 表示）
- 会話履歴の一覧・新規・削除（保存先は localStorage、上記未互換）
- モデル選択・load/unload/status、生成パラメータ（temperature 等）、
  システムプロンプト入力
- カタログ本体（`shared/src/model_catalog.cpp`）と設定ファイル
  （`preferences.ini`、`shared/src/preferences.cpp`）は共有ライブラリ側に
  残存。モデル import/verify は `nexus models` コマンドに残存

移植済み（2026-12-14、`gui-features`）:
- 旧会話ファイル（`conversations/*.txt`）の GUI 読み込み・インポート
  （`GET /v1/legacy-conversations[/{file}]`、全削除は
  `DELETE /v1/legacy-conversations`）
- カタログ画面（`GET /v1/catalog`、一覧・検索・推論対応/閲覧のみの区別・
  取得済みバッジ。ダウンロードは未実装で配布元リンク案内のみ）
- 応答言語設定（`GET/POST /v1/preferences`、`preferences.ini` の
  `response_language` を読み書き。既定システムプロンプトは
  「ユーザーの言語だけで返し、翻訳を添えない」指示入りで、
  ブラウザ言語が日本語の場合は日本語固定指示も追加。
  発言中の明示的な言語指定の自動検出は未移植）
- ファイル添付（テキスト、クライアント側でプロンプトに含める方式）
- 会話の書き出し（Markdown / テキストのダウンロード）

未移植:
- セッションのリネーム
- カタログの recommend/info 詳細とダウンロード実行
- エージェントモード（Plan/Build 切替）
- undo/redo、生成キューの保留表示、セッションタブ
- セッション内ベンチマーク（`/benchmark`。`nexus benchmark` コマンドは残存）、
  セッション内バックエンド切替（`/backend`。サーバー起動時指定のみ）
- ハードウェア/統計表示の一部（`/hardware`、`/stats`。
  ダッシュボードは `/health` + `/v1/node` の範囲のみ）

## パッケージング現状と残課題（Phase 6、2026-12-14）

実施済み（スクリプト整備まで。リリース公開はしていない）:
- `scripts/package-release.ps1`: `gui/` 一式を `bin/gui/`（nexus-server.exe
  の隣）に同梱し、必須ファイル検証とポータブルテストに GUI ファイルと
  `nexus-server --help` の `--gui-dir` 対応確認を追加。SHA-256 生成
  （checksums.txt）は従来仕組みを維持。
- `scripts/install.ps1`: パッケージ検証を GUI 前提に更新
  （`bin/gui/*` 必須、`nexus --help` の Web GUI 案内確認）。完了メッセージと
  起動案内を `nexus server --model <file.gguf>` → ブラウザで
  http://127.0.0.1:8080/ に変更。モデル必須のため、インストーラーは
  サーバーを自動起動しない（案内のみ）。
- `scripts/verify-offline.ps1` / `verify-powershell-distribution.ps1`:
  GUI ファイル存在チェック追加、`--plain --help` 参照を `--help` に更新。

インストーラー停止メッセージの実態:
- 公開中の v1.0.0 パッケージは旧ビルドで、`checksums.txt` の配布マーカー
  （`# NEXUS distribution: unified-cli` / `# package-format: 2`）と
  `DISTRIBUTION` マニフェストを持たないため、現行 install.ps1 は
  「distribution is suspended」で停止する（既知レガシーハッシュも拒否）。
- つまり停止は「壊れている」のではなく、承認済みパッケージが未公開の
  ための意図的なゲート。GUI 入りパッケージを上記スクリプトで作って
  リリース資産として公開すれば、同じ install.ps1 で入る想定。

配布IDの判断（未決定・要ユーザー判断）:
- 現在は互換性のため配布IDを `format=2` / `interface=unified-cli` のまま
  維持し、`DISTRIBUTION` に `gui=web` 行だけ追加した。既存インストールの
  `update.ps1` も同じIDを要求するため、IDを変えると旧バージョンからの
  アップデートが止まる。
- `interface=web-gui` / `format=3` へ改名する場合は、install.ps1 /
  update.ps1 / package-release.ps1 / prepare-release-assets.ps1 /
  verify-powershell-distribution.ps1 の5か所を同時変更し、旧 updater
  経由の移行可否を決める必要がある。

実機検証チェックリスト（ユーザー実施）:
1. Windows でビルド後 `scripts\package-release.ps1` を実行し、ZIP 内に
   `NEXUS/bin/gui/index.html` 等と `bin/nexus-server.exe` が入ること、
   ポータブルテストが通ること。
2. `scripts\verify-powershell-distribution.ps1` で install/update/
   uninstall 経路が通ること（ユーザーデータ保全含む）。
3. クリーンな Windows 11 でインストールし、
   `nexus server --model <file.gguf>` → ブラウザで GUI が開き
   チャットできること。アンインストールで
   `%LOCALAPPDATA%\NEXUS`（models/conversations/preferences.ini）が
   残ること。
4. リリース公開（資産差し替え・バージョン方針）はユーザー許可制。
   公開するまで停止メッセージ状態は継続する。
