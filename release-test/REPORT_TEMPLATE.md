# NEXUS Friend Acceptance Test Report

## Tester and machine

- Tester name:
- Date:
- Windows edition and version:
- Windows build (`winver`):
- CPU:
- GPU:
- Vulkan available (`nexus doctor`):
- RAM:
- PowerShell version (`$PSVersionTable.PSVersion`):
- NEXUS version (`nexus --version`):
- Install path:
- Test model file name and source:
- Test model approximate size:

## Package integrity

- Expected SHA-256 from `checksums.txt`:
- Actual SHA-256:
- Match: PASS / FAIL

## Results

Mark each item PASS / FAIL / SKIP. Add notes and error text.

| # | Test | Result | Notes |
|---|---|---|---|
| 1 | Local ZIP install | | |
| 2 | `nexus --version` | | |
| 3 | `nexus --help` | | |
| 4 | `nexus status` / `nexus doctor` | | |
| 5 | CLI starts | | |
| 6 | CLI English conversation | | |
| 7 | CLI Japanese input | | |
| 8 | Japanese streaming output readable | | |
| 9 | `Ctrl+C` cancels generation | | |
| 10 | Model import and discovery | | |
| 11 | CPU inference | | |
| 12 | Vulkan inference (or SKIP) | | |
| 13 | Benchmark runs | | |
| 14 | API health/models (or SKIP) | | |
| 15 | Same-version update | | |
| 16 | Uninstall | | |
| 17 | User data preserved | | |
| 18 | Reinstall | | |
| 19 | User data still preserved | | |
| 20 | No GUI binary installed | | |

## Commands and outputs

Paste exact commands and key output below.

### Version / doctor

```text

```

### Install

```text

```

### CLI / inference

```text

```

### Update

```text

```

### Uninstall

```text

```

## Errors

For each failure:
- test number
- exact command
- expected result
- actual result
- error text
- screenshot or log path

## Logs

- `%TEMP%\nexus-tui.log` attached: yes / no
- PowerShell transcript attached: yes / no
- Other:

## Overall result

- PASS count:
- FAIL count:
- SKIP count:
- Overall: PASS / FAIL / BLOCKED

## Comments

```text

```
