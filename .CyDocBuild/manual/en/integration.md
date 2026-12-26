---
id: integration
title: Integrate a DAW, plugin or game
description: Connect application-owned callbacks, controls and spatial scenes.
section: Start here
kind: guide
order: 39
revision: 3
previous: contracts
next: graphs
parent: overview
---

## Audio callback boundary {#callback}

Match ProcessSpec to the actual stream rate, channel count and largest processing block. If a host callback can exceed that maximum, split it into bounded sub-blocks and preserve event offsets. Keep planar pointer tables alive for every call. Convert interleaved input/output through prepared application buffers when necessary.

Own device/MIDI/file/plugin-format services in the consuming engine. A CyDSP processor does not register a plugin, open an audio device or create a window. CyAudioCore is a consumer of the library; direct application use follows the same public contracts.

## Practical chains {#recipes}

| Use case | Construction and responsibility |
| --- | --- |
| DAW insert | Prepared filter → dynamics → output gain; declare look-ahead and FIR latency to the host. |
| Convolution reverb | Decode/rate-match IR off-thread → prepare MatrixConvolver → send/mix → drain tail. |
| Instrument | Schedule notes → own voice allocation → oscillators/samples → envelope/filter → headroom/limiting. |
| Game emitter | Convert pose/units → propagation/material paths → independent source renderer → binaural/HOA → room return. |
| Meter display | Process analysis → copy owner snapshot → publish to UI through an application queue. |

## Reconfiguration {#reconfigure}

Prepare replacement processors and immutable assets away from audio. Publish an ownership-safe command or stage a supported transition; never swap/destroy live contexts from an unrelated thread. On sample-rate/layout changes, stop or transition under an explicit policy and reprepare every affected component. Avoid double distance loss, double Doppler and uncompensated dry/wet latency.

## Optional timing traces {#tracing}

CyDSP 0.4.7 and later can instrument Gain, Biquad, RealFft and TimeStretch with [CyInsightLib 0.1.1](https://github.com/MrMybal/CyInsightLib/tree/v0.1.1). Install a compatible common runtime, configure `CYDSP_ENABLE_INSIGHT=ON` and provide its install prefix through `CMAKE_PREFIX_PATH`. The default remains OFF and needs no tracing package. Instrumented DLLs/plugins must share one runtime.

The application owns the session. Start/stop it, collect snapshots and write files outside the audio callback. Prepare dynamic sites and logical tracks outside processing too. Rebuild runtime and consumers with matching headers. Use `python scripts/validate_cyinsight.py` explicitly for native validation; `--source-dir` accepts a local development folder. See the [complete integration procedure](https://github.com/MrMybal/CyDSP/blob/main/docs/CyInsightIntegration.md).
