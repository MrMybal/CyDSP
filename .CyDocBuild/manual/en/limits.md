---
id: limits
title: Platforms, capacities and model limits
description: Separate algorithm availability from target and model assumptions.
section: Reference / Help and limits
kind: guide
order: 44
revision: 7
previous:
next: licensing
---

## Targets {#platforms}

| Target | Current scope |
| --- | --- |
| Windows x64 | MSVC/clang-cl runtime coverage; supported compiled SSE2/AVX2/AVX-512 paths depend on CPU/OS. |
| Android ARM64 | The current code compiles and links. Quest 3 execution with NEON covers an earlier revision. Quest 3 has no SVE. |
| Windows ARM64 | Static compilation coverage; device execution remains to validate. |
| Linux x64 | Ubuntu 24.04 VirtualBox runtime coverage with GCC 13 and Clang 18/libc++; SSE2/AVX2 and scalar, including address/undefined-behavior sanitizers. |
| Linux ARM64 / SVE | QEMU user-mode execution inside the x64 VM, NEON and SVE at 128, 384 and 2048 bits. Native Linux ARM64/SVE hardware remains to validate. |
| macOS | Source target; execution remains to validate for this version. |
| Windows x86 | MSVC runtime coverage with an SSE2 baseline. |
| ARM32 | Compatibility path. Double-precision kernels can fall back to scalar. Execution remains to be checked for this revision. |

The Linux results above predate version 0.6.0, except for the tests of graphs, channel layouts and of the processors added in 0.7.0, which also ran on Linux x64. Build for the target ABI and measure performance with your content, backend, quality settings and block sizes.

## Prepared capacities {#capacities}

| Area | Important boundary |
| --- | --- |
| General expanded processors | Typically 8–768 kHz, 1–64 channels, up to 65536 maximum block frames; individual APIs may be smaller. |
| SourceBatch | 1024 sources, 64 outputs and explicit prepared storage/bank budgets. |
| Granulator | Up to 4096 slots; no implicit voice stealing. |
| Spatial paths / rooms | 64 paths and 10 s prepared path delay; up to 32 room responses. |
| Ambisonics | Orders 0–7, 1–64 ACN/SN3D channels. |
| HRTF | Default 2048 directions/32768 input frames/2048 output taps; explicit reference caps 100000/65536/65536. See [SOFA](doc:sofa). |
| [Graphs](doc:graphs#topology) | `MultiBusGraph` and `LiveGraph` default to 256 nodes, 4096 connections and 32 buses per layout. Set `GraphLimits` at preparation. Each bus supports up to 64 channels. |

## Interpret models correctly {#models}

The optional [SADIE II selection](doc:sofa#bundled) carries its own Apache-2.0 data license. Listener suitability and rights for other banks remain application concerns. Analytic binaural, thin-screen diffraction, room transfer, contact physics and musical estimates are reduced/heuristic models. True peak/loudness are not presented as certified broadcast products. Echo cancellation is linear and needs aligned clocks/reference. Choose limits from each header's configuration and assess realistic content rather than extrapolating from a single synthetic signal.
