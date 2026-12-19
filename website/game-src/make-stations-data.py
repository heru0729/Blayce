import json, math, csv, collections, os
S=[x for x in json.load(open('/tmp/station_database/out/main/station.json')) if not x['closed']]
L={x['code']:x for x in json.load(open('/tmp/station_database/out/main/line.json')) if not x['closed']}
comp={int(r['code']):r for r in csv.DictReader(open('/tmp/station_database/src/company.csv'))}
def dist(lat1,lng1,lat2,lng2):
    la1,lo1,la2,lo2=map(math.radians,[lat1,lng1,lat2,lng2])
    h=math.sin((la2-la1)/2)**2+math.cos(la1)*math.cos(la2)*math.sin((lo2-lo1)/2)**2
    return 12742*math.asin(math.sqrt(h))
def norm(n):
    for p in ['JR','東急','京王','小田急','西武','東武','京成','京急','相鉄','近鉄','阪急','阪神','南海','京阪','名鉄','地下鉄','市営','都営','メトロ','新幹線']:
        n=n.replace(p,'')
    return n
parent=list(range(len(S)))
def find(x):
    while parent[x]!=x:
        parent[x]=parent[parent[x]];x=parent[x]
    return x
grid=collections.defaultdict(list)
for i,s in enumerate(S): grid[(int(s['lat']*10),int(s['lng']*10))].append(i)
for i,s in enumerate(S):
    for dx in(-1,0,1):
     for dy in(-1,0,1):
      for j in grid.get((int(s['lat']*10)+dx,int(s['lng']*10)+dy),[]):
        if j<=i: continue
        d=dist(s['lat'],s['lng'],S[j]['lat'],S[j]['lng'])
        a,b=norm(s['name']),norm(S[j]['name'])
        if d<0.2 or (d<0.5 and (a==b or a in b or b in a)):
            parent[find(i)]=find(j)
groups=collections.defaultdict(list)
for i in range(len(S)): groups[find(i)].append(i)
# coast segments
coast=json.load(open('/tmp/coast50.geojson'))
segs=[]
for f in coast['features']:
    g=f['geometry']; lines=g['coordinates'] if g['type']=='MultiLineString' else [g['coordinates']]
    for line in lines:
        for (x1,y1),(x2,y2) in zip(line,line[1:]):
            if 128<x1<147 and 30<y1<46: segs.append((y1,x1,y2,x2))
cgrid=collections.defaultdict(list)
for idx,(y1,x1,y2,x2) in enumerate(segs):
    cgrid[(int(y1*2),int(x1*2))].append(idx)
def coast_dist(lat,lng):
    best=999
    for r in range(0,8):
        found=False
        for dx in range(-r,r+1):
         for dy in range(-r,r+1):
          if max(abs(dx),abs(dy))!=r: continue
          for idx in cgrid.get((int(lat*2)+dx,int(lng*2)+dy),[]):
            y1,x1,y2,x2=segs[idx]
            # approx point-seg in km
            kx=111*math.cos(math.radians(lat)); ky=111
            px,py=(lng-x1)*kx,(lat-y1)*ky; vx,vy=(x2-x1)*kx,(y2-y1)*ky
            t=max(0,min(1,(px*vx+py*vy)/max(1e-9,vx*vx+vy*vy)))
            d=math.hypot(px-vx*t,py-vy*t)
            if d<best: best=d; found=True
        if found and best<r*40: break
    return best
# density
sgrid=collections.defaultdict(list)
for i,s in enumerate(S): sgrid[(int(s['lat']*10),int(s['lng']*10))].append(i)
def density(lat,lng,rad):
    n=0
    for dx in(-1,0,1):
     for dy in(-1,0,1):
      for j in sgrid.get((int(lat*10)+dx,int(lng*10)+dy),[]):
        if dist(lat,lng,S[j]['lat'],S[j]['lng'])<=rad: n+=1
    return n
SUBWAY_COMP={18,101,115,130,179,195,200,211,231}
out=[]
for members in groups.values():
    ms=[S[i] for i in members]
    names=[]
    for m in ms:
        if m['name'] not in names: names.append(m['name'])
    lat=sum(m['lat'] for m in ms)/len(ms); lng=sum(m['lng'] for m in ms)/len(ms)
    linecodes=set()
    for m in ms: linecodes.update(m['lines'])
    lines=[L[c] for c in linecodes if c in L]
    flags=0
    for ln in lines:
        c=comp.get(ln.get('company_code',-1),{})
        nm=ln['name']
        if c.get('type')=='1': flags|=1  # JR
        if '新幹線' in nm: flags|=2
        if '地下鉄' in nm or ln.get('company_code',-1) in SUBWAY_COMP: flags|=4
        if c.get('type')=='2': flags|=8  # major private
        if 'モノレール' in nm or '新交通' in nm or 'ゆりかもめ' in nm or 'AGT' in nm: flags|=16
        if '市電' in nm or '路面' in nm or '軌道' in nm: flags|=32
    if flags&8==0 and not flags&1 and not flags&4: flags|=64  # local/third-sector
    d1=density(lat,lng,1); d3=density(lat,lng,3)
    cd=coast_dist(lat,lng)
    pref=ms[0]['prefecture']
    out.append(["/".join(names[:4]),round(lat*1000),round(lng*1000),flags,len(lines),d1,d3,min(999,round(cd*10)),pref])
out.sort(key=lambda x:-x[5])
data={"source":"station_database (CC BY 4.0), Natural Earth coastline (public domain)","stations":len(S),"groups":out}
p=os.path.expanduser('~/workspace/nexus/repo/website/assets/game/stations.json')
json.dump(data,open(p,'w'),ensure_ascii=False,separators=(',',':'))
print(len(S),len(out),os.path.getsize(p))
