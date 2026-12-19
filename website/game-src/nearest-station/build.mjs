// Builds the BLAYCE-hosted nearest-station game bundle.
//
// src/ is a verbatim copy of the Muse space version
// (zui-ji-yi-dang-tegemu client/src): App, engine, questions, landmarks,
// station data, components, theme and artwork are unchanged. Only the
// outer shell differs:
//   - src/api.ts        play history in localStorage (was server actions)
//   - src/main.tsx      mounts into the BLAYCE page (was the space root)
//   - shims/client.tsx  OneScreen as a framed area (was full-viewport)
//   - shims/map.tsx     MapViewer on OpenStreetMap tiles (was the SDK map)
//
// Run with Bun:  bun install && bun build.mjs
// Output goes to ../../assets/game/ and is committed, like the other
// site assets; the site build (../../build.mjs) just copies it.

import path from "node:path";
import { fileURLToPath } from "node:url";
import tailwind from "bun-plugin-tailwind";

const here = path.dirname(fileURLToPath(import.meta.url));
const outdir = path.join(here, "..", "..", "assets", "game");

const shimPlugin = {
  name: "space-sdk-shims",
  setup(build) {
    build.onResolve({ filter: /^@hatch\/space-sdk\/client$/ }, () => ({
      path: path.join(here, "shims", "client.tsx"),
    }));
    build.onResolve({ filter: /^@hatch\/space-sdk\/map$/ }, () => ({
      path: path.join(here, "shims", "map.tsx"),
    }));
  },
};

const result = await Bun.build({
  entrypoints: [path.join(here, "src", "main.tsx")],
  outdir,
  naming: {
    entry: "nearest-station.[ext]",
    asset: "[name].[ext]",
  },
  minify: true,
  target: "browser",
  publicPath: "/assets/game/",
  define: { "process.env.NODE_ENV": '"production"' },
  plugins: [shimPlugin, tailwind],
});

if (!result.success) {
  for (const log of result.logs) console.error(log);
  process.exit(1);
}
for (const out of result.outputs) {
  console.log(out.path, out.size);
}
