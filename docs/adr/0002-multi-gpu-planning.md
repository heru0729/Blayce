# ADR 0002 — Multi-GPU Planning vs Execution

Status: Accepted (development branch)

## Context

Only one AMD GPU is available. Phase 15 requires multi-GPU architecture but the
project must not claim hardware validation it cannot perform.

## Decision

- Implement real multi-device enumeration and metadata.
- Implement pure placement arithmetic for pipeline, tensor, and hybrid plans,
  with unit tests using synthetic device descriptors.
- Mark every plan `execution_available=false`.
- Keep actual inference on one GPU (or CPU/GPU hybrid).
- Expose `nexus gpu plan` explicitly as a simulation.

## Consequences

- Planning can be reviewed and tested without hardware.
- No multi-device inference, cross-device transfer, or multi-GPU benchmark is
  claimed.
- A future executor can consume the plan after device selection and transfer
  work is implemented.
