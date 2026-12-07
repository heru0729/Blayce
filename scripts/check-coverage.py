#!/usr/bin/env python3
"""Aggregate gcov files and enforce NEXUS coverage gates.

Run gcov in the coverage build directory first so that *.gcov files exist:

    find . -name '*.gcda' -print0 | xargs -0 gcov -b -c
    python3 ../scripts/check-coverage.py .

The gate covers repository sources only (third-party and system headers are
excluded). Test code is excluded from the total. Server and Hub are Windows-only
targets and are not part of the Linux gcov build.
"""

from __future__ import annotations

import argparse
import collections
import glob
import os
import sys
from pathlib import Path


def collect(build_directory: Path, root: Path):
    covered: dict[str, set[int]] = collections.defaultdict(set)
    executable: dict[str, set[int]] = collections.defaultdict(set)
    for gcov_path in glob.glob(str(build_directory / "*.gcov")):
        source = None
        with open(gcov_path, "r", encoding="utf-8", errors="replace") as handle:
            for raw in handle:
                if raw.startswith("        -:    0:Source:"):
                    source = raw.split("Source:", 1)[1].strip()
                    continue
                if source is None:
                    continue
                parts = raw.split(":", 2)
                if len(parts) != 3:
                    continue
                count = parts[0].strip()
                try:
                    line = int(parts[1].strip())
                except ValueError:
                    continue
                if line <= 0 or count == "-":
                    continue
                executable[source].add(line)
                if count not in ("#####", "=====", "%%%%%"):
                    covered[source].add(line)
    return covered, executable


def classify(source: str, root: Path) -> str | None:
    try:
        relative = Path(source).resolve().relative_to(root.resolve())
    except (ValueError, OSError):
        return None
    parts = relative.parts
    if "third_party" in parts:
        return None
    # Never count generated build trees as repository sources. CI's gcov run
    # includes CMake/compiler probes under build-ci-coverage; those are not
    # production code and were previously misclassified as "other"/headers.
    if parts[0] in {"out", "dist", "CMakeFiles"} or parts[0].startswith("build"):
        return None
    if parts[0] == "tests":
        return "tests"
    if source.endswith((".h", ".hpp")):
        return "headers"
    if parts[0] == "engine":
        return "engine"
    if parts[0] == "cli":
        return "cli"
    if parts[0] == "sdk":
        return "sdk"
    if parts[0] == "shared":
        return "shared"
    return "other"


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("build_directory", type=Path)
    parser.add_argument("--minimum-total", type=float, default=60.0)
    parser.add_argument("--minimum-engine", type=float, default=80.0)
    parser.add_argument("--minimum-shared", type=float, default=70.0)
    parser.add_argument("--details", action="store_true",
                        help="print the lowest-coverage files per group")
    args = parser.parse_args()

    root = Path(__file__).resolve().parent.parent
    covered, executable = collect(args.build_directory, root)
    groups: dict[str, list[int]] = collections.defaultdict(lambda: [0, 0])
    for source, lines in executable.items():
        group = classify(source, root)
        if group is None:
            continue
        groups[group][0] += len(covered.get(source, set()))
        groups[group][1] += len(lines)

    print("Coverage by group (repository sources):")
    for group in sorted(groups):
        hit, total = groups[group]
        percent = 100.0 * hit / total if total else 0.0
        print(f"  {group:8s} {hit:6d}/{total:<6d} {percent:6.2f}%")

    production = [group for group in groups if group != "tests"]
    hit = sum(groups[group][0] for group in production)
    total = sum(groups[group][1] for group in production)
    total_percent = 100.0 * hit / total if total else 0.0
    print(f"  TOTAL    {hit:6d}/{total:<6d} {total_percent:6.2f}%")

    if args.details:
        stats: list[tuple[str, str, int, int]] = []
        for source, lines in executable.items():
            group = classify(source, root)
            if group is None:
                continue
            covered_lines = len(covered.get(source, set()))
            stats.append((group, source, covered_lines, len(lines)))
        print("Lowest-coverage source files:")
        for group in sorted({entry[0] for entry in stats}):
            rows = [entry for entry in stats if entry[0] == group]
            rows.sort(key=lambda entry: (
                entry[2] / entry[3] if entry[3] else 0.0, -entry[3]))
            for _, source, covered_lines, lines in rows[:5]:
                percent = 100.0 * covered_lines / lines if lines else 0.0
                print(f"  {group:8s} {covered_lines:5d}/{lines:<5d} "
                      f"{percent:6.2f}% {source}")

    def percent(group: str) -> float:
        group_hit, group_total = groups.get(group, [0, 0])
        return 100.0 * group_hit / group_total if group_total else 0.0

    failures = []
    if total_percent < args.minimum_total:
        failures.append(
            f"total {total_percent:.2f}% < {args.minimum_total:.2f}%")
    if percent("engine") < args.minimum_engine:
        failures.append(
            f"engine {percent('engine'):.2f}% < "
            f"{args.minimum_engine:.2f}%")
    if percent("shared") < args.minimum_shared:
        failures.append(
            f"shared {percent('shared'):.2f}% < "
            f"{args.minimum_shared:.2f}%")

    if total == 0:
        print("FAIL: no repository coverage data found", file=sys.stderr)
        return 1
    if failures:
        for failure in failures:
            print(f"FAIL: {failure}", file=sys.stderr)
        return 1
    print("Coverage gate PASSED")
    return 0


if __name__ == "__main__":
    sys.exit(main())
