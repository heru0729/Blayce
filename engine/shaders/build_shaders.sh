#!/bin/sh
# Linux/macOS equivalent of build_shaders.ps1: regenerate every .spv from
# the .comp sources with glslc and rewrite engine/src/vulkan/shaders_spv.h.
# Usage: build_shaders.sh [path-to-glslc]
set -eu

glslc=${1:-glslc}
shader_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_root=$(CDPATH= cd -- "$shader_dir/../.." && pwd)
header_path="$repo_root/engine/src/vulkan/shaders_spv.h"
names="matmul gemv gemv_quant rmsnorm rmsnorm_batch rope rope_batch rope_neox rope_neox_batch attention attention_flash attention_flash_paged attention_flash_batch attention_flash_batch_paged add add_bias silu_mul sampling"

for name in $names; do
    "$glslc" -fshader-stage=compute --target-env=vulkan1.0 \
        "$shader_dir/$name.comp" -o "$shader_dir/$name.spv"
done

python3 - "$shader_dir" "$header_path" $names <<'PY'
import struct
import sys

shader_dir, header_path, names = sys.argv[1], sys.argv[2], sys.argv[3:]
lines = [
    "// Generated from engine/shaders/*.comp via glslc. Do not edit by hand.",
    "// Regenerate with engine/shaders/build_shaders.ps1.",
    "#pragma once",
    "",
    "#include <cstddef>",
    "#include <cstdint>",
    "",
    "namespace nexus::runtime::shaders {",
]
for name in names:
    with open(f"{shader_dir}/{name}.spv", "rb") as handle:
        data = handle.read()
    assert len(data) % 4 == 0, name
    camel = "".join(part.capitalize() for part in name.split("_"))
    lines.append("")
    lines.append(f"inline constexpr std::uint32_t k{camel}Spv[] = {{")
    for (word,) in struct.iter_unpack("<I", data):
        lines.append(f"    0x{word:08X}U,")
    lines.append("};")
    lines.append(
        f"inline constexpr std::size_t k{camel}SpvWordCount = "
        f"sizeof(k{camel}Spv) / sizeof(k{camel}Spv[0]);"
    )
lines.append("")
lines.append("} // namespace nexus::runtime::shaders")
with open(header_path, "w", encoding="utf-8", newline="\n") as handle:
    handle.write("\n".join(lines) + "\n")
print(f"Wrote {header_path}")
PY
