#!/usr/bin/env python3
"""Generate assets/game/japan-map-data.js from Natural Earth admin-1 GeoJSON.

Source: Natural Earth (public domain) ne_10m_admin_1_states_provinces.
Download e.g. from
https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_10m_admin_1_states_provinces.geojson
Usage: python3 gen-data.py /path/to/ne.geojson

Each prefecture keeps only its largest polygon (remote islands omitted),
projected with x = lon * cos(37deg), y = -lat, simplified with
Douglas-Peucker. Coordinates stay in one shared projection so pieces
fit together on the map.
"""
import json
import math
import sys
from pathlib import Path

REGIONS = {
    "hokkaido-tohoku": ["北海道", "青森県", "岩手県", "宮城県", "秋田県", "山形県", "福島県"],
    "kanto": ["茨城県", "栃木県", "群馬県", "埼玉県", "千葉県", "東京都", "神奈川県"],
    "chubu": ["新潟県", "富山県", "石川県", "福井県", "山梨県", "長野県", "岐阜県", "静岡県", "愛知県"],
    "kinki": ["三重県", "滋賀県", "京都府", "大阪府", "兵庫県", "奈良県", "和歌山県"],
    "chugoku-shikoku": ["鳥取県", "島根県", "岡山県", "広島県", "山口県", "徳島県", "香川県", "愛媛県", "高知県"],
    "kyushu-okinawa": ["福岡県", "佐賀県", "長崎県", "熊本県", "大分県", "宮崎県", "鹿児島県", "沖縄県"],
}
REGION_OF = {name: region for region, names in REGIONS.items() for name in names}
COS_LAT = math.cos(math.radians(37.0))


def ring_area(ring):
    a = 0.0
    for i in range(len(ring) - 1):
        a += ring[i][0] * ring[i + 1][1] - ring[i + 1][0] * ring[i][1]
    return abs(a / 2)


def dp(pts, eps):
    if len(pts) <= 2:
        return pts
    ax, ay = pts[0]
    bx, by = pts[-1]
    dx, dy = bx - ax, by - ay
    length = math.hypot(dx, dy) or 1e-9
    idx, md = -1, -1.0
    for i in range(1, len(pts) - 1):
        dist = abs(dy * pts[i][0] - dx * pts[i][1] + bx * ay - by * ax) / length
        if dist > md:
            md, idx = dist, i
    if md > eps:
        return dp(pts[: idx + 1], eps)[:-1] + dp(pts[idx:], eps)
    return [pts[0], pts[-1]]


def simplify_closed(pts, eps):
    if pts[0] == pts[-1]:
        pts = pts[:-1]
    fi = max(range(len(pts)),
             key=lambda i: (pts[i][0] - pts[0][0]) ** 2 + (pts[i][1] - pts[0][1]) ** 2)
    return dp(pts[: fi + 1], eps)[:-1] + dp(pts[fi:] + [pts[0]], eps)[:-1]


def centroid(pts):
    a = cx = cy = 0.0
    for i in range(len(pts)):
        x1, y1 = pts[i]
        x2, y2 = pts[(i + 1) % len(pts)]
        cross = x1 * y2 - x2 * y1
        a += cross
        cx += (x1 + x2) * cross
        cy += (y1 + y2) * cross
    a /= 2
    if abs(a) < 1e-12:
        return [sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts)]
    return [cx / (6 * a), cy / (6 * a)]


def main():
    src = Path(sys.argv[1] if len(sys.argv) > 1 else "/tmp/pref/ne.geojson")
    data = json.loads(src.read_text())
    jp = [f for f in data["features"] if f["properties"].get("adm0_a3") == "JPN"]
    assert len(jp) == 47, len(jp)
    out = []
    for f in jp:
        name = f["properties"]["name_ja"]
        code = int(f["properties"]["iso_3166_2"].split("-")[1])
        geom = f["geometry"]
        polys = [geom["coordinates"]] if geom["type"] == "Polygon" else geom["coordinates"]
        ring = max((p[0] for p in polys), key=ring_area)
        pts = [(lon * COS_LAT, -lat) for lon, lat in ring]
        eps = 0.008
        simplified = simplify_closed(pts, eps)
        while len(simplified) > 170:
            eps *= 1.3
            simplified = simplify_closed(pts, eps)
        rounded = [[round(x, 3), round(y, 3)] for x, y in simplified]
        c = centroid(rounded)
        out.append({
            "code": code,
            "name": name,
            "region": REGION_OF[name],
            "pts": rounded,
            "c": [round(c[0], 3), round(c[1], 3)],
        })
        print(code, name, len(rounded))
    out.sort(key=lambda p: p["code"])
    dest = Path(__file__).resolve().parents[2] / "assets" / "game" / "japan-map-data.js"
    body = json.dumps(out, ensure_ascii=False, separators=(",", ":"))
    dest.write_text(
        '"use strict";\n'
        "/* 日本地図パズル用 都道府県ポリゴン\n"
        "   出典: Natural Earth (public domain) ne_10m_admin_1_states_provinces\n"
        "   最大ポリゴンのみ使用し離島は省略、簡略化済み。\n"
        "   座標は x=経度*cos(37°), y=-緯度 の共通投影。 */\n"
        f"const PREF_MAP = {body};\n",
        encoding="utf-8",
    )
    print("wrote", dest, "total pts", sum(len(p["pts"]) for p in out))


if __name__ == "__main__":
    main()
