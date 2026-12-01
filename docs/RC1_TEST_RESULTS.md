# NEXUS RC.1 Test Results

Date: 2026-12-01
Commands:

```powershell
$env:NEXUS_TEST_MODEL = "D:\NEXUS\.cache\models\stories260K.gguf"
$env:NEXUS_TEST_QUANT_DIR = "D:\NEXUS\.cache\models\quant"
$env:NEXUS_TEST_TINYLLAMA_DIR = "D:\NEXUS\.cache\models\tinyllama"

ctest --test-dir build-rc1-vulkan --output-on-failure
ctest --test-dir build-rc1-cpu --output-on-failure
ctest --test-dir build-rc2-vulkan --output-on-failure
ctest --test-dir build-rc2-cpu --output-on-failure
```

## Summary

| Build | Tests | Passed | Failed | Skipped |
|---|---|---|---|---|
| RC.1 Vulkan | 159 | 159 | 0 | 0 |
| RC.1 CPU-only | 159 | 151 | 0 | 8 |
| RC.2 Vulkan | 159 | 159 | 0 | 0 |
| RC.2 CPU-only | 159 | 151 | 0 | 8 |

## Suite breakdown (Vulkan RC.2)

| Suite | Tests | Suite | Tests |
|---|---|---|---|
| AttentionTest | 4 | BackendRegistryTest | 1 |
| BenchmarkTest | 2 | BF16Test | 1 |
| ChatTemplateTest | 3 | CpuBackendTest | 1 |
| CpuInfoTest | 1 | CpuOpsTest | 13 |
| DequantizeTest | 1 | DTypeTest | 3 |
| EngineIntegrationTest | 1 | EngineTest | 10 |
| ErrorTest | 3 | FP16Test | 3 |
| GgufModelTest | 5 | GgufParserTest | 14 |
| HubModelStoreTest | 2 | HubSettingsTest | 2 |
| KVCacheTest | 5 | LlamaLayerTest | 1 |
| LoggerTest | 1 | MemoryPoolTest | 5 |
| QuantInvalidTest | 3 | QuantizedInferenceTest | 1 |
| QuantMatmulTest | 2 | QuantTest | 12 |
| ReferenceLogitsTest | 1 | RegistryTest | 2 |
| RopeTest | 5 | SamplingTest | 11 |
| ShapeTest | 5 | SystemInfoTest | 2 |
| TensorTest | 7 | ThreadPoolTest | 6 |
| TinyLlamaGpuTest | 4 | TinyLlamaQuantizedTest | 1 |
| TokenizerTest | 10 | VersionTest | 1 |
| VulkanComputeTest | 3 | VulkanTest | 1 |

Total: 159.

## CPU-only skipped tests

All eight skips report `Vulkan device unavailable` because the Runtime was built
with `-DNEXUS_ENABLE_VULKAN=OFF`:

1. VulkanTest.EnumeratesDeviceWithoutClaimingGpuInference
2. VulkanComputeTest.ReportsDeviceAndMemoryHonestly
3. VulkanComputeTest.GpuMatmulMatchesCpuAndReusesBuffers
4. VulkanComputeTest.RejectsInvalidArguments
5. TinyLlamaGpuTest.FullGpuMatchesReferenceCompletion
6. TinyLlamaGpuTest.HybridGpuMatchesReferenceCompletion
7. TinyLlamaGpuTest.QuantizedFormatsUseDirectGpuStorage
8. TinyLlamaGpuTest.AutomaticBackendUsesVulkanWhenAvailable

No tests were deleted or disabled.

## Additional manual verification

- Clean build: no warnings or errors in Vulkan/CPU-only RC.1 or RC.2.
- GPU selftest: PASS.
- GPU matmul benchmark: 325.94 GFLOP/s at 512³, 5 runs.
- CPU/Vulkan parity: TinyLlama Q4_K_M and Mistral 7B Q4_K_M exact 32-token
  matches.
- Quantization matrix: Q4_0/Q4_1/Q5_0/Q5_1/Q8_0/Q4_K/Q5_K/Q6_K all matched.
- Hub settings save, model list/delete, conversation save/restore, download
  pause/resume+SHA-256.
- Installer fresh/upgrade/uninstall; user model and chat markers preserved.
- 512-token Mistral and 1024-token TinyLlama GPU generation completed.

Full logs are kept in the verification workspace under
`C:\Users\user\AppData\Local\Temp\opencode\rc1\` during this session.
