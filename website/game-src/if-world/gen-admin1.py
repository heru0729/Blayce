#!/usr/bin/env python3
"""IF世界シミュレーター用 行政区画データ生成。

出典: Natural Earth (public domain) ne_10m_admin_1_states_provinces
  https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_10m_admin_1_states_provinces.geojson
使い方: 上記GeoJSONを /tmp/admin1.geojson に置いて実行すると
  /tmp/admin1-simplified.json を出力する。国別JSへの分割は手作業（admin1/<国id>.js）。
"""
import json, re, math
src = open('/home/hatch/workspace/nexus/repo-ifw-japan/website/assets/game/if-world.js').read()
pairs = re.findall(r'id: "([a-z]+)", iso: "([A-Z]{3})"', src)
iso2id = {iso: i for i, iso in pairs}
d = json.load(open('/tmp/admin1.geojson'))

def dp(pts, tol):
    if len(pts) <= 2:
        return pts
    keep = [False] * len(pts)
    keep[0] = keep[-1] = True
    stack = [(0, len(pts) - 1)]
    while stack:
        a, b = stack.pop()
        ax, ay = pts[a]; bx, by = pts[b]
        dx, dy = bx - ax, by - ay
        L = math.hypot(dx, dy) or 1e-9
        best = -1; bi = -1
        for i in range(a + 1, b):
            px, py = pts[i]
            dist = math.hypot(px - ax, py - ay) if dx == 0 and dy == 0 else abs(dy * px - dx * py + bx * ay - by * ax) / L
            if dist > best:
                best, bi = dist, i
        if best > tol and bi > 0:
            keep[bi] = True
            stack.append((a, bi)); stack.append((bi, b))
    return [p for p, k in zip(pts, keep) if k]

def ring_area(r):
    return abs(sum(r[i][0] * r[i+1][1] - r[i+1][0] * r[i][1] for i in range(len(r) - 1))) / 2

out = {}
for f in d['features']:
    p = f['properties']; iso = p.get('adm0_a3')
    if iso not in iso2id:
        continue
    cid = iso2id[iso]
    geom = f['geometry']
    if not geom:
        continue
    if geom['type'] == 'MultiPolygon':
        rings = [poly[0] for poly in geom['coordinates'] if poly]
    else:
        rings = [geom['coordinates'][0]] if geom['coordinates'] else []
    if not rings:
        continue
    rings.sort(key=ring_area, reverse=True)
    xs = [pt[0] for r in rings for pt in r]; ys = [pt[1] for r in rings for pt in r]
    diag = math.hypot(max(xs) - min(xs), max(ys) - min(ys)) or 1
    tol = max(0.008, diag / 90)
    dec = 3 if diag < 6 else 2
    kept = []
    for r in rings[:5]:
        if kept and ring_area(r) < ring_area(rings[0]) * 0.02:
            continue
        rr = [[round(x, dec), round(y, dec)] for x, y in dp(r, tol)]
        if len(rr) >= 4:
            kept.append(rr)
    if not kept:
        continue
    uid = cid + '-' + re.sub(r'[^a-z0-9]+', '-', (p.get('iso_3166_2') or p.get('adm1_code') or p['name']).lower()).strip('-')
    name = p.get('name_ja') or p.get('name_en') or p['name']
    out.setdefault(cid, []).append({
        'id': uid, 'name': name,
        'lon': round(p['longitude'], 3), 'lat': round(p['latitude'], 3),
        'rings': kept, 'area': round(ring_area(rings[0]), 3)})

total = sum(len(v) for v in out.values())
s = json.dumps(out, separators=(',', ':'), ensure_ascii=False)
print('countries', len(out), 'units', total, 'bytes', len(s.encode()))
for k, v in sorted(out.items(), key=lambda kv: -len(kv[1]))[:8]:
    print(k, len(v))
for k in sorted(out):
    if len(out[k]) < 3:
        print('few', k, len(out[k]))
json.dump(out, open('/tmp/admin1-simplified.json', 'w'), ensure_ascii=False, separators=(',', ':'))
