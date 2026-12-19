// Candidate map: heatmap of the wider candidate set plus numbered pins for
// the top suspects, so the narrowing is visible as answers come in.
// Falls back to the suspects list when the map control cannot run.

import { useMemo, useState } from "react";
import { MapViewer } from "@hatch/space-sdk/map";
import type { Candidate } from "../game/engine";
import { SuspectsList } from "./Suspects";

export function CandidateMap({
  top,
  points,
  effective,
  selected,
  onSelect,
}: {
  top: Candidate[];
  points: Candidate[];
  effective: number;
  selected: number | null;
  onSelect: (index: number | null) => void;
}) {
  const [unavailable, setUnavailable] = useState(false);

  const overlays = useMemo(() => {
    const topProb = points[0]?.prob ?? 0;
    if (topProb <= 0) return [];
    return [
      {
        id: "candidates",
        data: {
          type: "FeatureCollection",
          features: points.map(({ group, prob }) => ({
            type: "Feature",
            geometry: { type: "Point", coordinates: [group.lon, group.lat] },
            properties: {
              name: group.label,
              // sqrt keeps the tail visible without drowning the leader.
              w: Math.sqrt(prob / topProb),
            },
          })),
        },
        layers: [
          {
            id: "candidates-heat",
            type: "heatmap",
            source: "candidates",
            paint: {
              "heatmap-weight": ["get", "w"],
              "heatmap-intensity": 1.1,
              "heatmap-radius": 26,
              "heatmap-opacity": 0.85,
              "heatmap-color": [
                "interpolate",
                ["linear"],
                ["heatmap-density"],
                0, "rgba(232,155,60,0)",
                0.2, "rgba(232,155,60,0.35)",
                0.5, "rgba(240,118,58,0.55)",
                0.8, "rgba(232,93,38,0.8)",
                1, "rgba(201,58,18,0.95)",
              ],
            },
          },
        ],
      },
    ];
  }, [points]);

  // Frame the candidate distribution (not just the top pins, which cluster
  // in Tokyo early on): percentile bbox of the top 100, zoom to fit.
  const camera = useMemo(() => {
    const pts = points.slice(0, 100);
    if (pts.length === 0) return { center: { lat: 37.5, lng: 138.5 }, zoom: 4.6 };
    const lats = pts.map((p) => p.group.lat).sort((a, b) => a - b);
    const lons = pts.map((p) => p.group.lon).sort((a, b) => a - b);
    const pick = (arr: number[], q: number) =>
      arr[Math.min(arr.length - 1, Math.max(0, Math.floor(q * arr.length)))] ?? 0;
    const latLo = pick(lats, 0.05);
    const latHi = pick(lats, 0.95);
    const lonLo = pick(lons, 0.05);
    const lonHi = pick(lons, 0.95);
    const span = Math.max(lonHi - lonLo, (latHi - latLo) * 1.6, 0.02);
    const zoom = Math.min(12.5, Math.max(4.2, Math.log2(252 / (span * 1.35))));
    return {
      center: { lat: (latLo + latHi) / 2, lng: (lonLo + lonHi) / 2 },
      zoom,
    };
  }, [points]);

  if (unavailable) {
    return (
      <div className="flex h-full flex-col gap-2">
        <p role="status" className="rounded-2xl bg-[var(--surface)] px-4 py-2 text-sm font-bold ring-1 ring-[var(--border)]">
          地図を表示できなかったので、怪しい駅リストで代わりに見てね。
        </p>
        <div className="min-h-0 flex-1">
          <SuspectsList top={top} effective={effective} selected={selected} onSelect={onSelect} />
        </div>
      </div>
    );
  }

  return (
    <div className="relative h-full w-full overflow-hidden rounded-3xl shadow ring-1 ring-black/10">
      <MapViewer
        className="h-full w-full"
        baseStyle="grayscale"
        center={camera.center}
        zoom={camera.zoom}
        places={top.map(({ group }) => ({
          label: `${group.label}駅`,
          lat: group.lat,
          lng: group.lon,
        }))}
        overlays={overlays}
        marker={(_place, index, isSelected) =>
          `<div class="suspect-pin${isSelected ? " suspect-pin--on" : ""}">${index + 1}</div>`
        }
        tooltip={(feature) => {
          const name = (feature as { properties?: { name?: string } })?.properties?.name;
          return name ? `${name}駅` : "";
        }}
        selectedIndex={selected}
        onSelectPlace={onSelect}
        onUnavailable={() => setUnavailable(true)}
      />
      <div className="pointer-events-none absolute left-2 top-2 rounded-full bg-black/55 px-3 py-1 text-xs font-bold text-white">
        候補 約{effective.toLocaleString()}か所 ・ 濃いほど怪しい
      </div>
    </div>
  );
}
