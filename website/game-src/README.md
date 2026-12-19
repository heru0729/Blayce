# 最寄駅当てゲーム データ生成

`assets/game/stations.json` は次の公開データから生成しています。

- 駅・路線・会社: [station_database](https://github.com/Seo-4d696b75/station_database)（CC BY 4.0）
- 海岸線: Natural Earth 50m coastline（パブリックドメイン）

生成手順（要 Python 3）:

1. station_database を取得し、`out/main/station.json` と `out/main/line.json`、`src/company.csv` を用意する
2. Natural Earth の `ne_50m_coastline.geojson` を用意する
3. `make-stations-data.py` のパスを合わせて実行する

同じ場所の乗り換え駅は、距離と駅名の類似でグループ化しています。
ゲーム本体は `assets/game/nearest-station.js` で、推理も学習も端末内のみで完結します。
