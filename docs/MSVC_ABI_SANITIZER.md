# MSVC-ABI ASAN/UBSAN Investigation

Date: 2026-12-03
Status: **BLOCKED** (separate from the passing Clang64 MinGW-w64 sanitizer run).

## Findings

| Item | Result |
|---|---|
| `clang-cl --version` | Clang 21.1.8, target `x86_64-pc-windows-msvc` |
| Compile-only `/c /fsanitize=address` | PASS |
| Visual Studio Build Tools | NOT INSTALLED (`VC/Tools/MSVC` absent) |
| Windows SDK | NOT INSTALLED (`Windows Kits/10/Include` absent) |
| MSVC CRT (`libcmt.lib`, `oldnames.lib`) | ABSENT |
| MSVC ASAN runtime | ABSENT from the MinGW LLVM resource directory |
| MSVC UBSAN runtime | Not available for this ABI in the installed toolchain |

The link step fails with:

```text
lld-link: error: could not open
  C:/msys64/mingw64/lib/clang/21/lib/x86_64-pc-windows-msvc/clang_rt.asan_dynamic.lib
lld-link: error: could not open
  C:/msys64/mingw64/lib/clang/21/lib/x86_64-pc-windows-msvc/clang_rt.asan_static_runtime_thunk.lib
lld-link: error: could not open 'libcmt.lib'
lld-link: error: could not open 'oldnames.lib'
```

The installed MSYS2 LLVM resource directory contains MinGW import libraries
(`libclang_rt.asan_dynamic-x86_64.dll.a`) and UBSAN standalone archives, but not
the MSVC `.lib` runtime set.

## What would be required

- MSVC Build Tools / Visual Studio C++ workload and a Windows SDK, **or**
- an MSVC-targeting LLVM/Clang Windows package with the MSVC ASAN runtime
  libraries plus an MSVC CRT/SDK sysroot (for example via `xwin`).

That would add a large second toolchain and requires installation decisions that
were not made in this environment. The existing Clang64 ASAN/UBSAN run covers
Win32, Winsock, Hub, Server/API, and Vulkan under the MinGW-w64 ABI, but it is
**not** an MSVC-ABI result.
