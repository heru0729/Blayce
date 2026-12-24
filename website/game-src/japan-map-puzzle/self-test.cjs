"use strict";
/* Node self-test: data sanity + snap/rank logic. Run: node self-test.cjs */
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

const assets = path.join(__dirname, "..", "..", "assets", "game");
const dataSrc = fs.readFileSync(path.join(assets, "japan-map-data.js"), "utf8");
const sandbox = {};
vm.runInNewContext(dataSrc + "\nthis.PREF_MAP = PREF_MAP;", sandbox);
const prefs = sandbox.PREF_MAP;
const game = require(path.join(assets, "japan-map-puzzle.js"));

let failures = 0;
const check = (cond, msg) => {
  if (!cond) { failures++; console.error("FAIL:", msg); }
};

check(prefs.length === 47, `47 prefectures (got ${prefs.length})`);
check(new Set(prefs.map((p) => p.code)).size === 47, "unique codes");
check(new Set(prefs.map((p) => p.name)).size === 47, "unique names");
const regionCounts = {};
for (const p of prefs) {
  regionCounts[p.region] = (regionCounts[p.region] || 0) + 1;
  check(p.pts.length >= 10, `${p.name} has enough points`);
  const b = game.jmBBox(p.pts);
  check(p.c[0] >= b.minX && p.c[0] <= b.maxX && p.c[1] >= b.minY && p.c[1] <= b.maxY,
    `${p.name} centroid inside bbox`);
}
check(regionCounts["hokkaido-tohoku"] === 7, "hokkaido-tohoku 7");
check(regionCounts["kanto"] === 7, "kanto 7");
check(regionCounts["chubu"] === 9, "chubu 9");
check(regionCounts["kinki"] === 7, "kinki 7");
check(regionCounts["chugoku-shikoku"] === 9, "chugoku-shikoku 9");
check(regionCounts["kyushu-okinawa"] === 8, "kyushu-okinawa 8");

// Map extent sanity: Hokkaido north of Okinawa, Tokyo east of Osaka.
const byName = Object.fromEntries(prefs.map((p) => [p.name, p]));
check(byName["北海道"].c[1] < byName["沖縄県"].c[1], "Hokkaido north of Okinawa (y down)");
check(byName["東京都"].c[0] > byName["大阪府"].c[0], "Tokyo east of Osaka");

// Snap logic: tight radius only (was min 34 / max 72, now min 14 / max 28).
check(game.jmShouldSnap(0, 20), "exact drop snaps");
check(game.jmShouldSnap(14, 20), "small piece snaps within min threshold");
check(!game.jmShouldSnap(15, 20), "small piece misses beyond min threshold");
check(!game.jmShouldSnap(34, 20), "old min radius no longer snaps");
check(game.jmSnapThresholdPx(80) === 20, "mid piece threshold scales at 0.25x diag");
check(game.jmSnapThresholdPx(1000) === 28, "threshold capped at 28");
check(!game.jmShouldSnap(29, 1000), "big piece misses beyond cap");
check(!game.jmShouldSnap(100, 1000), "far drop misses even for big piece");

// Rank + time format.
check(game.jmRank(60, 0, 0, 47) === "S", "fast all-47 is S");
check(game.jmRank(600, 20, 0, 47) === "C", "slow all-47 is C");
check(game.jmFormatTime(83.24) === "1:23.2", "time format");

if (failures) {
  console.error(`self-test FAILED (${failures})`);
  process.exit(1);
}
console.log("self-test PASSED (47 prefs, regions, snap, rank)");
