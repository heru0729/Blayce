#!/usr/bin/env python3
"""Generate kyou-no-eki data from nearest-station stations.json.
Pool: lines>=4, shinkansen stops, or lines>=3 in a dense area (famous/mid-size), deduped by name+pref.
Guessable: every station (name+pref+coords) for suggestions/distance.
Source data: HeartRails Express API derived dataset (see nearest-station)."""
import json, pathlib
root = pathlib.Path(__file__).resolve().parents[2]
d = json.loads((root/"game-src/nearest-station/src/data/stations.json").read_text())
prefs, rows = d["prefs"], d["rows"]
# row: name,pref,latE4,lonE4,coastKm10,coastDir,elev,relief,dens3,dens10,spacing10,lines,flags,river10,island,lake10,peninsula
merged = {}
for r in rows:
    key = (r[0], r[1])
    cur = merged.get(key)
    if cur is None:
        merged[key] = list(r)
    else:
        cur[11] = max(cur[11], r[11]); cur[12] |= r[12]
        cur[8] = max(cur[8], r[8]); cur[6] = max(cur[6], r[6])
stations = sorted(merged.values(), key=lambda r: (r[1], r[0]))
index = {(r[0], r[1]): i for i, r in enumerate(stations)}
pool = []
for r in stations:
    if r[11] >= 4 or (r[12] & 4) or (r[11] >= 3 and r[8] >= 8):
        pool.append([index[(r[0], r[1])], r[11], r[12], r[8], r[4], r[6]])
out = root/"assets/game/kyou-no-eki-data.js"
with out.open("w") as f:
    f.write('"use strict";\n/* 今日の駅 data. 駅データ出典: HeartRails Express API（最寄駅当てゲームのデータセットを再利用） */\n')
    f.write("window.KNE_PREFS=" + json.dumps(prefs, ensure_ascii=False, separators=(",",":")) + ";\n")
    f.write("window.KNE_STATIONS=" + json.dumps([[r[0],r[1],r[2],r[3]] for r in stations], ensure_ascii=False, separators=(",",":")) + ";\n")
    f.write("window.KNE_POOL=" + json.dumps(pool, separators=(",",":")) + ";\n")
print(f"stations={len(stations)} pool={len(pool)} bytes={out.stat().st_size}")
print("pool sample:", [stations[p[0]][0] for p in pool[:20]])
