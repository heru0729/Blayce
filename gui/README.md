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
- **モデル**: 現在読み込まれているモデルの実データ表示、GGUF パス指定での
  load / cancel / unload。推論対応は llama 系と qwen2 系のみで、
  mistral / gemma / phi 系は閲覧のみ（推論未実装）である旨を表示します。
- **ダッシュボード**: `/health` と `/v1/node` の実データのみ表示。
  取得できない項目（CPU 使用率など）は「取得不可」と表示します。
- **設定**: 接続先URL、APIキー、temperature / top_p / top_k /
  最大生成トークン、システムプロンプト。localStorage に保存されます。

サーバー未接続時はバナーで明示し、ダミーデータは表示しません。

## 未実装・未互換事項

- **会話保存は既存 `conversations` 形式と未互換です。** 現在はブラウザの
  localStorage（キー `nexus.gui.conversations.v1`）に単純な JSON
  （`{id, title, createdAt, updatedAt, model, messages:[{role, content, usage, elapsedMs}]}`）
  で保存しています。Phase 0（tui.cpp の会話形式棚卸し）完了後に移行を検討します。
- インストール済みモデルファイルの一覧 API が無いため、モデル画面には
  読み込み中／済みのモデルだけが表示されます。カタログダウンロード、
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
| 3 | モデル管理 | 部分実装（load/unload/status のみ。一覧・DL は API 追加待ち） |
| 4 | ダッシュボード＋設定＋開発者サービス | 部分実装（実測表示と生成設定のみ） |
| 5 | CLI 簡素化（tui.cpp 削除） | 未着手（GUI 代替確認後） |
| 6 | パッケージング | 未着手 |
