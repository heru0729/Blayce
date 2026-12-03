"""Static validation for .github/workflows/ci.yml.

This does not execute GitHub-hosted runners. It checks the workflow graph,
permissions, timeouts, concurrency, sanitizer steps, and artifact wiring.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import yaml

EXPECTED_JOBS = {
    "windows-cpu",
    "windows-vulkan",
    "windows-asan",
    "linux-cpu",
    "linux-asan",
    "linux-fuzz-smoke",
}

failures: list[str] = []


def check(name: str, condition: bool, detail: str = "") -> None:
    if condition:
        print(f"PASS  {name}")
    else:
        suffix = f" ({detail})" if detail else ""
        print(f"FAIL  {name}{suffix}")
        failures.append(name)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("workflow", type=pathlib.Path)
    args = parser.parse_args()

    data = yaml.safe_load(args.workflow.read_text(encoding="utf-8"))
    if not isinstance(data, dict):
        print("FAIL  workflow is a YAML mapping")
        return 1

    triggers = data.get("on", data.get(True))
    if isinstance(triggers, str):
        triggers = {triggers: None}
    triggers = triggers or {}
    check("trigger push", "push" in triggers)
    check("trigger pull_request", "pull_request" in triggers)
    check("trigger workflow_dispatch", "workflow_dispatch" in triggers)
    check("no pull_request_target trigger", "pull_request_target" not in triggers)

    permissions = data.get("permissions") or {}
    check("top-level permissions are read-only",
          permissions == {"contents": "read"}, repr(permissions))
    concurrency = data.get("concurrency") or {}
    check("concurrency group is set", bool(concurrency.get("group")))
    check("concurrency cancels in progress",
          concurrency.get("cancel-in-progress") is True)

    jobs = data.get("jobs") or {}
    check("expected job set", set(jobs) == EXPECTED_JOBS,
          f"got {sorted(jobs)}")

    for name, job in jobs.items():
        check(f"{name}: runs-on is set", bool(job.get("runs-on")))
        timeout = job.get("timeout-minutes")
        check(f"{name}: timeout-minutes is positive",
              isinstance(timeout, int) and timeout > 0, repr(timeout))
        steps = job.get("steps") or []
        check(f"{name}: has steps", isinstance(steps, list) and len(steps) > 0)
        for need in job.get("needs", []) if isinstance(job.get("needs"), list) \
                else [job.get("needs")]:
            if need:
                check(f"{name}: need {need} exists", need in jobs)
        for index, step in enumerate(steps):
            if not isinstance(step, dict):
                check(f"{name}: step {index} is a mapping", False)
                continue
            if "uses" in step:
                uses = str(step["uses"])
                check(f"{name}: action {uses} is pinned to a tag",
                      "@" in uses and not uses.endswith("@"))
                check(f"{name}: no mutable action path", ".." not in uses)
            if "run" in step:
                check(f"{name}: step {index} run is non-empty",
                      bool(str(step["run"]).strip()))

    windows_asan = jobs.get("windows-asan", {})
    asan_steps = windows_asan.get("steps") or []
    asan_text = "\n".join(str(step) for step in asan_steps)
    check("windows-asan uses Clang64", "CLANG64" in asan_text)
    check("windows-asan installs compiler-rt",
          "mingw-w64-clang-x86_64-compiler-rt" in asan_text)
    check("windows-asan configures ASAN/UBSAN",
          "-fsanitize=address,undefined" in asan_text)
    check("windows-asan runs runtime tests", "nexus_runtime_tests" in asan_text)
    check("windows-asan runs Hub core tests", "nexus_hub_tests" in asan_text)
    check("windows-asan runs Hub UI tests", "nexus_hub_ui_tests" in asan_text)
    check("windows-asan runs CLI TUI tests",
          "nexus_cli_tui_tests" in asan_text)
    check("windows-asan sets ASAN_OPTIONS", "ASAN_OPTIONS" in asan_text)
    check("windows-asan sets UBSAN_OPTIONS", "UBSAN_OPTIONS" in asan_text)
    check("windows-asan uploads artifacts",
          any("upload-artifact" in str(step) for step in asan_steps))

    windows_cpu = jobs.get("windows-cpu", {})
    cpu_text = "\n".join(str(step) for step in
                         (windows_cpu.get("steps") or []))
    check("windows-cpu runs CLI TUI tests",
          "nexus_cli_tui_tests" in cpu_text)
    linux_cpu = jobs.get("linux-cpu", {})
    linux_text = "\n".join(str(step) for step in
                           (linux_cpu.get("steps") or []))
    check("linux-cpu runs CLI TUI tests",
          "nexus_cli_tui_tests" in linux_text)

    windows_vulkan = jobs.get("windows-vulkan", {})
    vulkan_text = "\n".join(str(step) for step in
                            (windows_vulkan.get("steps") or []))
    check("windows-vulkan builds installer", "build-installer.ps1" in vulkan_text)
    check("windows-vulkan builds SDK", "build-sdk.ps1" in vulkan_text)
    check("windows-vulkan verifies SDK", "verify-sdk.ps1" in vulkan_text)
    check("windows-vulkan uploads installer/SDK",
          "windows-vulkan-results" in vulkan_text)

    check("no secret interpolation in workflow", "secrets." not in
          args.workflow.read_text(encoding="utf-8"))
    check("no matrix defined (no matrix expansion to validate)",
          all("matrix" not in job for job in jobs.values()))

    if failures:
        print(f"\nWORKFLOW VALIDATION FAILED ({len(failures)})")
        return 1
    print("\nWORKFLOW VALIDATION PASSED")
    return 0


if __name__ == "__main__":
    sys.exit(main())
