---
id: troubleshooting
title: Troubleshooting
description: Diagnose shape, silence, latency, streaming and spatial issues.
section: Reference / Help and limits
kind: guide
order: 43
revision: 3
previous: graphs
next:
---

Start with the returned `Status`, then compare a small known input and output. Read errors through a host-owned snapshot; keep logging and file I/O outside the audio callback.

## Common symptoms {#symptoms}

| Symptom | Check and remedy | Expected result |
| --- | --- | --- |
| `not_prepared` | Prepare every member successfully; reprepare moved-from objects. | A valid block returns `ok`. |
| `channel_mismatch` / `block_too_large` | Match prepared channels and maximum frames, including sidechains; split oversized host blocks. | Every submitted view fits its prepared shape. |
| `partial_overlap` | Use exact supported in-place views or disjoint buffers; include sub-block offsets. | The same input shape is accepted without overlap errors. |
| Silence after a graph error | Capture the first failing node status in an owner snapshot; check callback-context lifetimes. Correct the failure before retrying. | Nodes return `ok` and external output resumes. |
| Clicks on changes | Use [gain ramps or supported transitions](doc:parameters#smoothing); keep both contexts alive through a fade. | The update completes without an abrupt discontinuity. |
| Dry/wet flanging | Align [fixed latency](doc:graphs#timing); examine frequency-dependent IIR phase separately. | Fixed sample offsets are compensated; any remaining phase coloration is understood. |
| Dropped resampled input | Retain the suffix after `inputConsumed`; publish only `outputProduced`. | Input accounting survives changes in output capacity. |
| `ClipStretch` returns `would_block` | Check the [source boundary](doc:playback#stretch) for the next output block. Keep all pending input and pad past the clip end with zeros. | The retry consumes the input once. |
| Pitch changes with `keepPitch` enabled | Check [both ends of the speed ramp](doc:playback#speed). | Pitch follows speed if either endpoint is at or below 0.3× or at or above 3×. |
| `SoundAnalyzer` reports zero BPM | Check the [tempo range and confidence](doc:analysis#whole-sound) after a successful analysis. | A sound without a steady beat can have a valid result with `bpm == 0`. |
| Missing convolution tail | Continue zero input or use the processor’s supported drain operation; do not reset first. | The expected tail finishes before reset. |
| Grain trigger rejected | Check pool capacity, event offset and source/position lifetime. Retry under the documented policy. | A valid trigger is accepted when capacity is available. |
| No early analysis result | Accumulate a complete window; check hop and readiness flags. | A result becomes ready after sufficient input. |
| LUFS returns `would_block` | Exact history is full. Size the session beforehand or deliberately end/reset the measurement. | Processing resumes with sufficient history capacity. |
| Moving HRTF request rejected | The previous direction fade may be active; coalesce/retry updates without waiting in the callback. | The latest direction is accepted after the transition. |
| Wrong 3D direction or speed | Convert [axes and units](doc:spatial#coordinates), quaternion order and radial velocities. | A known front/left/up position renders in its expected direction. |
| Different backend samples | Match reduction order, approximation, antialias policy and FFT block pattern. Compare with an appropriate tolerance. | Differences fit the selected numerical contract. |

## Investigate a minimal chain {#minimal}

Record version, target ABI, sample rate, channel layout, block pattern and exact settings. Reduce to one processor and a finite test signal; inspect returned Status before interpreting output. Match numerical contracts when comparing another implementation, including latency, detector topology and antialiasing. A faster algorithm with different behavior is a separate quality choice.

```steps
{"items":[{"title":"Isolate the failing stage","body":"Use the [stereo gain example](doc:quickstart#run) with a known finite input, then add one stage at a time.","result":"You know the first stage that changes the expected status or output."},{"title":"Check the contract","body":"Compare rate, channels, frame count, aliasing, latency and settings with the stage’s guide and [API reference](doc:api).","result":"The failure can be tied to an input/configuration error or reproduced with valid arguments."},{"title":"Keep a reproducible case","body":"Record the exact version, target ABI, backend, block pattern and parameters outside realtime processing. Include expected and actual results when reporting an issue.","result":"Another developer can repeat the same processing sequence."}]}
```

## Find help in this manual {#manual}

Press **Ctrl+K** to search prose, code or API names. Filter by guides or API if needed, and clear filters to widen results. Section matches open the relevant heading. Switch English/French on the same page; use the tree for topics and previous/next links for the selected reading path.

For offline reading, open `Documentation.html` and keep the entire `Documentation/` folder together. If navigation is blank or resources are missing, extract/copy the complete folder again with its `DocData/` directory.
