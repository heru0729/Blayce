# NEXUS GUI版 リリース準備計画

作成: 2026-12-14（準備のみ。リリース公開はユーザー許可制で、本書は公開を意味しない）

前提:

- GUIファースト移行は development にマージ済み（Web GUI、対話TUI削除、
  パッケージング整備）。実機（Windows）で GUI チャット動作確認済み。
- 公開中の v1.0.0 は旧ビルド（対話CLI時代）で、配布マーカー
  （`# NEXUS distribution: unified-cli` / `# package-format: 2`）と
  `DISTRIBUTION` マニフェストを持たないため、現行 install.ps1 は
  意図的なゲートとして「distribution is suspended」で停止する。
  GUI入りパッケージを公開すれば同じ install.ps1 で入る想定
  （詳細は `gui/README.md`「パッケージング現状と残課題」）。

---

## 1. バージョン方針案（要ユーザー判断）

### 選択肢

| 案 | 内容 | 長所 | 短所 |
|---|---|---|---|
| A. 1.1.0（推奨） | GUI移行をマイナー更新として公開 | 機能追加（Web GUI）＋UI置換という実態に合う。1.0.0資産と区別でき、タグ `v1.1.0` を新規に切れる | 対話CLI廃止は破壊的変更だが、SemVer厳密運用ではないため説明で補える |
| B. 2.0.0 | UI全面置換をメジャー更新として公開 | 破壊的変更（TUI廃止・未移植機能あり）を正直に表せる | 実績の薄い段階でメジャーを上げる重み。Runtime自体は無変更なので過大にも見える |
| C. 1.0.0 のまま資産差し替え | バージョン据え置きでGUI入りZIPに差し替え | 変更箇所が最小 | 同名バージョンで中身が別物になり、チェックサム・サポート・不具合報告が混乱する。既存ダウンロード者との区別も付かない。非推奨 |

### 推奨

**案A（1.1.0）**。理由: Runtime・API・データ形式は互換維持で、変わるのは
主インターフェース。破壊点（対話CLI廃止、未移植機能）はリリースノートで
明示する。タグは `v1.1.0` を新規作成し、既存 `v1.0.0` タグ・資産には触れない。

決定後に必要な作業は §3 の一覧の通り（本書では実施しない）。

---

## 2. 配布ID方針（要ユーザー判断）

現状: 配布IDは `format=2` / `interface=unified-cli` を維持し、
`DISTRIBUTION` に `gui=web` 行だけ追加済み（package-release.ps1）。

### 選択肢

| 案 | 内容 | 互換影響 |
|---|---|---|
| A. 維持（推奨） | `format=2` / `interface=unified-cli` のまま公開 | 既存インストールの update.ps1・install.ps1 がそのまま受け付ける。名前は実態（Web GUI）とずれるが、IDは識別子であって表示名ではない |
| B. 改名 | `format=3` / `interface=web-gui` へ変更 | 下記5ファイルの同時変更が必要。さらに、**既に配布済みの旧 update.ps1 は新IDを拒否する**ため、旧バージョンからの自動アップデートが止まる（手動再インストール案内が必要）。公開中v1.0.0はそもそもゲート停止中で実ユーザーの自動更新経路が機能していないため、実害は小さい可能性もあるが、断定はできない |

改名する場合の変更箇所（5ファイル）:

- `scripts/install.ps1`（マーカー定数、DISTRIBUTION の interface 検証）
- `scripts/update.ps1`（同上）
- `scripts/package-release.ps1`（DISTRIBUTION 生成、checksums マーカー、自己検証）
- `scripts/prepare-release-assets.ps1`（checksums マーカー検証）
- `scripts/verify-powershell-distribution.ps1`（期待マーカー）

### 推奨

**案A（維持）でまずGUI版を公開し、改名は将来のメジャー更新時に
移行案内とセットで検討**。名前のずれより、更新経路が止まるリスク回避を優先。
ただし「公開中v1.0.0の自動更新が実質機能していない」点から、改名するなら
今が最も安いタイミングでもある。最終判断はユーザー。

---

## 3. バージョン文字列の所在一覧（変更は方針決定後）

単一の正（source of truth）は `engine/include/nexus/runtime/version.h`。
`package-release.ps1` はここから `kVersionString` を読んで ZIP 内
`VERSION` ファイルを生成する。

### 変更が必要な箇所（1.1.0 の場合のパッチ案）

| 箇所 | 現在 | 変更案 | 備考 |
|---|---|---|---|
| `engine/include/nexus/runtime/version.h` | `kVersionMajor=1, kVersionMinor=0, kVersionPatch=0`、`kVersionString="1.0.0"` | Minor=1、`"1.1.0"` | CLI `--version`、server 起動表示、`/health` の version は全てここを参照（cli/src/main.cpp、server/src/main.cpp、server/src/http_server.cpp） |
| `CMakeLists.txt` | `project(NEXUS VERSION 1.0.0 ...)` | `VERSION 1.1.0` | 説明文 "CLI + independent Runtime" も GUI 前提に更新候補 |
| `.github/workflows/release-package.yml` | ZIP内 VERSION が `"1.0.0"` でなければ throw | `"1.1.0"` に更新、または version.h から読む形に変更 | **忘れるとCIが落ちる** |
| `scripts/prepare-release-assets.ps1` | リリースノート源が `docs\RELEASE_NOTES_1.0.0.md` 固定 | `docs\RELEASE_NOTES_GUI.md`（公開時に `RELEASE_NOTES_1.1.0.md` へ改名するか判断） | 資産名は `RELEASE_NOTES.md` にコピーされる |
| `scripts/package-release.ps1` | 同梱ドキュメント一覧に `RELEASE_NOTES_1.0.0.md`、`DEV-COMPONENTS.txt` に "NEXUS 1.0.0 developer components" | 新ノート追加・表記更新 | 旧ノートは履歴として同梱継続も可 |
| `README.md` | Release status / 1.0.0 scope 表 | 1.1.0 公開後の状態に更新 | 公開と同時 |
| `docs/CHANGELOG.md` | 対話CLI時代の記述が先頭、末尾に「1.0.0 has not yet been published」と現状と食い違う記述あり | GUI移行エントリ追加＋食い違い解消 | 公開前整理推奨 |

### 変更不要・対象外

- `sdk/typescript/package.json`（0.1.0）、`mcp/nexus_mcp.py` 等（0.1.0）:
  SDK/MCP は独自バージョン。GUI版リリースに合わせて上げるかは別判断。
- `scripts/install.ps1` / `update.ps1` の "legacy v1.0.0 TUI package"
  参照: 旧パッケージ拒否のための記述なので維持。
- `scripts/verify-powershell-distribution.ps1` の `"1.0.0-verify"`:
  検証用ダミー値。維持で問題なし。
- `tests/test_core.cpp`: `kVersionString` を参照する形のため自動追随。

---

## 4. 実機検証チェックリスト（クリーン Windows 11）

公開前にユーザーが実機で実施する手順。所要の目安と合否を記録すること。

### 4.1 事前準備

- [ ] クリーンな Windows 11 x64 環境（VM可）。管理者権限の有無を記録
- [ ] 互換モデルファイル（GGUF、llama系またはqwen2系）を1つ用意
      （例: qwen2.5-0.5b-instruct-q4_k_m.gguf）
- [ ] 検証対象ZIPと checksums.txt の SHA-256 を照合

### 4.2 パッケージ生成（開発機）

- [ ] `scripts\package-release.ps1` 実行が成功し、ポータブルテストが通る
- [ ] ZIP内に `NEXUS/bin/nexus.exe`、`NEXUS/bin/nexus-server.exe`、
      `NEXUS/bin/gui/index.html` / `app.js` / `styles.css` / `logo.svg`、
      `NEXUS/VERSION`、`NEXUS/DISTRIBUTION` が入っている
- [ ] `VERSION` の中身が決定したバージョンと一致
- [ ] `scripts\verify-powershell-distribution.ps1` が PowerShell 5.1 / 7
      の両方で通る

### 4.3 インストール（クリーン環境）

- [ ] インストーラー実行でゲート停止メッセージが出ず、Standard モードで
      完了する
- [ ] ハードウェア検出（CPU/RAM/GPU/VRAM/Vulkan）の表示が実機と一致
- [ ] モデル選択・ダウンロード（選んだ場合）が SHA-256 検証付きで完了
- [ ] PATH・ショートカット・レジストリ登録が想定通り
- [ ] 完了案内が GUI 手順（`nexus server --model ...` → ブラウザ）を指す

### 4.4 GUI動作

- [ ] `nexus server --model <file.gguf>` 起動ログに
      `Web GUI: http://127.0.0.1:8080/` が出る
- [ ] ブラウザで GUI が開き、ロゴ・接続状態「接続中」が表示される
      （未接続バナーが残らない）
- [ ] チャット送信でストリーミング応答が返り、生成停止が効く
- [ ] 会話履歴がサイドバーに残り、再読み込み後も保持される
- [ ] モデル画面・ダッシュボード・設定モーダルが開き、実データのみ表示
- [ ] `nexus` 引数なしでヘルプ＋GUI案内が出る（対話CLIが起動しない）
- [ ] `nexus status` / `doctor` / `models` / `sessions` が動作する
- [ ] 旧会話ファイルがある場合、`nexus sessions` で一覧でき、
      ファイルが消えていない

### 4.5 アップデート・アンインストールとデータ保全

- [ ] 既存インストールがある状態で `nexus update` が新パッケージを受け付ける
      （配布ID方針の実証。案B改名時はここが要確認点）
- [ ] `nexus uninstall` でアプリ・PATH・ショートカット・レジストリが消える
- [ ] アンインストール後も `%LOCALAPPDATA%\NEXUS`
      （models / conversations / preferences.ini）が残っている
- [ ] 再インストール後にモデルと旧会話がそのまま使える
- [ ] `--purge-user-data` は確認プロンプト付きで、明示した場合のみ消える

### 4.6 記録

- [ ] 実施日時、環境、ZIPのSHA-256、合否、気づいた不具合を記録し、
      公開判断の材料にする

---

## 5. release-package ワークフローの静的確認（2026-12-14）

対象: `.github/workflows/release-package.yml`（development 現行）。
実行はしていない。YAMLパースと参照整合の確認のみ。

### 確認できたこと

- YAMLとして妥当（パース成功）。
- トリガー: `workflow_dispatch`、development への push、`v*` タグ push。
  権限は `contents: read` のみで、**ワークフロー自体はリリース公開を
  行わない**（成果物アップロードまで）。公開は別途手動。
- 参照スクリプトは全て実在: `package-release.ps1`、
  `build-friend-kit.ps1`、`prepare-release-assets.ps1`、
  `verify-powershell-distribution.ps1`。
- ZIP内容検証の必須エントリに GUI ファイル
  （`NEXUS/bin/gui/index.html` / `app.js` / `styles.css`）が含まれ、
  package-release.ps1 の同梱処理（`gui/*` を `bin/gui/` へコピー）と整合。
  `logo.svg` はコピー対象に含まれるが必須チェックには無い（欠けても
  CIは通る。必須化は任意）。
- 旧GUI実行ファイル（NEXUSHub）と旧TUIドキュメントの混入チェックあり。
- 成果物定義: `dist/general-release/`（ZIP、checksums.txt、
  RELEASE_NOTES.md）と開発用（ZIP、checksums、friend-test-kit）。
  prepare-release-assets.ps1 の出力先・ファイル名と一致。

### 注意点・要更新箇所

- ZIP内 `VERSION` が `"1.0.0"` 固定で検証される。**バージョンを上げる
  場合はこの検証の更新が必須**（§3）。
- prepare-release-assets.ps1 のリリースノート源が
  `docs/RELEASE_NOTES_1.0.0.md` 固定。GUI版ノートに切り替える場合は
  スクリプト変更が必要（§3）。
- ビルドは MSYS2/MinGW + Ninja、Vulkan有効、テスト有効、CTest実行あり。
  実走可否（コンパイル・テスト通過）は未確認。development への push で
  自動実行されるため、直近の実行結果を GitHub Actions で確認すること。
- CTest は `-j 1`（直列）で timeout 60分。テスト増加で逼迫する可能性。

### 結論

静的には整合しており、現行 development で通る見込み。ただし実走結果の
確認と、バージョン変更時の固定値2か所（ワークフローの VERSION 検証、
prepare-release-assets のノート源）の更新が公開前の必須作業。

---

## 6. 要ユーザー判断事項まとめ

1. バージョン: 1.1.0（推奨）/ 2.0.0 / 1.0.0据え置き差し替え（非推奨）
2. 配布ID: format=2/unified-cli 維持（推奨）/ format=3/interface=web-gui へ改名
3. リリースノート草案（`docs/RELEASE_NOTES_GUI.md`）の内容・ファイル名
   （公開時に `RELEASE_NOTES_1.1.0.md` へ改名するか）
4. SDK/MCP のバージョン（0.1.0）を GUI版に合わせて上げるか
5. 実機検証（§4）の実施と、公開可否の最終判断
