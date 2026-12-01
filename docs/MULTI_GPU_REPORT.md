# Multi-GPU Report (Phase 15)

Date: 2026-12-02
Branch: `development` (based on RC.4 `7774b3f`)
Hardware: one AMD Radeon RX 9060 XT (8 GB class), AMD Ryzen 7 5700X.

## Status

**PARTIAL — detection and placement planning implemented; multi-device execution
not implemented or hardware-validated.**

## Implemented

- `VulkanDeviceInfo` now reports:
  - vendor ID, device ID, driver version, device type,
  - device-local heap total, heap count,
  - max storage-buffer range, max compute shared memory, max workgroup
    invocations, queue family count.
- `nexus gpu info` lists every enumerated Vulkan device (index, name, type,
  vendor/device ID, Vulkan version, VRAM, queue count, compute support).
- `nexus gpu plan --layers N --layer-mib M --kv-mib K --reserve-mib R`
  simulates pipeline, tensor, and hybrid placement.
- `engine::plan_pipeline_parallelism`, `plan_tensor_parallelism`, and
  `plan_hybrid` in `multi_gpu.h/.cpp`.
- Plans expose `execution_available` (always false) and
  `requires_inter_device_transfer` so a feasible byte plan cannot be mistaken
  for an implemented execution path.
- Overflow-safe proportional placement (`long double` target calculation and
  checked additions); zero-byte model guarded.
- Unit tests: `MultiGpuPlanTest` covers pipeline split, insufficient memory,
  tensor split, hybrid CPU fallback, CPU-only, GiB-scale values, zero-byte
  handling, source-device indexing, and deterministic descriptions.

## Validation distinction

| Item | Status |
|---|---|
| Multi-device enumeration code | Implemented, only one device present |
| >1 Vulkan device enumeration | Unit-tested with synthetic descriptors; **not hardware-validated** |
| Layer/pipeline planning | Implemented arithmetic + unit tests |
| Tensor planning | Byte-shard feasibility only |
| Hybrid planning | GPU + CPU byte fallback only |
| Multi-GPU inference execution | **Not implemented** |
| Cross-device KV placement / transfers | **Not implemented** |
| Multi-GPU benchmark | **Not measured** |

## CLI output on this machine

```text
Vulkan devices: 1
  [0] AMD Radeon RX 9060 XT | discrete | vendor=0x1002 device=0x7590 | Vulkan 1.4 | VRAM 7.95 GiB | queues 5 | compute yes
```

`gpu plan` is explicitly labeled a simulation. It is a placement calculator,
not a budget reservation and not an execution scheduler.

## Known gaps

- Three independent device selectors remain (Engine, GpuLlama, VulkanCompute).
- `GpuLlama` still creates one `VkDevice` and one queue; inference uses one GPU
  or a CPU/GPU hybrid.
- No device UUID/LUID mapping; the in-process GPU reservation ledger is not
  partitioned per physical device.
- The planner is first-fit heuristic and does not model head divisibility,
  replicated tensors, all-reduce buffers, PCIe/NVLink costs, or device loss.
- Integrated/virtual Vulkan devices are included as compute devices; only
  `device_type == "cpu"` is filtered.
- No NVIDIA/Intel/ARM/multi-GPU hardware validation was possible.

## Next steps

1. Unify device selection and pass a stable device ID/UUID through Engine and
   GpuLlama.
2. Partition the GPU reservation ledger by device UUID so multi-GPU engines
   cannot double-book one adapter.
3. Implement real multi-device execution only when at least two GPUs and a
   multi-device Vulkan test host are available.
4. Add device-loss and OOM recovery tests on synthetic and real devices.
