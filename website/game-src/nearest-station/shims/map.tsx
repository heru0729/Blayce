// Stand-in for @hatch/space-sdk/map's MapViewer on the public site.
//
// Renders the same inputs CandidateMap passes (grayscale base map,
// candidate heatmap overlay, numbered suspect pins) with OpenStreetMap
// raster tiles, a canvas heat layer, and HTML pins. CandidateMap itself
// is the space version unchanged.
//
// The view auto-frames the candidate distribution whenever the caller
// passes a new center/zoom (i.e. after each answer), and the player
// can freely pan / zoom in between: drag, mouse wheel, pinch,
// double-click, and the +/- buttons. A "候補に合わせる" button appears
// once the view has been moved away from the auto-framed one.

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

interface View {
  lat: number;
  lng: number;
  zoom: number;
}

const TILE = 256;
const MIN_ZOOM = 3;
const MAX_ZOOM = 16;

function project(lat: number, lng: number, zoom: number) {
  const scale = TILE * 2 ** zoom;
  const x = ((lng + 180) / 360) * scale;
  const sin = Math.sin((lat * Math.PI) / 180);
  const y = (0.5 - Math.log((1 + sin) / (1 - sin)) / (4 * Math.PI)) * scale;
  return { x, y };
}

function unproject(x: number, y: number, zoom: number) {
  const scale = TILE * 2 ** zoom;
  const lng = (x / scale) * 360 - 180;
  const n = Math.PI - (2 * Math.PI * y) / scale;
  const lat = (180 / Math.PI) * Math.atan(0.5 * (Math.exp(n) - Math.exp(-n)));
  return { lat, lng };
}

function clampView(v: View): View {
  return {
    lat: Math.max(-84, Math.min(84, v.lat)),
    lng: ((v.lng + 540) % 360) - 180,
    zoom: Math.max(MIN_ZOOM, Math.min(MAX_ZOOM, v.zoom)),
  };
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
  const [view, setView] = useState<View>(() =>
    clampView({ lat: center.lat, lng: center.lng, zoom }),
  );
  const [moved, setMoved] = useState(false);
  const viewRef = useRef(view);
  viewRef.current = view;
  const sizeRef = useRef(size);
  sizeRef.current = size;

  // Auto-frame: when the caller passes a new camera (candidates moved
  // after an answer), snap back to it. Manual pan/zoom in between is
  // kept until the next camera change.
  const cameraKey = `${center.lat.toFixed(4)},${center.lng.toFixed(4)},${zoom.toFixed(3)}`;
  const lastCameraKey = useRef(cameraKey);
  useEffect(() => {
    if (lastCameraKey.current !== cameraKey) {
      lastCameraKey.current = cameraKey;
      setView(clampView({ lat: center.lat, lng: center.lng, zoom }));
      setMoved(false);
    }
  }, [cameraKey, center.lat, center.lng, zoom]);

  useEffect(() => {
    const el = boxRef.current;
    if (!el) return;
    const ro = new ResizeObserver(() => {
      setSize({ w: el.clientWidth, h: el.clientHeight });
    });
    ro.observe(el);
    return () => ro.disconnect();
  }, []);

  // Zoom keeping the geographic point under (px, py) fixed.
  const zoomAt = (px: number, py: number, nextZoom: number) => {
    const v = viewRef.current;
    const { w, h } = sizeRef.current;
    const z = Math.max(MIN_ZOOM, Math.min(MAX_ZOOM, nextZoom));
    if (z === v.zoom || w === 0) return;
    const c = project(v.lat, v.lng, v.zoom);
    const anchor = unproject(c.x + (px - w / 2), c.y + (py - h / 2), v.zoom);
    const a = project(anchor.lat, anchor.lng, z);
    const nc = unproject(a.x - (px - w / 2), a.y - (py - h / 2), z);
    setView(clampView({ lat: nc.lat, lng: nc.lng, zoom: z }));
    setMoved(true);
  };

  // Mouse wheel zoom (needs a non-passive listener to preventDefault).
  useEffect(() => {
    const el = boxRef.current;
    if (!el) return;
    const onWheel = (e: WheelEvent) => {
      e.preventDefault();
      const rect = el.getBoundingClientRect();
      const step = e.deltaMode === 1 ? e.deltaY * 33 : e.deltaY;
      zoomAt(
        e.clientX - rect.left,
        e.clientY - rect.top,
        viewRef.current.zoom - step * 0.0022,
      );
    };
    el.addEventListener("wheel", onWheel, { passive: false });
    return () => el.removeEventListener("wheel", onWheel);
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, []);

  // Drag pan + pinch zoom via pointer events (mouse and touch alike).
  const pointers = useRef(new Map<number, { x: number; y: number }>());
  const dragDist = useRef(0);
  const pinchDist = useRef(0);
  const [dragging, setDragging] = useState(false);

  const onPointerDown = (e: React.PointerEvent) => {
    (e.currentTarget as HTMLElement).setPointerCapture(e.pointerId);
    pointers.current.set(e.pointerId, { x: e.clientX, y: e.clientY });
    if (pointers.current.size === 1) dragDist.current = 0;
    if (pointers.current.size === 2) {
      const [a, b] = [...pointers.current.values()];
      pinchDist.current = Math.hypot(a!.x - b!.x, a!.y - b!.y);
    }
    setDragging(true);
  };

  const onPointerMove = (e: React.PointerEvent) => {
    const prev = pointers.current.get(e.pointerId);
    if (!prev) return;
    const dx = e.clientX - prev.x;
    const dy = e.clientY - prev.y;
    pointers.current.set(e.pointerId, { x: e.clientX, y: e.clientY });
    if (pointers.current.size === 2) {
      const [a, b] = [...pointers.current.values()];
      const dist = Math.hypot(a!.x - b!.x, a!.y - b!.y);
      const rect = boxRef.current?.getBoundingClientRect();
      if (rect && pinchDist.current > 0 && dist > 0) {
        zoomAt(
          (a!.x + b!.x) / 2 - rect.left,
          (a!.y + b!.y) / 2 - rect.top,
          viewRef.current.zoom + Math.log2(dist / pinchDist.current),
        );
      }
      pinchDist.current = dist;
      dragDist.current += Math.abs(dx) + Math.abs(dy);
      return;
    }
    if (dx === 0 && dy === 0) return;
    dragDist.current += Math.abs(dx) + Math.abs(dy);
    const v = viewRef.current;
    const c = project(v.lat, v.lng, v.zoom);
    const nc = unproject(c.x - dx, c.y - dy, v.zoom);
    setView(clampView({ lat: nc.lat, lng: nc.lng, zoom: v.zoom }));
    if (dragDist.current > 4) setMoved(true);
  };

  const onPointerUp = (e: React.PointerEvent) => {
    pointers.current.delete(e.pointerId);
    if (pointers.current.size === 0) setDragging(false);
    pinchDist.current = 0;
  };

  const z = view.zoom;
  const tileZoom = Math.max(0, Math.min(18, Math.round(z)));
  const tileSize = TILE * 2 ** (z - tileZoom);
  const c = project(view.lat, view.lng, z);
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
  }, [size, view.lat, view.lng, z, overlays]);

  if (tileErrors > 12 && onUnavailable) {
    onUnavailable();
    return null;
  }

  const tiles: Array<{ key: string; left: number; top: number; src: string }> =
    [];
  if (size.w > 0) {
    const x0 = Math.floor(originX / tileSize);
    const x1 = Math.floor((originX + size.w) / tileSize);
    const y0 = Math.floor(originY / tileSize);
    const y1 = Math.floor((originY + size.h) / tileSize);
    const max = 2 ** tileZoom;
    for (let tx = x0; tx <= x1; tx++) {
      for (let ty = y0; ty <= y1; ty++) {
        if (ty < 0 || ty >= max) continue;
        const wrapped = ((tx % max) + max) % max;
        tiles.push({
          key: `${tileZoom}/${tx}/${ty}`,
          left: tx * tileSize - originX,
          top: ty * tileSize - originY,
          src: `https://tile.openstreetmap.org/${tileZoom}/${wrapped}/${ty}.png`,
        });
      }
    }
  }

  const zoomButtonStyle: React.CSSProperties = {
    width: 40,
    height: 40,
    fontSize: 22,
    lineHeight: "40px",
    textAlign: "center",
    background: "rgba(255,255,255,0.92)",
    color: "#333",
    border: "1px solid rgba(0,0,0,0.18)",
    cursor: "pointer",
    padding: 0,
    userSelect: "none",
    touchAction: "manipulation",
  };

  return (
    <div
      ref={boxRef}
      className={className}
      onPointerDown={onPointerDown}
      onPointerMove={onPointerMove}
      onPointerUp={onPointerUp}
      onPointerCancel={onPointerUp}
      onDoubleClick={(e) => {
        const rect = boxRef.current?.getBoundingClientRect();
        if (rect) {
          zoomAt(e.clientX - rect.left, e.clientY - rect.top, view.zoom + 1);
        }
      }}
      onClickCapture={(e) => {
        // A drag that ends on a pin must not select it.
        if (dragDist.current > 6) {
          e.preventDefault();
          e.stopPropagation();
          dragDist.current = 0;
        }
      }}
      style={{
        position: "relative",
        overflow: "hidden",
        background: "#e8e4da",
        touchAction: "none",
        cursor: dragging ? "grabbing" : "grab",
      }}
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
            width: tileSize,
            height: tileSize,
            filter: "grayscale(1) contrast(0.92) brightness(1.05)",
            userSelect: "none",
            pointerEvents: "none",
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
      <div
        style={{
          position: "absolute",
          right: 10,
          top: 10,
          display: "flex",
          flexDirection: "column",
          zIndex: 5,
          borderRadius: 10,
          overflow: "hidden",
          boxShadow: "0 1px 5px rgba(0,0,0,0.25)",
        }}
        onPointerDown={(e) => e.stopPropagation()}
        onDoubleClick={(e) => e.stopPropagation()}
      >
        <button
          type="button"
          aria-label="地図を拡大"
          style={{ ...zoomButtonStyle, borderBottom: "none" }}
          onClick={() => zoomAt(size.w / 2, size.h / 2, view.zoom + 0.8)}
        >
          ＋
        </button>
        <button
          type="button"
          aria-label="地図を縮小"
          style={zoomButtonStyle}
          onClick={() => zoomAt(size.w / 2, size.h / 2, view.zoom - 0.8)}
        >
          −
        </button>
      </div>
      {moved && (
        <button
          type="button"
          onPointerDown={(e) => e.stopPropagation()}
          onClick={() => {
            setView(clampView({ lat: center.lat, lng: center.lng, zoom }));
            setMoved(false);
          }}
          style={{
            position: "absolute",
            right: 10,
            bottom: 22,
            zIndex: 5,
            padding: "6px 12px",
            fontSize: 12,
            fontWeight: 700,
            background: "rgba(255,255,255,0.92)",
            color: "#333",
            border: "1px solid rgba(0,0,0,0.18)",
            borderRadius: 999,
            cursor: "pointer",
            boxShadow: "0 1px 5px rgba(0,0,0,0.25)",
            touchAction: "manipulation",
          }}
        >
          候補に合わせる
        </button>
      )}
      <a
        href="https://www.openstreetmap.org/copyright"
        target="_blank"
        rel="noopener noreferrer"
        onPointerDown={(e) => e.stopPropagation()}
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
