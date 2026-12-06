param(
    [string]$Glslc = "glslc"
)

$ErrorActionPreference = "Stop"
$shaderDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = Resolve-Path (Join-Path $shaderDir "..\..")
$headerPath = Join-Path $repoRoot "engine\src\vulkan\shaders_spv.h"
$names = @("matmul", "gemv", "gemv_quant", "rmsnorm", "rmsnorm_batch", "rope", "rope_batch", "rope_neox", "rope_neox_batch", "attention", "attention_flash", "attention_flash_paged", "attention_flash_batch", "attention_flash_batch_paged", "add", "add_bias", "silu_mul", "sampling")

foreach ($name in $names) {
    $source = Join-Path $shaderDir "$name.comp"
    $output = Join-Path $shaderDir "$name.spv"
    & $Glslc -fshader-stage=compute --target-env=vulkan1.0 $source -o $output
    if ($LASTEXITCODE -ne 0) {
        throw "glslc failed for $name.comp"
    }
}

$builder = New-Object System.Text.StringBuilder
[void]$builder.AppendLine("// Generated from engine/shaders/*.comp via glslc. Do not edit by hand.")
[void]$builder.AppendLine("// Regenerate with engine/shaders/build_shaders.ps1.")
[void]$builder.AppendLine("#pragma once")
[void]$builder.AppendLine("")
[void]$builder.AppendLine("#include <cstddef>")
[void]$builder.AppendLine("#include <cstdint>")
[void]$builder.AppendLine("")
[void]$builder.AppendLine("namespace nexus::runtime::shaders {")

foreach ($name in $names) {
    $bytes = [IO.File]::ReadAllBytes((Join-Path $shaderDir "$name.spv"))
    $camel = (Get-Culture).TextInfo.ToTitleCase($name.Replace("_", " ")).Replace(" ", "")
    [void]$builder.AppendLine("")
    [void]$builder.AppendLine("inline constexpr std::uint32_t k${camel}Spv[] = {")
    for ($i = 0; $i -lt $bytes.Length; $i += 4) {
        [void]$builder.AppendLine(("    0x{0:X8}U," -f [BitConverter]::ToUInt32($bytes, $i)))
    }
    [void]$builder.AppendLine("};")
    [void]$builder.AppendLine("inline constexpr std::size_t k${camel}SpvWordCount = sizeof(k${camel}Spv) / sizeof(k${camel}Spv[0]);")
}

[void]$builder.AppendLine("")
[void]$builder.AppendLine("} // namespace nexus::runtime::shaders")
[IO.File]::WriteAllText($headerPath, $builder.ToString(), (New-Object System.Text.UTF8Encoding($false)))
Write-Host "Wrote $headerPath"
