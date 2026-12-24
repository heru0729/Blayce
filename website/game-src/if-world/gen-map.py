#!/usr/bin/env python3
# IF世界シミュレーター 世界地図データ生成
# 出典: Natural Earth (public domain) ne_110m_admin_0_countries.geojson
#   https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_110m_admin_0_countries.geojson
# 使い方: python3 gen-map.py /tmp/ne110.geojson
# 出力: website/assets/game/if-world-map-data.js
#   window.IFW_MAP    = 操作できる50か国のリング [ [ [lon,lat],... ], ... ]
#   window.IFW_MAP_BG = それ以外の国（背景表示用、グレーで描く）
# 方針:
#   - 世界全体が欠けないよう、50か国以外も背景として全部入れる（南極のみ除外）。
#   - 日付変更線をまたぐ国（ロシア・フィジー等）は Natural Earth 側で
#     経度 -180..180 に分割済みのポリゴンをそのまま使う（横に伸びる辺を作らない）。
#   - アラスカ・ハワイはアメリカに含める。仏領ギアナ等の海外領土は除く。
#   - 北極圏の小島（スヴァールバル等、重心緯度78度超）は飛び散って見えるため除く。
#   - シンガポールは ne_110m に無いため概形を手で置く（マーカー円でも表示する）。
import json
import math
import sys
from pathlib import Path

PLAYABLE = {
    "jp": "JPN", "us": "USA", "cn": "CHN", "in": "IND", "de": "DEU",
    "gb": "GBR", "fr": "FRA", "ru": "RUS", "br": "BRA", "kr": "KOR",
    "au": "AUS", "ng": "NGA", "it": "ITA", "es": "ESP", "nl": "NLD",
    "ch": "CHE", "se": "SWE", "no": "NOR", "dk": "DNK", "fi": "FIN",
    "pl": "POL", "ua": "UKR", "gr": "GRC", "pt": "PRT", "tr": "TUR",
    "sa": "SAU", "ae": "ARE", "ir": "IRN", "iq": "IRQ", "il": "ISR",
    "pk": "PAK", "bd": "BGD", "id": "IDN", "th": "THA", "vn": "VNM",
    "ph": "PHL", "my": "MYS", "tw": "TWN", "nz": "NZL", "za": "ZAF",
    "eg": "EGY", "ke": "KEN", "et": "ETH", "ar": "ARG", "cl": "CHL",
    "pe": "PER", "co": "COL", "mx": "MEX", "ca": "CAN",
}
# 海外領土を落とすための保持範囲 (lon_min, lon_max, lat_min, lat_max)。重心で判定。
KEEP_BOX = {
    "FRA": (-10, 15, 38, 55),      # 本土＋コルシカ（仏領ギアナ除外）
    "ESP": (-12, 8, 34, 46),       # 本土＋バレアレス（カナリア除外）
    "PRT": (-12, -5, 35, 44),      # 本土（アゾレス・マデイラ除外）
    "NLD": (2, 9, 49, 55),
    "DNK": (6, 16, 53, 59),        # グリーンランドは背景側の別フィーチャ
    "USA": (-180, -60, 15, 75),    # 本土＋アラスカ＋ハワイ
    "GBR": (-12, 4, 48, 61),
    "NOR": (3, 33, 56, 72),        # スヴァールバル除外
    "CHL": (-80, -64, -57, -16),   # イースター島除外
    "ECU": (-82, -74, -6, 2),      # ガラパゴス除外（背景）
    "NZL": (164, 180, -48, -33),
    "AUS": (110, 155, -45, -9),
    "JPN": (128, 147, 29, 46),
    "RUS": (19, 180, 40, 78),      # 日付変更線西側のチュコトカ片は左端に飛ぶため除外
    "FJI": (175, 180, -20, -15),
}
SG_RING = [[103.6, 1.32], [103.85, 1.47], [104.05, 1.38], [103.95, 1.22],
           [103.7, 1.25], [103.6, 1.32]]


def ring_area(ring):
    a = 0.0
    for i in range(len(ring)):
        x1, y1 = ring[i]
        x2, y2 = ring[(i + 1) % len(ring)]
        a += x1 * y2 - x2 * y1
    return abs(a) / 2


def centroid(ring):
    return (sum(p[0] for p in ring) / len(ring),
            sum(p[1] for p in ring) / len(ring))


def simplify(ring, tol):
    """Douglas-Peucker。閉リングは始点を固定して開いて処理する。"""
    pts = ring[:-1] if len(ring) > 1 and ring[0] == ring[-1] else ring[:]
    if len(pts) <= 4:
        return pts

    def perp(p, a, b):
        dx, dy = b[0] - a[0], b[1] - a[1]
        if dx == dy == 0:
            return math.hypot(p[0] - a[0], p[1] - a[1])
        return abs(dy * p[0] - dx * p[1] + b[0] * a[1] - b[1] * a[0]) / math.hypot(dx, dy)

    keep = [False] * len(pts)
    keep[0] = keep[-1] = True
    stack = [(0, len(pts) - 1)]
    while stack:
        i, j = stack.pop()
        if j <= i + 1:
            continue
        dmax, kmax = 0.0, -1
        for k in range(i + 1, j):
            d = perp(pts[k], pts[i], pts[j])
            if d > dmax:
                dmax, kmax = d, k
        if dmax > tol:
            keep[kmax] = True
            stack.append((i, kmax))
            stack.append((kmax, j))
    out = [p for p, k in zip(pts, keep) if k]
    return out if len(out) >= 3 else pts


def feature_rings(feat, a3, tol, min_area):
    geom = feat["geometry"]
    polys = geom["coordinates"] if geom["type"] == "MultiPolygon" else [geom["coordinates"]]
    rings = []
    for poly in polys:
        ring = poly[0]  # 外周のみ（穴は省略）
        cx, cy = centroid(ring)
        if cy > 78:  # 北極圏の小島は飛び散って見えるため除外
            continue
        if max(p[0] for p in ring) < -175:  # 日付変更線の西側の細切れ（ロシア・フィジー）
            continue
        box = KEEP_BOX.get(a3)
        if box and not (box[0] <= cx <= box[1] and box[2] <= cy <= box[3]):
            continue
        if ring_area(ring) < min_area:
            continue
        s = simplify([[round(x, 2), round(y, 2)] for x, y in ring], tol)
        # 簡略化で日付変更線をまたぐ辺（経度差>180）が生じたら捨てる
        if any(abs(s[i][0] - s[(i + 1) % len(s)][0]) > 180 for i in range(len(s))):
            continue
        if len(s) >= 3:
            rings.append(s)
    return rings


def main():
    src = Path(sys.argv[1] if len(sys.argv) > 1 else "/tmp/ne110.geojson")
    data = json.loads(src.read_text())
    by_a3 = {}
    for feat in data["features"]:
        by_a3.setdefault(feat["properties"]["ADM0_A3"], feat)

    playable, bg = {}, []
    used = set()
    for cid, a3 in PLAYABLE.items():
        rings = feature_rings(by_a3[a3], a3, tol=0.06, min_area=0.02)
        if not rings:  # 小国は面積条件を緩める
            rings = feature_rings(by_a3[a3], a3, tol=0.03, min_area=0.0)
        assert rings, cid
        playable[cid] = rings
        used.add(a3)
    playable["sg"] = [SG_RING]

    for a3, feat in sorted(by_a3.items()):
        if a3 in used or a3 == "ATA":
            continue
        rings = feature_rings(feat, a3, tol=0.12, min_area=0.05)
        if not rings:
            rings = feature_rings(feat, a3, tol=0.05, min_area=0.0)
        bg.extend(rings)

    out_path = Path(__file__).resolve().parents[2] / "assets/game/if-world-map-data.js"
    header = (
        '"use strict";\n'
        "/* IF世界シミュレーター 世界地図ポリゴン\n"
        "   出典: Natural Earth (public domain) ne_110m_admin_0_countries を簡略化。\n"
        "   生成: website/game-src/if-world/gen-map.py（南極・海外領土・北極圏の小島は省略）。\n"
        "   IFW_MAP=操作できる50か国、IFW_MAP_BG=背景のその他の国。座標は [経度, 緯度]。 */\n"
    )
    body = ("window.IFW_MAP = " + json.dumps(playable, separators=(",", ":")) + ";\n"
            "window.IFW_MAP_BG = " + json.dumps(bg, separators=(",", ":")) + ";\n")
    out_path.write_text(header + body)
    print(f"playable={len(playable)} bg_rings={len(bg)} bytes={len(header + body)} -> {out_path}")


if __name__ == "__main__":
    main()
