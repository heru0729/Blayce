// Station dataset (built at build time from HeartRails Express API +
// Natural Earth + Terrain Tiles) and derived indirect attributes.
// Prefecture/line names are internal only and never asked about.

import rawData from "../data/stations.json";

export interface Station {
  idx: number;
  /** Station group this row belongs to (see StationGroup). */
  groupId: number;
  name: string;
  pref: string;
  lat: number;
  lon: number;
  coastKm: number;
  coastDir: number; // 0=N 1=NE 2=E 3=SE 4=S 5=SW 6=W 7=NW, -1 = far from coast
  elev: number;
  relief: number;
  dens3: number;
  dens10: number;
  spacing: number; // km to nearest neighbouring station
  lines: number;
  flags: number; // 1=JR 2=subway 4=shinkansen 8=terminal 16=private/other
  riverKm: number;
  island: number; // 0=big island, 1=smaller island, 2=tiny island
  lakeKm: number;
  peninsula: number; // 0/1/2 coast on multiple sides
  volcanoKm: number;
  onsenKm: number;
  bridgeKm: number; // distance to a major strait/sea bridge
  metroKm: number; // distance to nearest major city centre
  metroBearing: number; // compass bearing (deg, 0=N) toward that city centre
  bigCityKm: number; // distance to the dominant metropolis (size-weighted)
  bigCityBearing: number; // bearing toward it: the "都心" a player means
  jrKm: number; // distance to nearest station where JR stops
  subwayKm: number; // distance to nearest station where a subway stops
  privateKm: number; // distance to nearest station where a private railway stops
  shinkKm: number; // distance to nearest shinkansen station
  airportKm: number; // distance to nearest airport
  // Landmark proxies: distance to the nearest station whose name carries
  // the landmark (大学・病院・市役所・城・空港…), derived from the dataset.
  uniKm: number;
  hospitalKm: number;
  cityHallKm: number;
  castleKm: number;
  airportStationKm: number;
  shrineKm: number;
  stadiumKm: number;
  parkKm: number;
  hubKm: number; // distance to nearest big interchange (4+ lines)
  fujiKm: number;
  summerSunsetMin: number; // clock minutes of sunset near summer solstice
  winterSunriseMin: number; // clock minutes of sunrise near winter solstice
  snow: number; // 0..1 snow-country score
  warm: number; // 0..1 warm-climate score
  urban: number; // 0..1
  scale: number; // 0..1 station scale
  central: number; // 0..1 dense city centre
  suburb: number; // 0..1 commuter suburb of a major city
  metroScore: number; // 0..1 closeness to a major city
  densScore: number; // 0..1 station-density score
}

/**
 * A station group: rows that are the same place in the player's
 * experience even though the dataset splits them by operator — a
 * private-line station and the JR station across the street under a
 * different name, or a giant terminal split across companies. The
 * player answers about the station front they use, so inference,
 * suspects, map pins and guesses all work per group: a guess naming
 * the group counts as a hit whichever member is the player's station.
 * Most groups hold a single station.
 */
export interface StationGroup {
  id: number;
  /** Members in display order (most lines first, then shortest name). */
  members: Station[];
  /** Member names joined with "／" for display. */
  label: string;
  /** Prefecture(s) of the members, joined when a group crosses a border. */
  pref: string;
  lat: number;
  lon: number;
}

type Row = [string, number, number, number, number, number, number, number, number, number, number, number, number, number, number, number, number];

const data = rawData as unknown as { prefs: string[]; rows: Row[] };

export const sig = (x: number) => 1 / (1 + Math.exp(-x));
export const clamp = (x: number, lo = 0, hi = 1) => Math.min(hi, Math.max(lo, x));

export function distKm(lat1: number, lon1: number, lat2: number, lon2: number): number {
  const dx = (lon1 - lon2) * 111.32 * Math.cos((((lat1 + lat2) / 2) * Math.PI) / 180);
  const dy = (lat1 - lat2) * 110.57;
  return Math.hypot(dx, dy);
}

// Major city centres (approximate coordinates + relative size) for
// metro-distance proxies. The size weight picks the dominant metropolis
// a player means by "大都市の中心": in the capital region that is Tokyo
// even where Yokohama is nearer, and around Osaka it is Osaka even for
// stations closer to Kobe or Kyoto.
const METROS: Array<[number, number, number]> = [
  [35.681, 139.767, 10], [35.466, 139.622, 3.5], [35.171, 136.881, 6], [34.702, 135.496, 8],
  [35.011, 135.768, 3], [34.69, 135.196, 3], [33.59, 130.401, 4], [43.062, 141.354, 3.5],
  [38.26, 140.882, 2.5], [34.398, 132.475, 2.5], [33.883, 130.875, 1.5], [37.912, 139.062, 1.5],
  [34.666, 133.918, 1.5], [32.79, 130.689, 1.5], [31.584, 130.541, 1.2], [33.842, 132.765, 1.2],
  [36.578, 136.648, 1.2], [34.972, 138.389, 1.5], [34.703, 137.734, 1.2], [36.559, 139.898, 1.2],
  [36.322, 139.013, 1], [36.371, 140.476, 1], [36.643, 138.189, 1], [35.409, 136.756, 1],
  [34.685, 135.818, 1.2], [34.232, 135.191, 1], [34.35, 134.047, 1], [34.075, 134.559, 1],
  [33.567, 133.546, 1], [33.238, 131.609, 1], [32.752, 129.869, 1.2], [31.916, 131.424, 1],
  [33.264, 130.297, 1], [40.829, 140.734, 1], [39.702, 141.136, 1], [39.718, 140.128, 1],
  [38.249, 140.327, 1], [37.76, 140.474, 1], [36.701, 137.213, 1], [36.062, 136.223, 1],
  [35.667, 138.568, 1], [36.231, 137.964, 1], [34.735, 136.511, 1], [33.953, 130.922, 1],
  [35.464, 133.062, 1], [35.494, 134.237, 1], [43.763, 142.359, 1.2], [41.774, 140.726, 1],
  [42.923, 143.204, 1], [42.985, 144.382, 1], [26.213, 127.679, 1.5],
];

// Major airports (approximate coordinates) for plane-sound proxy.
const AIRPORTS: Array<[number, number]> = [
  [35.549, 139.78], [35.772, 140.393], [34.858, 136.805], [34.435, 135.244],
  [34.791, 135.438], [34.633, 135.224], [42.775, 141.692], [41.77, 140.822],
  [40.735, 140.691], [38.14, 140.917], [37.956, 139.112], [36.394, 136.407],
  [36.648, 137.188], [34.796, 138.189], [34.757, 133.855], [34.436, 132.919],
  [33.93, 131.279], [34.214, 134.015], [33.827, 132.699], [33.546, 133.669],
  [33.596, 130.451], [33.845, 131.035], [33.15, 130.302], [32.917, 129.914],
  [32.837, 130.855], [33.479, 131.737], [31.877, 131.449], [31.803, 130.719],
  [26.196, 127.646], [39.615, 140.219], [38.412, 140.371], [37.227, 140.431],
  [36.181, 140.415], [36.167, 137.923], [35.53, 134.167], [35.413, 132.89],
  [34.133, 134.607], [43.671, 142.447], [42.733, 143.217], [43.041, 144.193],
  [43.88, 144.164], [45.404, 141.801], [38.812, 139.787], [39.429, 141.135],
  [28.431, 129.713], [24.783, 125.295], [24.396, 124.245], [33.115, 139.786],
  [30.605, 130.991], [30.385, 130.659],
];

/** Clock time (minutes) of sunrise/sunset at solstice, ignoring refraction. */
function solsticeClockMin(lat: number, lon: number, declDeg: number, sunset: boolean): number {
  const phi = (lat * Math.PI) / 180;
  const decl = (declDeg * Math.PI) / 180;
  const cosH = Math.min(1, Math.max(-1, -Math.tan(phi) * Math.tan(decl)));
  const halfDayMin = (Math.acos(cosH) * 180) / Math.PI / 15 * 60;
  const solarNoonClock = 12 * 60 + (135 - lon) * 4; // JST meridian 135E
  return sunset ? solarNoonClock + halfDayMin : solarNoonClock - halfDayMin;
}


// Hand-coded notable places (approximate coordinates) for experiential
// distance proxies: lakes (centre + rough radius), volcanoes, hot-spring
// towns, major sea bridges.
const LAKES: Array<[number, number, number]> = [
  [35.25, 136.08, 18], [36.03, 140.4, 9], [34.75, 137.58, 6], [35.45, 132.92, 6],
  [35.5, 133.2, 6], [37.47, 140.1, 7], [42.6, 140.85, 5], [42.75, 141.35, 6],
  [43.6, 144.33, 6], [43.57, 144.56, 3], [43.45, 144.1, 4], [44.13, 143.95, 8],
  [43.98, 144.17, 4], [40.47, 140.87, 6], [39.72, 140.66, 4], [36.05, 138.08, 4],
  [35.21, 139.01, 3], [36.74, 139.45, 3], [35.52, 138.75, 2.5], [35.42, 138.88, 2.5],
  [35.77, 140.22, 4], [35.86, 140.05, 3], [36.28, 140.52, 3], [36.02, 140.55, 6],
  [36.68, 136.68, 3], [35.58, 135.88, 3], [31.23, 130.58, 2.5], [38.08, 138.42, 3],
  [40.02, 140.02, 7], [40.75, 141.32, 5], [43.25, 145.35, 5], [44.35, 142.24, 4],
  [43.38, 143.18, 3], [43.27, 143.1, 2.5],
];
const VOLCANOES: Array<[number, number]> = [
  [43.38, 144.01], [42.69, 141.38], [42.54, 140.84], [42.06, 140.68], [41.81, 141.16],
  [43.42, 142.69], [43.66, 142.85], [44.08, 145.16], [40.65, 140.31], [40.66, 140.88],
  [39.76, 140.8], [39.85, 141.0], [39.1, 140.05], [38.14, 140.44], [37.6, 140.07],
  [37.12, 139.97], [36.8, 139.38], [36.64, 138.54], [36.41, 138.52], [35.89, 137.48],
  [36.23, 137.59], [36.58, 137.62], [36.16, 136.77], [35.36, 138.73], [35.23, 139.02],
  [34.72, 139.39], [34.08, 139.53], [33.13, 139.79], [35.37, 133.55], [35.13, 132.62],
  [33.28, 131.39], [33.29, 131.43], [33.09, 131.25], [32.88, 131.1], [32.76, 130.3],
  [31.93, 130.86], [31.59, 130.66], [31.18, 130.53],
];
const ONSEN: Array<[number, number]> = [
  [42.42, 141.14], [42.57, 140.82], [42.97, 141.17], [41.78, 140.79], [40.9, 140.86],
  [40.65, 140.85], [39.37, 141.13], [38.74, 140.72], [38.23, 140.72], [38.57, 140.53],
  [38.17, 140.4], [37.48, 139.95], [37.83, 140.45], [37.47, 140.26], [37.1, 140.0],
  [36.82, 139.72], [36.62, 138.6], [36.5, 138.92], [36.69, 138.77], [36.78, 138.97],
  [35.23, 139.1], [35.1, 139.08], [34.97, 139.1], [34.97, 138.93], [34.68, 138.95],
  [35.65, 138.64], [36.05, 138.11], [36.92, 138.45], [36.15, 137.63], [36.19, 137.55],
  [35.81, 137.24], [35.01, 136.46], [34.8, 135.25], [35.63, 134.81], [33.68, 135.35],
  [33.63, 135.94], [35.45, 133.37], [35.42, 133.01], [35.2, 133.74], [33.85, 132.79],
  [33.1, 129.99], [33.2, 130.02], [32.74, 130.26], [33.08, 131.14], [33.26, 131.36],
  [33.28, 131.49], [32.21, 130.76], [31.93, 130.8], [31.23, 130.63], [31.81, 130.31],
  [33.83, 135.77], [34.19, 133.82],
];
const BRIDGES: Array<[number, number]> = [
  [33.96, 130.96], [34.62, 135.02], [34.39, 133.81], [34.24, 133.05], [34.12, 132.99],
  [34.24, 134.65], [35.46, 139.87], [35.05, 136.68], [33.9, 130.81], [33.36, 129.56],
  [32.62, 130.44], [34.68, 137.6], [35.21, 135.94], [35.53, 133.2], [34.35, 130.89],
  [33.54, 129.89], [33.37, 129.42], [37.13, 136.99], [38.87, 141.61], [33.92, 132.19],
  [34.21, 133.07], [34.34, 133.18], [34.3, 133.09], [34.4, 133.19], [32.69, 129.75],
  [33.03, 129.58], [33.68, 130.3],
];

// Snow-country score by prefecture (index aligned with data.prefs order:
// Hokkaido..Okinawa). Heuristic climate knowledge, refined by elevation.
const SNOW_BY_PREF = [
  1.0, 0.95, 0.85, 0.45, 0.95, 0.9, 0.6, 0.15, 0.25, 0.35, // 北海道..群馬
  0.1, 0.05, 0.05, 0.08, 0.85, 0.8, 0.7, 0.65, 0.3, 0.75, // 埼玉..長野
  0.45, 0.05, 0.05, 0.1, 0.3, 0.25, 0.05, 0.25, 0.15, 0.1, // 岐阜..和歌山
  0.55, 0.45, 0.1, 0.2, 0.15, 0.05, 0.05, 0.1, 0.15, 0.05, // 鳥取..福岡
  0.05, 0.08, 0.05, 0.15, 0.0, 0.05, 0.0, // 佐賀..沖縄
];

// Operator/region prefixes that mark "the same station, another
// company's name for it": stripping one leaves the shared core name.
const COMPANY_PREFIXES = [
  "京成", "京急", "京王", "小田急", "西武", "東武", "名鉄", "近鉄", "阪急",
  "阪神", "南海", "西鉄", "京阪", "山陽", "相鉄", "東急", "JR", "嵐電",
  "神戸", "大阪", "武蔵", "新線", "東葉", "北総", "広電", "琴電", "北鉄",
  "電鉄", "高速", "地下鉄", "モノレール", "湘南", "あすなろう",
];

function normalizeName(name: string): string {
  return name
    .replaceAll("の", "ノ")
    .replaceAll("ヶ", "ケ")
    .replaceAll("ヵ", "カ")
    .replace(/[・\-ー]/g, "");
}

/** Name with a company prefix and a 駅/駅前 suffix stripped, if present. */
function coreName(name: string): string {
  let n = normalizeName(name);
  for (const prefix of COMPANY_PREFIXES) {
    if (n.startsWith(prefix) && n.length > prefix.length + 1) {
      n = n.slice(prefix.length);
      break;
    }
  }
  return n.replace(/(駅前|駅)$/, "");
}

/**
 * How two names relate: "strong" when one is the other plus a company
 * prefix or a 駅前 suffix (or both strip to the same core), "direction"
 * when they differ only by a compass direction or exit, else null.
 */
function nameRelation(a: string, b: string): "strong" | "direction" | null {
  const na = normalizeName(a);
  const nb = normalizeName(b);
  if (na === nb) return "strong";
  const ca = coreName(a);
  const cb = coreName(b);
  if (ca.length >= 2 && ca === cb) return "strong";
  const [short, long] = na.length <= nb.length ? [na, nb] : [nb, na];
  if (short.length < 2 || !long.includes(short)) return null;
  const extra = long.replace(short, "");
  if (
    extra === "駅" || extra === "駅前" || extra === "前" ||
    COMPANY_PREFIXES.some((p) => extra === p || extra.startsWith(p))
  ) return "strong";
  if (["東", "西", "南", "北", "中央", "西口", "東口", "南口", "北口"].includes(extra)) {
    return "direction";
  }
  return null;
}

/**
 * Group rows that are one place in the player's experience (see
 * StationGroup). Two rows join when they are the same name nearby,
 * when different operator kinds (JR / subway / private) sit within
 * 300m — an interchange split across companies — when their names
 * mark them as the same station under another company's name within
 * 800m (a giant terminal's outlying company station), when they
 * differ only by direction within 500m, or when they are within
 * 200m at all. Tram-like stops (private/other only, same-line
 * neighbours a few hundred metres apart) never chain into a group
 * unless their names say they are the same station: a tram line's
 * consecutive stops are distinct places, however close.
 * Runs on raw line counts/flags, before attribute sharing below.
 */
function computeGroups(base: Station[]): StationGroup[] {
  const parent = base.map((_, i) => i);
  const find = (x: number): number => {
    let root = x;
    while (parent[root] !== root) root = parent[root] ?? root;
    while (parent[x] !== root) {
      const next = parent[x] ?? root;
      parent[x] = root;
      x = next;
    }
    return root;
  };
  const operatorKinds = (s: Station) => s.flags & 0b10111; // JR/subway/shinkansen/private
  const tramLike = (s: Station) => operatorKinds(s) === 16 && s.spacing <= 0.45;
  const joins = (s: Station, t: Station, d: number): boolean => {
    const relation = nameRelation(s.name, t.name);
    if (tramLike(s) && tramLike(t) && relation !== "strong") return false;
    if (s.name === t.name && d <= 1.2) return true;
    if (d <= 0.3 && operatorKinds(s) !== operatorKinds(t)) return true;
    if (relation === "strong" && d <= 0.8) return true;
    if (relation === "direction" && d <= 0.5) return true;
    return d <= 0.2;
  };
  const cell = 0.012; // ~1.3km of latitude; neighbours cover the 1.2km rule
  const grid = new Map<string, number[]>();
  base.forEach((s, i) => {
    const key = `${Math.floor(s.lat / cell)},${Math.floor(s.lon / cell)}`;
    const arr = grid.get(key) ?? [];
    arr.push(i);
    grid.set(key, arr);
  });
  for (const s of base) {
    const cx = Math.floor(s.lat / cell);
    const cy = Math.floor(s.lon / cell);
    for (let gx = cx - 1; gx <= cx + 1; gx++) {
      for (let gy = cy - 1; gy <= cy + 1; gy++) {
        for (const j of grid.get(`${gx},${gy}`) ?? []) {
          if (j <= s.idx) continue;
          const t = base[j];
          if (!t) continue;
          const d = distKm(s.lat, s.lon, t.lat, t.lon);
          if (d <= 1.2 && joins(s, t, d)) {
            const rs = find(s.idx);
            const rt = find(t.idx);
            if (rs !== rt) parent[rs] = rt;
          }
        }
      }
    }
  }
  const byRoot = new Map<number, Station[]>();
  for (const s of base) {
    const root = find(s.idx);
    const arr = byRoot.get(root) ?? [];
    arr.push(s);
    byRoot.set(root, arr);
  }
  const groups: StationGroup[] = [];
  for (const members of byRoot.values()) {
    // Display order: the biggest station first, then shorter names.
    members.sort((a, b) => b.lines - a.lines || a.name.length - b.name.length || a.idx - b.idx);
    const id = groups.length;
    for (const m of members) m.groupId = id;
    let latSum = 0;
    let lonSum = 0;
    let wSum = 0;
    for (const m of members) {
      const w = m.lines + 1;
      latSum += w * m.lat;
      lonSum += w * m.lon;
      wSum += w;
    }
    // Display label: member names joined with "／", deduplicated after
    // normalizing (の/ノ, ヶ/ケ…) and dropping a trailing 駅 — every
    // display site appends 駅 itself, so 住吉＋住吉 must not become
    // "住吉／住吉駅" and 富山＋富山駅 must not become "富山／富山駅駅".
    // Genuinely different names (溝の口／武蔵溝ノ口) stay side by side.
    const seenNames = new Set<string>();
    const labelNames: string[] = [];
    for (const m of members) {
      const display = m.name.length > 1 ? m.name.replace(/駅$/, "") : m.name;
      const key = normalizeName(display);
      if (seenNames.has(key)) continue;
      seenNames.add(key);
      labelNames.push(display);
    }
    groups.push({
      id,
      members,
      label: labelNames.join("／"),
      pref: [...new Set(members.map((m) => m.pref))].join("・"),
      lat: latSum / wSum,
      lon: lonSum / wSum,
    });
  }
  return groups;
}

/**
 * The dataset keeps some interchanges as separate rows (a private-line
 * station and the JR station 130m away under a different name, or the
 * same name split across operators). In the player's experience those
 * are one interchange for transferring: "乗り換えできる路線が2つ以上"
 * is yes. So stations within 300m of each other — or same-name
 * stations within 1.2km — share line counts. Sharing across a whole
 * station group was tried and hurt: an outlying company station
 * inheriting a giant terminal's line count makes it look like a
 * terminal itself and distorts every scale question. Operator flags
 * are only shared between same-name rows: at a
 * differently-named neighbour the player may still answer
 * "JRは止まらない" about their own station, and the walkable-JR
 * question covers that case instead.
 */
function shareAdjacentInterchanges(base: Station[]): void {
  const cell = 0.006; // ~660m of latitude
  const grid = new Map<string, number[]>();
  base.forEach((s, i) => {
    const key = `${Math.floor(s.lat / cell)},${Math.floor(s.lon / cell)}`;
    const arr = grid.get(key) ?? [];
    arr.push(i);
    grid.set(key, arr);
  });
  const addLines = new Float64Array(base.length);
  const addFlags = new Int32Array(base.length);
  for (const s of base) {
    const cx = Math.floor(s.lat / cell);
    const cy = Math.floor(s.lon / cell);
    for (let gx = cx - 2; gx <= cx + 2; gx++) {
      for (let gy = cy - 2; gy <= cy + 2; gy++) {
        for (const j of grid.get(`${gx},${gy}`) ?? []) {
          if (j <= s.idx) continue;
          const t = base[j];
          if (!t) continue;
          const d = distKm(s.lat, s.lon, t.lat, t.lon);
          if (d > 0.3 && !(s.name === t.name && d <= 1.2)) continue;
          addLines[s.idx] = (addLines[s.idx] ?? 0) + t.lines;
          addLines[t.idx] = (addLines[t.idx] ?? 0) + s.lines;
          if (s.name === t.name) {
            addFlags[s.idx] = (addFlags[s.idx] ?? 0) | t.flags;
            addFlags[t.idx] = (addFlags[t.idx] ?? 0) | s.flags;
          }
        }
      }
    }
  }
  for (const s of base) {
    const extra = addLines[s.idx] ?? 0;
    if (extra > 0) {
      s.lines = Math.min(10, s.lines + extra);
      s.flags |= addFlags[s.idx] ?? 0;
      s.scale = sig((s.lines - 1.6) / 1.1);
    }
  }
}

function buildStations(): { stations: Station[]; groups: StationGroup[] } {
  const base = data.rows.map((r, idx) => {
    const lat = r[2] / 10000;
    const lon = r[3] / 10000;
    const dens10 = r[9];
    const densScore = sig((Math.log(1 + dens10) - 3.1) / 0.85);
    let metroKm = Infinity;
    let metroBearing = 0;
    let bigCityKm = Infinity;
    let bigCityBearing = 0;
    let bigCityScore = -1;
    for (const [mlat, mlon, size] of METROS) {
      const d = distKm(lat, lon, mlat, mlon);
      const dx = (mlon - lon) * Math.cos((lat * Math.PI) / 180);
      const dy = mlat - lat;
      const bearing = ((Math.atan2(dx, dy) * 180) / Math.PI + 360) % 360;
      if (d < metroKm) {
        metroKm = d;
        metroBearing = bearing;
      }
      const score = size / (d + 12);
      if (score > bigCityScore) {
        bigCityScore = score;
        bigCityKm = d;
        bigCityBearing = bearing;
      }
    }
    const metroScore = sig((55 - metroKm) / 22);
    const elev = r[6];
    const snow = clamp((SNOW_BY_PREF[r[1]] ?? 0.1) + elev / 2200 + Math.max(0, lat - 40) * 0.02);
    return {
      idx,
      groupId: -1, // assigned by computeGroups below
      name: r[0],
      pref: data.prefs[r[1]] ?? "",
      lat,
      lon,
      coastKm: r[4] / 10,
      coastDir: r[5],
      elev,
      relief: r[7],
      dens3: r[8],
      dens10,
      spacing: r[10] / 10,
      lines: r[11],
      flags: r[12],
      riverKm: r[13] / 10,
      island: r[14],
      lakeKm: Math.min(r[15] / 10, ...LAKES.map(([a, b, rad]) => Math.max(0, distKm(lat, lon, a, b) - rad))),
      peninsula: r[16],
      volcanoKm: Math.min(...VOLCANOES.map(([a, b]) => distKm(lat, lon, a, b))),
      onsenKm: Math.min(...ONSEN.map(([a, b]) => distKm(lat, lon, a, b))),
      bridgeKm: Math.min(...BRIDGES.map(([a, b]) => distKm(lat, lon, a, b))),
      metroKm,
      metroBearing,
      bigCityKm,
      bigCityBearing,
      jrKm: Infinity,
      subwayKm: Infinity,
      privateKm: Infinity,
      shinkKm: Infinity,
      airportKm: Math.min(...AIRPORTS.map(([alat, alon]) => distKm(lat, lon, alat, alon))),
      uniKm: Infinity,
      hospitalKm: Infinity,
      cityHallKm: Infinity,
      castleKm: Infinity,
      airportStationKm: Infinity,
      shrineKm: Infinity,
      stadiumKm: Infinity,
      parkKm: Infinity,
      hubKm: Infinity,
      fujiKm: distKm(lat, lon, 35.3606, 138.7274),
      summerSunsetMin: solsticeClockMin(lat, lon, 23.44, true),
      winterSunriseMin: solsticeClockMin(lat, lon, -23.44, false),
      snow,
      warm: clamp(sig((36.8 - lat) / 2.2) - elev / 1600),
      urban: clamp(0.6 * densScore + 0.4 * metroScore),
      scale: sig((r[11] - 1.6) / 1.1),
      central: sig((r[8] - 18) / 10),
      suburb: sig((metroKm - 4) / 4) * sig((55 - metroKm) / 12),
      metroScore,
      densScore,
    } satisfies Station;
  });
  const groups = computeGroups(base);
  shareAdjacentInterchanges(base);
  const nearestKm = (targets: Station[], s: Station, capKm = Infinity): number => {
    // Squared-distance scan with a per-station longitude scale: these are
    // experiential proxies, so approximate distances are plenty. With a
    // cap, far targets are skipped by a latitude prefilter and the
    // result saturates at the cap (all the question models need).
    const kx = 111.32 * Math.cos((s.lat * Math.PI) / 180);
    const capLat = capKm / 110.57;
    let bestSq = capKm * capKm;
    for (const t of targets) {
      if (Math.abs(s.lat - t.lat) > capLat) continue;
      const dx = (s.lon - t.lon) * kx;
      if (dx * dx >= bestSq) continue;
      const dy = (s.lat - t.lat) * 110.57;
      const dSq = dx * dx + dy * dy;
      if (dSq < bestSq) bestSq = dSq;
    }
    return Math.sqrt(bestSq);
  };
  const shink = base.filter((s) => s.flags & 4);
  const jrStations = base.filter((s) => s.flags & 1);
  const subwayStations = base.filter((s) => s.flags & 2);
  const privateStations = base.filter((s) => s.flags & 16);
  const unis = base.filter((s) => /大学|医大|学園前|キャンパス/.test(s.name));
  const hospitals = base.filter((s) => /病院|医大|医療センター/.test(s.name));
  const cityHalls = base.filter((s) => /市役所|県庁|区役所|町役場|村役場/.test(s.name));
  const castles = base.filter((s) => /城/.test(s.name) && !/城東|城西|城南|城北|城下|城山|城ヶ|城ケ/.test(s.name));
  const airportStations = base.filter((s) => s.name.includes("空港"));
  const shrines = base.filter((s) => /神社|大社|八幡|稲荷|寺$|寺前/.test(s.name));
  const stadiums = base.filter((s) => /球場|スタジアム|アリーナ|ドーム/.test(s.name));
  const parks = base.filter((s) => s.name.includes("公園"));
  const hubs = base.filter((s) => s.lines >= 4);
  for (const s of base) {
    s.jrKm = nearestKm(jrStations, s, 6);
    s.subwayKm = nearestKm(subwayStations, s, 6);
    s.privateKm = nearestKm(privateStations, s, 6);
    s.shinkKm = nearestKm(shink, s);
    s.uniKm = nearestKm(unis, s);
    s.hospitalKm = nearestKm(hospitals, s);
    s.cityHallKm = nearestKm(cityHalls, s);
    s.castleKm = nearestKm(castles, s);
    s.airportStationKm = nearestKm(airportStations, s);
    s.shrineKm = nearestKm(shrines, s);
    s.stadiumKm = nearestKm(stadiums, s);
    s.parkKm = nearestKm(parks, s);
    // A major city centre counts as a terminal area too: regional capitals
    // (Sapporo, Matsuyama…) have few counted lines at the merged station
    // but are unmistakably the big terminal for their area.
    s.hubKm = Math.min(nearestKm(hubs, s), s.metroKm + 1);
  }
  return { stations: base, groups };
}

const built = buildStations();
export const STATIONS: Station[] = built.stations;
export const STATION_GROUPS: StationGroup[] = built.groups;
export const STATION_COUNT = STATIONS.length;

/** The group a station belongs to. */
export function groupOf(station: Station): StationGroup {
  return STATION_GROUPS[station.groupId] ?? {
    id: station.groupId,
    members: [station],
    label: station.name.length > 1 ? station.name.replace(/駅$/, "") : station.name,
    pref: station.pref,
    lat: station.lat,
    lon: station.lon,
  };
}
