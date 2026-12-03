# NEXUS

完全ローカルで動作する LLM プラットフォーム。**NEXUS Hub**（管理・操作
アプリケーション）と **NEXUS Runtime**（独自推論エンジン）を分離して開発します。

> **現在の状態: NEXUS 1.0.0-rc.9（AMD実機検証済み / NVIDIA・Intel・Multi-GPU未検証）**
>
> CPU では F32 と **Q8_0 / Q4_0 / Q4_1 / Q5_0 / Q5_1 / Q4_K / Q5_K / Q6_K**
> を直接量子化推論できます。Vulkan では同じ量子化GGUFを**F32展開せず直接**読み、
> フルGPU / Hybrid推論を行います。7B Mistral Q4_K_MもGPUで実機検証済みです。
> 1.0.0-rc.9 では Vulkan KV のページング/トリム、プロセス全体のGPU予約、
> VRAM/RAM予算、SSEストリーミング、API rate limit/timeout、UTF-8/日本語パス、
> APIクライアントプール、Hubの全面UI改修（ダーク/ライト、API Server管理画面、
> 空状態・オンボーディング）、Caddy TLS終端プロキシ検証、
> Linux CPUビルド（ASAN/UBSAN/Valgrind）を提供します。
>
> **NEXUS Hub**（Win32 GUI）は Runtime を直接リンクし、Chat、Model Manager、
> 直接URLダウンロード、Hardware Monitor、Benchmark Center、設定・会話永続化、
> System Prompt / Chat Template、コピー/再生成/コードコピー、History、
> 基本Markdown表示、API Serverの開始/停止・キー生成を提供します。
> NSIS per-userインストーラーも作成済みです。
>
> **未検証/未実装（RC理由）:** NVIDIA GPU / Intel GPU / ARM64、CUDA / HIP /
> Intel GPU Backend、Multi-GPU実行、GPT-2 BPE系Tokenizer、Qwen2グラフ、
> 3B/8B/14B実機検証、TLS、P2P分散推論。
> **1.0.0のスコープは単一PCローカルランナー**です（ADR 0003）。P2Pと実マルチGPUは
> 1.xの拡張候補であり、1.0.0の機能として宣伝しません。
> 詳細は [`docs/LIMITATIONS.md`](docs/LIMITATIONS.md) と
> [`docs/RELEASE_READINESS_REPORT.md`](docs/RELEASE_READINESS_REPORT.md) を参照。

## 実装状況

| 領域 | 状態 | 内容 |
|---|---|---|
| Phase 1: 基盤 | 完了 | CMake / C++20 / ログ / エラー型 / スレッドプール / GoogleTest |
| Phase 2: Runtime 基礎 | 完了 | Tensor、メモリプール、GGUF、CPU Backend、量子化デコード |
| Phase 3: 推論 | 完了 | Tokenizer、Sampling、KV Cache、Llama Transformer、Streaming |
| Phase 3.5: 量子化 | 完了 | Q8_0/Q4_0/Q4_1/Q5_0/Q5_1 直接量子化 MatMul、Mixed Weight |
| Phase 3.6: K-quant | 完了 | Q4_K/Q5_K/Q6_K 直接 CPU カーネル、実モデル一致 |
| Phase 4: Vulkan | 完了 | Compute、フル GPU、Hybrid、自動選択、Benchmark API |
| Phase 5: Hub / Chat | 完了 | Win32 GUI、非同期ロード/生成、ストリーミング、停止、保存 |
| Phase 6: Model Manager / DL | 完了 | 一覧/検査/Import/Delete、URL DL、再開、SHA-256 |
| Phase 7: Monitor / Bench | 完了 | 実ハードウェア情報、Benchmark Center、履歴永続化 |
| Phase 8: 設定 / 永続化 | 完了 | settings.ini、会話、ベンチマーク履歴の原子的保存 |
| Phase 9: インストーラー | 完了 | NSIS per-user Setup/Uninstall、初回案内、オフライン検証 |
| Phase 10: 0.5.0 | 完了 | 155テスト、GPU/CPU実機、Install/Uninstall |
| Phase 11: GPU量子化 | 完了 (Vulkan) | 8形式を直接GEMV、VRAM約1/6.5、最大175.8 tok/s |
| Phase 12: 大型モデル | 部分 | Mistral 7B CPU/GPU、16K CPU。NVIDIA/Intel/ARM未検証 |
| Phase 13: Tokenizer/Template | 部分 | 4形式のTemplate、Mistral実機一致。GPT-2 BPE未実装 |
| Phase 14: 高速化 | 部分 | 量子化GPU GEMV。Batched Prefill/Flash未実装 |
| Phase 15: Multi-GPU | 未実装 | 実機1GPUのみ。ダミー実装なし |
| Phase 16: 最適化/安定性 | 部分 | 7B 256トークン、VRAM/RAM実測。2時間Soak/Linux ASAN実施済み |
| Phase 17: セキュリティ/ライセンス | 完了 (範囲内) | MIT、URL検証、設定クランプ、SHA-256 |
| Phase 18: 1.0.0 RC | RC | RCインストーラー/ドキュメント/最終検証 |

## 推論対応マトリクス（CPU）

| 形式 | 検査 | F32変換 | 直接量子化MatMul | 完全推論 |
|---|---|---|---|---|
| F32 | yes | copy | F32 kernel | **yes** |
| Q8_0 | yes | yes | **yes** | **yes** |
| Q4_0 | yes | yes | **yes** | **yes** |
| Q4_1 | yes | yes | **yes** | **yes** |
| Q5_0 | yes | yes | **yes** | **yes** |
| Q5_1 | yes | yes | **yes** | **yes** |
| Q4_K / Q5_K / Q6_K | yes | yes | **yes** | **yes** |
| Q8_1 / F16 / BF16 | yes | yes | no | no |
| Q2_K / Q3_K / Q8_K / IQ / TQ | 一部 inspect | no | no | no |

推論条件:

- `general.architecture = llama`
- `tokenizer.ggml.model = llama`（SentencePiece BPE）
- 正規化重みは F32、bias なし
- 既知の Llama テンソルのみ、RoPE scaling / sliding-window なし
- 重みは F32 または上記の直接対応形式。混在可

## Vulkan GPU

| 項目 | 状態 |
|---|---|
| デバイス検出 / VRAM / Compute queue | 実装済み・実機確認済み |
| Compute: GEMV / RMSNorm / RoPE / Attention / SiLU / Add | 実装済み |
| フル GPU Transformer（全層 + KV + LM Head） | 実装済み・参照一致 |
| Hybrid（先頭 N 層 GPU + 残り CPU） | 実装済み・参照一致 |
| 自動バックエンド選択（フル / Hybrid / CPU） | 実装済み |
| GPU KV cache | 実装済み（device-local） |
| GPU 量子化重み | 未実装（F32 へ展開して転送） |
| バッチ Prefill / GPU サンプリング | 未実装 |

制約:

- GPU 重みは F32 のため約 4 bytes/parameter の VRAM を使用
- context は最大 4096、`head_dim <= 128`
- トークン単位の Prefill（バッチなし）、Sampling は CPU
- 7B 級モデルは Hybrid または CPU へフォールバック

詳細: [`docs/VULKAN_BACKEND.md`](docs/VULKAN_BACKEND.md)

## NEXUS Hub

`NEXUSHub.exe` は Runtime を直接リンクする Win32 GUI です。localhost の
推論サーバーや外部 GUI ツールキットは不要です。

- **Chat**: モデル/バックエンド/GPU層、右側のGeneration Inspector
  （threads/context/サンプリング/System Prompt/Template）、非同期ストリーミング、
  Stop、会話保存、Copy/Regenerate/Edit Last/Copy Code、空状態、基本Markdown
- **History**: 保存済み会話の一覧・Open・Delete・Export・New Chat
- **UI**: ダーク/ライトテーマ、カスタム描画のナビ・ボタン・ヘッダー・行、
  空状態、TaskDialogオンボーディング、per-monitor DPI
- **Models**: GGUF 一覧・検査・Import・Delete・Chat で使用、直接URL DL
- **Hardware**: CPU/RAM/プロセス、Vulkan デバイス/VRAM、DXGIのローカル/Shared GPU予算、Backend一覧、
  ロード中モデル/選択理由
- **Benchmarks**: Runtime API による実測、per-run/平均、履歴永続化
- **Settings**: models/download ディレクトリ、既定バックエンド、threads、
  context、ダーク/ライトを `%LOCALAPPDATA%\NEXUS\settings.ini` に原子的保存
- **API Server**: インストール済み `nexus-server.exe` の開始/停止、モデル・bind・
  port・backend、APIキー生成/コピー、endpoint表示、LAN/TLS警告
- **Downloads**: 進捗、Pause/Resume（HTTP Range）、Cancel、任意の SHA-256

インストーラー:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build-installer.ps1
# dist\NEXUS-1.0.0-rc.9-Setup.exe
```

per-user インストール（管理者不要）、Start Menu/Desktop ショートカット、
アンインストーラー、オフライン検証スクリプトを含みます。
詳細: [`docs/HUB.md`](docs/HUB.md) / [`docs/INSTALL.md`](docs/INSTALL.md)

## CLI / Interactive TUI

```text
nexus                         # 対話コンソールではTUI、リダイレクト時はusage
nexus tui --model model.gguf  # 明示的なTUI起動
nexus tui --plain             # パイプ/ANSI非対応向けライン表示
nexus --help
nexus --version
nexus runtime info
nexus runtime selftest [--threads N]
nexus models list [directory]
nexus models info <file.gguf> [--tensors]
nexus models verify <file.gguf> [--checksum]
nexus generate <file.gguf> --prompt TEXT [options]
nexus generate <file.gguf> --prompt - --json   # stdin / JSON
nexus benchmark <file.gguf> [options]
nexus hardware
nexus gpu info
nexus gpu selftest
nexus gpu benchmark [--size N --runs N]
```

TUIはHeader / Chat / Input / Status Bar、ストリーミング、モデル選択、
セッション、`/help`等のコマンド、Markdown/コードブロック、Tab補完、
Ctrl+C停止に対応します。Hubと同じ`%LOCALAPPDATA%\NEXUS\conversations`の
`You:`/`NEXUS:`形式を共有します。

```powershell
nexus tui --model model.gguf
```

詳細: [`docs/TUI.md`](docs/TUI.md)

推論バックエンド指定:

```powershell
# 自動（Vulkan が使えればフル GPU / Hybrid、なければ CPU）
.\build\cli\nexus.exe generate model.gguf --prompt "Once upon a time" --backend auto

# CPU 固定
.\build\cli\nexus.exe generate model.gguf --prompt "Once upon a time" --backend cpu

# フル GPU を要求（VRAM 不足ならエラー）
.\build\cli\nexus.exe generate model.gguf --prompt "Once upon a time" --backend vulkan

# 先頭 8 層だけ GPU、残り CPU
.\build\cli\nexus.exe benchmark model.gguf --backend vulkan --gpu-layers 8
```

`generate` は`--chat`/`--system`/`--chat-template`でChat Templateを適用できます。
TUIは複数ターンの会話をRuntimeの公開Chat Template APIで構築します。
`benchmark` は単一実行の実測値を表示し、推定値は表示しません。

## 実測性能

TinyLlama-1.1B Q4_K_M、context 2048、prompt 38、64 tokens、greedy、8 threads。
1構成につき1回の実測値です（推定値ではありません）。

| Backend / 形式 | TTFT ms | Prompt tok/s | Generation tok/s | GPU weights |
|---|---|---|---|---|
| CPU AVX2 | 1800 | 21.1 | 20.6 | 0 |
| Vulkan F32 path | 691 | 55.0 | 55.3 | 3.85 GiB |
| Vulkan Q4_K_M（直接量子化） | 54 | 92.8 | 113.8 | 601 MiB |
| Vulkan Q4_0（直接量子化） | 35 | 142.1 | 175.8 | 586 MiB |
| Vulkan Q6_K（直接量子化） | 92 | 54.4 | 60.8 | 810 MiB |
| Vulkan hybrid 8/22 | 1624 | 23.4 | 23.5 | 1.31 GiB |

Mistral-7B-Instruct-v0.3 Q4_K_M、context 4096、prompt 38、64 tokens、greedy、
8 threads:

| Backend | TTFT ms | Prompt tok/s | Generation tok/s | VRAM (weights/KV) |
|---|---|---|---|---|
| CPU AVX2 | 10758 | 3.53 | 3.59 | RAM 5.02 GiB peak |
| Vulkan full GPU（直接量子化） | 1575 | 24.13 | 24.37 | 4.00 GiB / 1.00 GiB |

RC.7 再測定（2026-12-02、2時間Soak前、3-run median、context 512/4096、8 threads、GPU競合なし）:

| Workload | RC.7 measured |
|---|---:|
| TinyLlama Q4_K_M 64 tok Vulkan | 139.60 tok/s (TTFT 39.8 ms) |
| Mistral 7B Q4_K_M 64 tok Vulkan | 24.49 tok/s (TTFT 191.2 ms) |
| TinyLlama 338-token prefill Vulkan | 200.42 tok/s |
| Mistral 338-token prefill Vulkan | 26.69 tok/s |
| TinyLlama 64 tok CPU | 21.32 tok/s |
| Mistral 64 tok CPU | 3.39 tok/s |

GPUのセッション間変動があるため、RC.4との差分は同一セッション比較として
主張しません。RC.9は推論カーネル/スケジューラを変更していないため、上記は
RC.7時点の参考値です。詳細は
[`docs/PERFORMANCE_REPORT.md`](docs/PERFORMANCE_REPORT.md)。

TinyLlamaとMistral 7Bの20/32-token greedy出力はllama.cppと一致。
GPU matmulセルフテストは512³で313 GFLOP/s（参考シェーダー）。
GPU contextは8192まで実機確認、CPUは16K contextを実機確認済みです。

詳細: [`docs/BENCHMARK_REPORT.md`](docs/BENCHMARK_REPORT.md)

## ビルド

確認済み環境:

- Windows 11（Hub / CLI / API Server / Vulkan、Clang64 ASAN/UBSAN）
- Linux x64 CPU（GCC 15.2 / Clang 21、ASAN/UBSAN/Valgrind 検証）
- AMD Ryzen 7 5700X（8C/16T、AVX2/FMA）
- AMD Radeon RX 9060 XT（Vulkan 1.4 ドライバ）
- MinGW-w64 GCC 15.2.0
- CMake 4.3.3、Ninja 1.12.1

```powershell
$env:PATH = "D:\NEXUS\tools;C:\msys64\mingw64\bin;$env:PATH"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Vulkan なしの CPU-only ビルド:

```powershell
cmake -S . -B build-cpu -G Ninja -DCMAKE_BUILD_TYPE=Release -DNEXUS_ENABLE_VULKAN=OFF
cmake --build build-cpu
ctest --test-dir build-cpu --output-on-failure
```

ランタイムは Vulkan SDK / import library を必要としません。`vulkan-1.dll` を
動的ロードします。シェーダー再生成時のみ `glslc` が必要です。

詳細: [`docs/BUILD.md`](docs/BUILD.md)

## テスト

```powershell
$env:NEXUS_TEST_MODEL = "D:\models\stories260K.gguf"
$env:NEXUS_TEST_QUANT_DIR = "D:\models\quant"
$env:NEXUS_TEST_TINYLLAMA_DIR = "D:\models\tinyllama"
ctest --test-dir build --output-on-failure
```

- Vulkan ビルド（全fixture設定）: **212 tests / 212 PASS / 0 SKIP**（実機。
  `NEXUS_TEST_MODEL=stories260K.gguf`、TinyLlama/quantディレクトリを設定。
  GGUF fuzz smoke 1件は別途PASS、合計213）
- Vulkan ビルド（fixture未設定）: 212 tests / 179 PASS / 33 SKIP（fuzz別）
- CPU-only ビルド（非GPU fixture設定）: **209 tests / 194 PASS / 15 SKIP**
  （15件はCPUビルドでは実行しないVulkan/GPUテスト）
- Linux CPU: 190 tests / 164 PASS / 26 SKIP（ASAN/UBSAN/Valgrind も実行）
- Windows Clang64 ASAN/UBSAN: 212 tests / 212 PASS（Vulkan含む、fuzz別1件PASS）、
  Hub core 5/5、Hub UI 8/8（LeakSanitizerはWindows非対応）
- Hub: core 5件 + UI automation 8件 PASS（タブ順・静的表紙の除外を含む）
- CLI TUI: unit 8件 + plain-mode 34チェック PASS（モデル/セッション/JSON/stdin/
  日本語/キャンセル。フルスクリーン実機・IME・Narratorは手動）
- UIA: 名前/AutomationId/ウェルカムダイアログ PASS（プロンプト名に1警告、
  Narrator実機確認は手動）
- ホストオンリー仮想LAN/TLS: 27/27 PASS（認証、SSE、同時接続、429/503、
  タイムアウト、証明書拒否、切断/再接続。実LAN・公開CAは未実施）
- 隔離プロファイルInstaller E2E: 25/25 PASS（実`%LOCALAPPDATA%\NEXUS`は不変）
- Installer異常系/復旧: 13/13 PASS（中断、破損修復、権限拒否、再インストール）
- 30分API Stress: 14,144 health + 354 generation、0 errors、RSS 11.5–11.8 MiB
  （詳細は [`docs/API_STRESS_REPORT.md`](docs/API_STRESS_REPORT.md)）
- 2時間Soak + 1時間CPU/Vulkan/低VRAMストレス: 0 errors（詳細は
  [`docs/MEMORY_OPTIMIZATION_REPORT.md`](docs/MEMORY_OPTIMIZATION_REPORT.md)）
- 内訳: CPU・量子化・K-quant・エンジン、Vulkan デバイス/Compute、GPU Llama、
  paged/trim KV、GPU sampling、API Server/SSE/キュー、UTF-8/日本語パス、Hub 5件+UI automation 8件
- SKIP は PASS に含めていません。

## ドキュメント

- [`docs/PROJECT_PROGRESS.md`](docs/PROJECT_PROGRESS.md) — 現在の作業状態
- [`docs/RC1_QUALITY_REPORT.md`](docs/RC1_QUALITY_REPORT.md) — RC.1品質検証とRC.2判定
- [`docs/RC1_TEST_RESULTS.md`](docs/RC1_TEST_RESULTS.md) — テスト結果一覧
- [`docs/FINAL_QUALITY_REPORT.md`](docs/FINAL_QUALITY_REPORT.md) — 1.0.0最終品質/達成マトリクス
- [`docs/RELEASE_NOTES_1.0.0_RC9.md`](docs/RELEASE_NOTES_1.0.0_RC9.md) — 1.0.0-rc.9 リリースノート
- [`docs/UI_REDESIGN_REPORT.md`](docs/UI_REDESIGN_REPORT.md) — Hub UI監査・全面改修
- [`docs/TUI.md`](docs/TUI.md) — CLI対話TUI / キー / セッション / JSON
- [`docs/UI_AUTOMATION_REPORT.md`](docs/UI_AUTOMATION_REPORT.md) — UIA / タブ順 / アクセシビリティ自動検証
- [`docs/VIRTUAL_LAN_VERIFICATION.md`](docs/VIRTUAL_LAN_VERIFICATION.md) — 仮想LAN / TLS / 429・503検証
- [`docs/API_STRESS_REPORT.md`](docs/API_STRESS_REPORT.md) — 30分API Stress / RSS推移
- [`docs/CLEAN_ENVIRONMENT_AND_INSTALLER_RECOVERY.md`](docs/CLEAN_ENVIRONMENT_AND_INSTALLER_RECOVERY.md) — クリーン環境調査 / 隔離プロファイル / Installer復旧
- [`docs/MSVC_ABI_SANITIZER.md`](docs/MSVC_ABI_SANITIZER.md) — MSVC-ABI ASAN/UBSANのBLOCKED根拠
- [`docs/JAPANESE_QUALITY_REPORT.md`](docs/JAPANESE_QUALITY_REPORT.md) — 日本語生成品質
- [`docs/CODE_SIGNING.md`](docs/CODE_SIGNING.md) — 署名/SmartScreen/Defender状況
- [`docs/PHASE_14_REPORT.md`](docs/PHASE_14_REPORT.md) — RC.4 推論高速化
- [`docs/RC3_TEST_RESULTS.md`](docs/RC3_TEST_RESULTS.md) — RC.4 テスト・実測結果
- [`docs/PHASE_11_REPORT.md`](docs/PHASE_11_REPORT.md) — GPU量子化
- [`docs/PHASE_12_REPORT.md`](docs/PHASE_12_REPORT.md) — 7B/クロスベンダー
- [`docs/PHASE_13_REPORT.md`](docs/PHASE_13_REPORT.md) — Tokenizer/Chat Template
- [`docs/PHASE_14_REPORT.md`](docs/PHASE_14_REPORT.md) — 高速化
- [`docs/PHASE_15_REPORT.md`](docs/PHASE_15_REPORT.md) — Multi-GPU
- [`docs/PHASE_16_REPORT.md`](docs/PHASE_16_REPORT.md) — 最適化/安定性
- [`docs/PHASE_17_REPORT.md`](docs/PHASE_17_REPORT.md) — セキュリティ/ライセンス
- [`docs/PHASE_18_REPORT.md`](docs/PHASE_18_REPORT.md) — 1.0.0 RC
- [`docs/PHASE_5_10_REPORT.md`](docs/PHASE_5_10_REPORT.md) — Hub / 製品化 / 最終検証
- [`docs/HUB.md`](docs/HUB.md) — Hub ユーザーガイド
- [`docs/API_SERVER.md`](docs/API_SERVER.md) — HTTP API リファレンス
- [`docs/API_SERVER_SECURITY.md`](docs/API_SERVER_SECURITY.md) — API セキュリティ / TLS ガイド
- [`docs/adr/0004-api-tls-deployment.md`](docs/adr/0004-api-tls-deployment.md) — TLS reverse proxy方針
- [`docs/CLI_REFERENCE.md`](docs/CLI_REFERENCE.md) — CLI コマンドリファレンス
- [`docs/SDK.md`](docs/SDK.md) — Runtime SDK / リンク方法
- [`docs/FAQ.md`](docs/FAQ.md) — FAQ / トラブルシューティング
- [`docs/QUICKSTART.md`](docs/QUICKSTART.md) — クイックスタート
- [`docs/TESTING.md`](docs/TESTING.md) — テスト / ASAN / Valgrind / Fuzz
- [`docs/MANUAL_VERIFICATION_QUEUE.md`](docs/MANUAL_VERIFICATION_QUEUE.md) — 手動検証キュー
- [`scripts/verify-cli.ps1`](scripts/verify-cli.ps1), [`scripts/verify-installer.ps1`](scripts/verify-installer.ps1), [`scripts/verify-installer-recovery.ps1`](scripts/verify-installer-recovery.ps1), [`scripts/verify-isolated-profile.ps1`](scripts/verify-isolated-profile.ps1), [`scripts/verify-hub-smoke.ps1`](scripts/verify-hub-smoke.ps1), [`scripts/verify-uia.ps1`](scripts/verify-uia.ps1), [`scripts/verify-sdk.ps1`](scripts/verify-sdk.ps1), [`scripts/verify-tls.ps1`](scripts/verify-tls.ps1), [`scripts/verify-caddy.ps1`](scripts/verify-caddy.ps1), [`scripts/verify-virtual-lan.ps1`](scripts/verify-virtual-lan.ps1), [`scripts/verify-api-load.ps1`](scripts/verify-api-load.ps1), [`scripts/verify-api-stress.ps1`](scripts/verify-api-stress.ps1), [`scripts/verify-cli-tui.ps1`](scripts/verify-cli-tui.ps1), [`scripts/verify-japanese.ps1`](scripts/verify-japanese.ps1), [`scripts/verify-upgrade.ps1`](scripts/verify-upgrade.ps1), [`scripts/verify_workflow.py`](scripts/verify_workflow.py), [`scripts/build-sdk.ps1`](scripts/build-sdk.ps1) — 自動検証・配布スクリプト
- [`docs/INSTALL.md`](docs/INSTALL.md) — インストーラー / アンインストール
- [`docs/PHASE_4_REPORT.md`](docs/PHASE_4_REPORT.md) — Vulkan / GPU Transformer
- [`docs/VULKAN_BACKEND.md`](docs/VULKAN_BACKEND.md) — GPU バックエンド設計
- [`docs/BENCHMARK_REPORT.md`](docs/BENCHMARK_REPORT.md) — 実測ベンチマーク
- [`docs/PHASE_3_6_REPORT.md`](docs/PHASE_3_6_REPORT.md) — K-quant
- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md)
- [`docs/SUPPORT_MATRIX.md`](docs/SUPPORT_MATRIX.md)
- [`docs/LIMITATIONS.md`](docs/LIMITATIONS.md)
- [`docs/ROADMAP.md`](docs/ROADMAP.md)
- [`docs/BUILD.md`](docs/BUILD.md)
- [`docs/LICENSES.md`](docs/LICENSES.md)

## ライセンス

NEXUS の独自コードは **MIT License**（リポジトリ直下の `LICENSE`）です。
NEXUS Runtime は独立した推論エンジンであり、llama.cpp のラッパーではありま
せん。llama.cpp は数値参照・テスト用にのみ使用し、リンクしていません。
同梱第三者コンポーネント、MinGWランタイム、モデル/Tokenizerのライセンスは
[`docs/LICENSES.md`](docs/LICENSES.md) を参照してください。モデルファイルは
NEXUSには同梱されません。
