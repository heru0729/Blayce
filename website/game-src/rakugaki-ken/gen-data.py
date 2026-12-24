import json, math
d=json.load(open('/tmp/pref/ne.geojson'))
jp=[f for f in d['features'] if f['properties'].get('adm0_a3')=='JPN']

def area(ring):
    a=0
    for i in range(len(ring)-1):
        a+=ring[i][0]*ring[i+1][1]-ring[i+1][0]*ring[i][1]
    return abs(a/2)

def dp(pts, eps):
    if len(pts)<=2: return pts
    ax,ay=pts[0]; bx,by=pts[-1]
    dx,dy=bx-ax,by-ay; L=math.hypot(dx,dy) or 1e-9
    idx,md=-1,-1
    for i in range(1,len(pts)-1):
        dist=abs(dy*pts[i][0]-dx*pts[i][1]+bx*ay-by*ax)/L
        if dist>md: md,idx=dist,i
    if md>eps:
        return dp(pts[:idx+1],eps)[:-1]+dp(pts[idx:],eps)
    return [pts[0],pts[-1]]

out=[]
for f in jp:
    g=f['geometry']
    polys=[g['coordinates']] if g['type']=='Polygon' else g['coordinates']
    # largest outer ring
    rings=[p[0] for p in polys]
    ring=max(rings,key=area)
    # project: x=lon*cos(lat0), y=lat
    lat0=sum(p[1] for p in ring)/len(ring)
    c=math.cos(math.radians(lat0))
    pts=[(p[0]*c,p[1]) for p in ring]
    # simplify adaptively to <=140 pts
    xs=[p[0] for p in pts]; ys=[p[1] for p in pts]
    span=max(max(xs)-min(xs),max(ys)-min(ys))
    if pts[0]==pts[-1]: pts=pts[:-1]
    # split closed ring at farthest point from pts[0]
    fi=max(range(len(pts)), key=lambda i:(pts[i][0]-pts[0][0])**2+(pts[i][1]-pts[0][1])**2)
    chain1=pts[:fi+1]; chain2=pts[fi:]+[pts[0]]
    eps=span*0.004
    for _ in range(40):
        s=dp(chain1,eps)[:-1]+dp(chain2,eps)[:-1]
        if len(s)<=140: break
        eps*=1.25
    pts=s
    xs=[p[0] for p in pts]; ys=[p[1] for p in pts]
    w=max(xs)-min(xs); h=max(ys)-min(ys); m=max(w,h)
    cx=(max(xs)+min(xs))/2; cy=(max(ys)+min(ys))/2
    norm=[[round(0.5+(x-cx)/m,4), round(0.5-(y-cy)/m,4)] for x,y in pts]
    if norm[0]==norm[-1]: norm=norm[:-1]
    out.append({"name":f['properties']['name_ja'],"pts":norm})
    print(f['properties']['name_ja'], len(norm), round(w/h,2))
out.sort(key=lambda p:p['name'])
json.dump(out,open('/tmp/pref/prefs.json','w'),ensure_ascii=False)
print('total pts',sum(len(p['pts']) for p in out))
