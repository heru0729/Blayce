import json, math

# 国当て データ生成
# 出典: Natural Earth (public domain) ne_50m_admin_0_countries.geojson
#   https://github.com/nvkelso/natural-earth-vector
# 入力: /tmp/kuni/ne50.geojson
# 出力: /tmp/kuni/countries-out.json
# 収録: 人口250万人以上の主権国家中心＋形に特徴のある小国（アイスランド等）。
# 海外領土・遠い離島は省略し、本土中心の形にする。

CAPITAL_JA = {
    "AFG": "カブール", "ALB": "ティラナ", "DZA": "アルジェ", "AGO": "ルアンダ",
    "ARG": "ブエノスアイレス", "ARM": "エレバン", "AUS": "キャンベラ",
    "AUT": "ウィーン", "AZE": "バクー", "BGD": "ダッカ", "BLR": "ミンスク",
    "BEL": "ブリュッセル", "BEN": "ポルトノボ", "BTN": "ティンプー",
    "BOL": "スクレ", "BIH": "サラエボ", "BRA": "ブラジリア", "BGR": "ソフィア",
    "BFA": "ワガドゥグー", "BDI": "ギテガ", "KHM": "プノンペン",
    "CMR": "ヤウンデ", "CAN": "オタワ", "CAF": "バンギ", "TCD": "ンジャメナ",
    "CHL": "サンティアゴ", "CHN": "ペキン", "COL": "ボゴタ",
    "COG": "ブラザビル", "CRI": "サンホセ", "HRV": "ザグレブ", "CUB": "ハバナ",
    "CZE": "プラハ", "CIV": "ヤムスクロ", "COD": "キンシャサ",
    "DNK": "コペンハーゲン", "DOM": "サントドミンゴ", "ECU": "キト",
    "EGY": "カイロ", "SLV": "サンサルバドル", "ERI": "アスマラ",
    "ETH": "アディスアベバ", "FIN": "ヘルシンキ", "FRA": "パリ",
    "GEO": "トビリシ", "DEU": "ベルリン", "GHA": "アクラ", "GRC": "アテネ",
    "GRL": "ヌーク", "GTM": "グアテマラシティ", "GIN": "コナクリ",
    "HTI": "ポルトープランス", "HND": "テグシガルパ", "HUN": "ブダペスト",
    "ISL": "レイキャビク", "IND": "ニューデリー", "IDN": "ジャカルタ",
    "IRN": "テヘラン", "IRQ": "バグダッド", "IRL": "ダブリン", "ITA": "ローマ",
    "JAM": "キングストン", "JPN": "トウキョウ", "JOR": "アンマン",
    "KAZ": "アスタナ", "KEN": "ナイロビ", "KWT": "クウェートシティ",
    "KGZ": "ビシュケク", "LAO": "ビエンチャン", "LBN": "ベイルート",
    "LBR": "モンロビア", "LBY": "トリポリ", "LTU": "ビリニュス",
    "MDG": "アンタナナリボ", "MWI": "リロングウェ", "MYS": "クアラルンプール",
    "MLI": "バマコ", "MRT": "ヌアクショット", "MEX": "メキシコシティ",
    "MDA": "キシナウ", "MNG": "ウランバートル", "MAR": "ラバト",
    "MOZ": "マプト", "MMR": "ネピドー", "NPL": "カトマンズ",
    "NLD": "アムステルダム", "NZL": "ウェリントン", "NIC": "マナグア",
    "NER": "ニアメ", "NGA": "アブジャ", "PRK": "ピョンヤン", "NOR": "オスロ",
    "OMN": "マスカット", "PAK": "イスラマバード", "PAN": "パナマシティ",
    "PNG": "ポートモレスビー", "PRY": "アスンシオン", "PER": "リマ",
    "PHL": "マニラ", "POL": "ワルシャワ", "PRT": "リスボン", "QAT": "ドーハ",
    "ROU": "ブカレスト", "RUS": "モスクワ", "RWA": "キガリ", "SDS": "ジュバ",
    "SAU": "リヤド", "SEN": "ダカール", "SRB": "ベオグラード",
    "SLE": "フリータウン", "SVK": "ブラチスラバ", "SOM": "モガディシュ",
    "ZAF": "プレトリア", "KOR": "ソウル", "ESP": "マドリード",
    "LKA": "コロンボ", "SDN": "ハルツーム", "SWE": "ストックホルム",
    "CHE": "ベルン", "SYR": "ダマスカス", "TWN": "タイペイ",
    "TJK": "ドゥシャンベ", "TZA": "ドドマ", "THA": "バンコク", "TGO": "ロメ",
    "TUN": "チュニス", "TUR": "アンカラ", "TKM": "アシガバート",
    "UGA": "カンパラ", "UKR": "キーウ", "ARE": "アブダビ", "GBR": "ロンドン",
    "USA": "ワシントン", "URY": "モンテビデオ", "UZB": "タシケント",
    "VEN": "カラカス", "VNM": "ハノイ", "YEM": "サナア", "ZMB": "ルサカ",
    "ZWE": "ハラレ",
}

NAME_OVERRIDE = {
    "CHN": "中国", "USA": "アメリカ", "KOR": "韓国", "PRK": "北朝鮮",
    "TWN": "台湾", "THA": "タイ", "MNG": "モンゴル", "MLI": "マリ",
    "ZAF": "南アフリカ", "RUS": "ロシア", "GBR": "イギリス",
}

CONTINENT_JA = {
    "Asia": "アジア", "Africa": "アフリカ", "Europe": "ヨーロッパ",
    "North America": "北アメリカ", "South America": "南アメリカ",
    "Oceania": "オセアニア",
}
SUBREGION_JA = {
    "Eastern Asia": "東アジア", "South-Eastern Asia": "東南アジア",
    "Southern Asia": "南アジア", "Western Asia": "西アジア",
    "Central Asia": "中央アジア", "Eastern Africa": "東アフリカ",
    "Western Africa": "西アフリカ", "Middle Africa": "中部アフリカ",
    "Northern Africa": "北アフリカ", "Southern Africa": "南アフリカ",
    "Eastern Europe": "東ヨーロッパ", "Western Europe": "西ヨーロッパ",
    "Northern Europe": "北ヨーロッパ", "Southern Europe": "南ヨーロッパ",
    "Northern America": "北アメリカ", "Central America": "中央アメリカ",
    "Caribbean": "カリブ海", "South America": "南アメリカ",
    "Australia and New Zealand": "オーストラリア・ニュージーランド",
    "Melanesia": "メラネシア",
}

EXCLUDE = {"Hong Kong", "Somaliland", "Singapore"}
EXTRA = {"Iceland", "Greenland", "Bhutan"}
# 本土最大ポリゴンだけ使う国（遠い領土・属島で形が崩れるもの）
LARGEST_ONLY = {"Norway", "United States of America", "France", "Chile",
                "Spain", "Portugal", "Netherlands", "Ecuador"}


def area(ring):
    return abs(sum(ring[i][0] * ring[i + 1][1] - ring[i + 1][0] * ring[i][1]
                   for i in range(len(ring) - 1)) / 2)


def centroid(ring):
    return (sum(p[0] for p in ring) / len(ring),
            sum(p[1] for p in ring) / len(ring))


def dp(pts, eps):
    if len(pts) <= 2:
        return pts
    ax, ay = pts[0]
    bx, by = pts[-1]
    dx, dy = bx - ax, by - ay
    length = math.hypot(dx, dy) or 1e-9
    idx, md = -1, -1
    for i in range(1, len(pts) - 1):
        dist = abs(dy * pts[i][0] - dx * pts[i][1] + bx * ay - by * ax) / length
        if dist > md:
            md, idx = dist, i
    if md > eps:
        return dp(pts[:idx + 1], eps)[:-1] + dp(pts[idx:], eps)
    return [pts[0], pts[-1]]


def simplify_ring(pts, max_pts):
    if pts[0] == pts[-1]:
        pts = pts[:-1]
    if len(pts) <= max_pts:
        return pts
    xs = [p[0] for p in pts]
    ys = [p[1] for p in pts]
    span = max(max(xs) - min(xs), max(ys) - min(ys)) or 1
    fi = max(range(len(pts)),
             key=lambda i: (pts[i][0] - pts[0][0]) ** 2 + (pts[i][1] - pts[0][1]) ** 2)
    chain1 = pts[:fi + 1]
    chain2 = pts[fi:] + [pts[0]]
    eps = span * 0.003
    s = pts
    for _ in range(50):
        s = dp(chain1, eps)[:-1] + dp(chain2, eps)[:-1]
        if len(s) <= max_pts:
            break
        eps *= 1.22
    return s


d = json.load(open('/tmp/kuni/ne50.geojson'))
out = []
for f in d['features']:
    p = f['properties']
    if p['NAME'] in EXCLUDE:
        continue
    if not ((p['POP_EST'] >= 2500000 and
             p['TYPE'] in ('Sovereign country', 'Country', 'Sovereignty'))
            or p['NAME'] in EXTRA):
        continue
    code = p['ADM0_A3']
    g = f['geometry']
    polys = [g['coordinates']] if g['type'] == 'Polygon' else g['coordinates']
    rings = [poly[0] for poly in polys]
    rings = [r for r in rings
             if max(x for x, y in r) - min(x for x, y in r) <= 180]
    rings.sort(key=area, reverse=True)
    largest = rings[0]
    la = area(largest)
    lx = [q[0] for q in largest]
    ly = [q[1] for q in largest]
    span_x, span_y = max(lx) - min(lx), max(ly) - min(ly)
    chosen = [largest]
    if p['NAME'] not in LARGEST_ONLY:
        for r in rings[1:]:
            if area(r) < la * 0.025:
                continue
            cx, cy = centroid(r)
            if (min(lx) - span_x * 1.2 <= cx <= max(lx) + span_x * 1.2 and
                    min(ly) - span_y * 1.2 <= cy <= max(ly) + span_y * 1.2):
                chosen.append(r)
            if len(chosen) >= 8:
                break
    lat0 = centroid(largest)[1]
    c = max(0.45, math.cos(math.radians(lat0)))
    projected = [[(x * c, y) for x, y in r] for r in chosen]
    # 点数予算を面積比で配分（合計220点目安）
    total_area = sum(area(r) for r in projected)
    simplified = []
    for r in projected:
        budget = max(10, int(130 * area(r) / total_area))
        simplified.append(simplify_ring(r, budget))
    xs = [q[0] for r in simplified for q in r]
    ys = [q[1] for r in simplified for q in r]
    w, h = max(xs) - min(xs), max(ys) - min(ys)
    m = max(w, h) or 1
    cx, cy = (max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2
    norm_rings = []
    for r in simplified:
        norm = [[round(0.5 + (x - cx) / m, 3), round(0.5 - (y - cy) / m, 3)]
                for x, y in r]
        if norm[0] == norm[-1]:
            norm = norm[:-1]
        if len(norm) >= 3:
            norm_rings.append(norm)
    name = NAME_OVERRIDE.get(code, p['NAME_JA'])
    out.append({
        "name": name,
        "cont": CONTINENT_JA.get(p['CONTINENT'], p['CONTINENT']),
        "sub": SUBREGION_JA.get(p['SUBREGION'], p['SUBREGION']),
        "pop": round(p['POP_EST'] / 1e6, 1),
        "cap": CAPITAL_JA.get(code, ""),
        "main": max(range(len(chosen)), key=lambda i: area(chosen[i])),
        "rings": norm_rings,
    })
    print(code, name, "rings", len(norm_rings),
          "pts", sum(len(r) for r in norm_rings), "cap", CAPITAL_JA.get(code))

out.sort(key=lambda x: x['name'])
json.dump(out, open('/tmp/kuni/countries-out.json', 'w'), ensure_ascii=False)
print('countries', len(out), 'total pts',
      sum(len(r) for c in out for r in c['rings']),
      'missing cap', [c['name'] for c in out if not c['cap']])
