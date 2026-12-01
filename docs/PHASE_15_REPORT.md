# Phase 15 Report — Multi-GPU and Heterogeneous GPUs

Date: 2026-12-01
Status: NOT IMPLEMENTED / NOT VALIDATED.

> Post-RC.4 update: device enumeration, placement planning, `gpu plan`, and
> unit tests were added. Multi-device execution remains unimplemented.

> Post-RC.4 development adds multi-device enumeration and placement **planning**
> under `docs/MULTI_GPU_REPORT.md`; actual multi-GPU execution remains not
> implemented and not validated.

## Environment

The validation machine has exactly one Vulkan device:

```text
GPU0: AMD Radeon RX 9060 XT, Vulkan 1.4.359, 7.95 GiB device-local
```

There is no NVIDIA GPU, Intel GPU, second AMD GPU, or heterogeneous GPU set.
CUDA, HIP/ROCm and Intel Level Zero toolchains are also absent.

## What exists

- Vulkan physical-device enumeration reports every device the driver exposes.
- The scheduler currently selects one preferred compute device.
- Hybrid CPU/GPU layer placement works on the single GPU (Phase 4).
- `nexus backend list` reports device counts and honest availability.

## What is not implemented

- Layer splitting across multiple Vulkan devices.
- Tensor parallelism, pipeline parallelism, cross-GPU transfer/synchronization.
- Heterogeneous AMD/NVIDIA/Intel execution.
- Multi-GPU failure recovery.
- Multi-GPU benchmark evidence.

No multi-GPU result is claimed. Implementing untested device sharing without
hardware would violate the project's validation rules. This phase remains open
for a machine with at least two validated GPUs.
