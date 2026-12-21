# Blayceゲーム研究所 ゲーム本体ソース

## 最寄駅当てゲーム（`nearest-station/`）

Museスペース版（`zui-ji-yi-dang-tegemu`）の逐語移植です。
`nearest-station/src/` はスペース版 `client/src/` のコピーで、
画面・文言・質問・推論エンジン・駅データ
（9,083駅・8,807グループ）・コンポーネント・テーマ・画像が元になっています。
その後の改修で、質問は209問、ランドマークは118件になっています。

公開サイト向けに変えているのは外殻だけです。

- `src/api.ts` — プレイ履歴をサーバー保存から localStorage 保存に変更
  （記録項目・統計表示は同じ）
- `src/main.tsx` — BLAYCEページ内の `#ns-game-root` にマウント
- `shims/client.tsx` — `OneScreen` をページ内の枠表示に置換
- `shims/map.tsx` — `MapViewer` を OpenStreetMap タイル表示に置換

ビルド（要 Bun）:

```sh
cd nearest-station
bun install
bun build.mjs
```

出力は `assets/game/nearest-station.js` / `.css` / `yorineko.webp` で、
他のサイトアセットと同様にコミットします。サイト本体のビルド
（`website/build.mjs`）はコピーするだけです。

駅データは HeartRails Express API、海岸線は Natural Earth、
標高は Terrain Tiles をもとに作成しています。

## 全ユーザー学習（`nearest-station/worker/`）

正解が分かったプレイの回答と駅グループIDだけを、Cloudflare Worker
（`blayce-station-learning`）＋D1に匿名の集計カウントとして送ります。
サーバー側に残るのはグループ／質問／はい・いいえ方向ごとの合計だけで、
プレイ単位の行やIP・端末識別子は保存しません。クライアントは
`GET /stats` の集計を数時間キャッシュし、推論の尤度を実測の
はい率へ穏やかに寄せます（平滑化＋上限付き）。
Workers Free＋D1無料枠で運用し、無料枠超過時は課金ではなく
日次リセットまでエラーになる構成です。
