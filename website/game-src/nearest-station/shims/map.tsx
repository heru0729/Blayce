// Stand-in for @hatch/space-sdk/map's MapViewer on the public site.
//
// Renders the same inputs CandidateMap passes (grayscale base map,
// candidate heatmap overlay, numbered suspect pins) with OpenStreetMap
// raster tiles, a canvas heat layer, and HTML pins. CandidateMap itself
// is the space version unchanged.

import { useEffect, useRef, useState } from "react";

interface Place {
  label: string;
  lat: number;
  lng: number;
}

interface OverlayFeature {
  geometry: { coordinates: [number, number] };
  properties: { name?: string; w?: number };
}

interface Overlay {
  id: string;
  data: { features: OverlayFeature[] };
}

const TILE = 256;

function project(lat: number, lng: number, zoom: number) {
  const scale = TILE * 2 ** zoom;
  const x = ((lng + 180) / 360) * scale;
  const sin = Math.sin((lat * Math.PI) / 180);
  const y = (0.5 - Math.log((1 + sin) / (1 - sin)) / (4 * Math.PI)) * scale;
  return { x, y };
}

export function MapViewer({
  className = "",
  center,
  zoom,
  places = [],
  overlays = [],
  marker,
  tooltip,
  selectedIndex = null,
  onSelectPlace,
  onUnavailable,
}: {
  className?: string;
  baseStyle?: string;
  center: { lat: number; lng: number };
  zoom: number;
  places?: Place[];
  overlays?: Overlay[];
  marker?: (place: Place, index: number, isSelected: boolean) => string;
  tooltip?: (feature: unknown) => string;
  selectedIndex?: number | null;
  onSelectPlace?: (index: number | null) => void;
  onUnavailable?: () => void;
}) {
  const boxRef = useRef<HTMLDivElement>(null);
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const [size, setSize] = useState({ w: 0, h: 0 });
  const [tileErrors, setTileErrors] = useState(0);

  useEffect(() => {
    const el = boxRef.current;
    if (!el) return;
    const ro = new ResizeObserver(() => {
      setSize({ w: el.clientWidth, h: el.clientHeight });
    });
    ro.observe(el);
    return () => ro.disconnect();
  }, []);

  const z = Math.max(2, Math.min(18, Math.round(zoom)));
  const c = project(center.lat, center.lng, z);
  const originX = c.x - size.w / 2;
  const originY = c.y - size.h / 2;
  const toPx = (lat: number, lng: number) => {
    const p = project(lat, lng, z);
    return { x: p.x - originX, y: p.y - originY };
  };

  const features = overlays.flatMap((o) => o.data?.features ?? []);

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas || size.w === 0) return;
    const dpr = window.devicePixelRatio || 1;
    canvas.width = size.w * dpr;
    canvas.height = size.h * dpr;
    const ctx = canvas.getContext("2d");
    if (!ctx) return;
    ctx.scale(dpr, dpr);
    ctx.clearRect(0, 0, size.w, size.h);
    // Heat dots, weakest first so the leader sits on top. Colours match
    // the heatmap ramp CandidateMap declares.
    const sorted = [...features].sort(
      (a, b) => (a.properties.w ?? 0) - (b.properties.w ?? 0),
    );
    for (const f of sorted) {
      const w = f.properties.w ?? 0;
      if (w <= 0) continue;
      const [lng, lat] = f.geometry.coordinates;
      const { x, y } = toPx(lat, lng);
      if (x < -40 || y < -40 || x > size.w + 40 || y > size.h + 40) continue;
      const r = 13 + 16 * w;
      const grad = ctx.createRadialGradient(x, y, 0, x, y, r);
      const core =
        w > 0.8
          ? "rgba(201,58,18,0.85)"
          : w > 0.5
            ? "rgba(232,93,38,0.7)"
            : w > 0.2
              ? "rgba(240,118,58,0.5)"
              : "rgba(232,155,60,0.3)";
      grad.addColorStop(0, core);
      grad.addColorStop(1, "rgba(232,155,60,0)");
      ctx.fillStyle = grad;
      ctx.beginPath();
      ctx.arc(x, y, r, 0, Math.PI * 2);
      ctx.fill();
    }
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [size, center.lat, center.lng, z, overlays]);

  if (tileErrors > 12 && onUnavailable) {
    onUnavailable();
    return null;
  }

  const tiles: Array<{ key: string; left: number; top: number; src: string }> =
    [];
  if (size.w > 0) {
    const x0 = Math.floor(originX / TILE);
    const x1 = Math.floor((originX + size.w) / TILE);
    const y0 = Math.floor(originY / TILE);
    const y1 = Math.floor((originY + size.h) / TILE);
    const max = 2 ** z;
    for (let tx = x0; tx <= x1; tx++) {
      for (let ty = y0; ty <= y1; ty++) {
        if (ty < 0 || ty >= max) continue;
        const wrapped = ((tx % max) + max) % max;
        tiles.push({
          key: `${tx}/${ty}`,
          left: tx * TILE - originX,
          top: ty * TILE - originY,
          src: `https://tile.openstreetmap.org/${z}/${wrapped}/${ty}.png`,
        });
      }
    }
  }

  return (
    <div
      ref={boxRef}
      className={className}
      style={{ position: "relative", overflow: "hidden", background: "#e8e4da" }}
    >
      {tiles.map((t) => (
        <img
          key={t.key}
          src={t.src}
          alt=""
          draggable={false}
          onError={() => setTileErrors((n) => n + 1)}
          style={{
            position: "absolute",
            left: t.left,
            top: t.top,
            width: TILE,
            height: TILE,
            filter: "grayscale(1) contrast(0.92) brightness(1.05)",
            userSelect: "none",
          }}
        />
      ))}
      <canvas
        ref={canvasRef}
        style={{
          position: "absolute",
          inset: 0,
          width: size.w,
          height: size.h,
          pointerEvents: "none",
        }}
      />
      {places.map((place, i) => {
        const { x, y } = toPx(place.lat, place.lng);
        const isSelected = selectedIndex === i;
        return (
          <button
            key={`${place.label}-${i}`}
            type="button"
            title={
              tooltip
                ? tooltip({ properties: { name: place.label.replace(/駅$/, "") } })
                : place.label
            }
            aria-label={place.label}
            onClick={() => onSelectPlace?.(isSelected ? null : i)}
            style={{
              position: "absolute",
              left: x,
              top: y,
              transform: "translate(-50%, -50%)",
              background: "none",
              border: "none",
              padding: 0,
              cursor: "pointer",
              zIndex: isSelected ? 3 : 2,
            }}
            dangerouslySetInnerHTML={{
              __html: marker ? marker(place, i, isSelected) : String(i + 1),
            }}
          />
        );
      })}
      <a
        href="https://www.openstreetmap.org/copyright"
        target="_blank"
        rel="noopener noreferrer"
        style={{
          position: "absolute",
          right: 4,
          bottom: 2,
          fontSize: 10,
          color: "#555",
          background: "rgba(255,255,255,0.75)",
          padding: "0 4px",
          borderRadius: 4,
          zIndex: 4,
        }}
      >
        © OpenStreetMap contributors
      </a>
    </div>
  );
}
