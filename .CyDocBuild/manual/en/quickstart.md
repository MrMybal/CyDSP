---
id: quickstart
title: Your first processing chain
description: Prepare a stereo gain and process borrowed blocks.
section: Start here
kind: guide
order: 2
revision: 2
previous: installation
next: contracts
parent: overview
---

**Goal:** apply a constant gain of 0.5 to two planar channels, in place. **Prerequisites:** [link CyDSP](doc:installation#link), use a C++20 target and supply audio storage owned by your application. This processor wrapper does not open an audio device.

## Prepare once, process blocks {#chain}

This complete example owns a stereo gain. Call `prepare` outside the callback. Both supplied channels must contain at least `frames` samples; `frames` must not exceed 512.

```cpp
#include <cydsp/CyDSP.h>
struct StereoGain {
    cydsp::Gain<float> gain;
    cydsp::Status prepare() noexcept {
        auto status = gain.prepare({48000.0, 512, 2});
        if (status != cydsp::Status::ok) return status;
        return gain.setGain(0.5f);
    }
    cydsp::Status process(float* left, float* right, std::size_t frames) noexcept {
        float* channels[] = {left, right};
        cydsp::AudioBlock<float> block{channels, 2, frames};
        return gain.process(block, block);
    }
};
```

A gain of 0.5 halves amplitude, about −6.02 dB. There is no automatic output limiter. `setGain(target, rampFrames)` changes gain smoothly; 480 frames last 10 ms at 48 kHz.

## Run the example {#run}

```steps
{"items":[{"title":"Prepare the gain","body":"Create `StereoGain` and call its `prepare()` once outside the audio callback. Continue only if it returns `Status::ok`. The example fixes the rate at 48 kHz, the maximum block at 512 frames and the layout at two channels.","result":"The processor is ready with a constant gain of 0.5.","troubleshooting":"For a different stream, change the `ProcessSpec` values before preparation; do not pass larger blocks or another channel count."},{"title":"Process a known block","body":"Outside the audio callback, fill two writable 64-frame arrays with 0.25f. Pass them to `process(left, right, 64)` and inspect its returned status. Keep the processor and arrays alive.","result":"With `Status::ok`, every output sample is 0.125f in the same arrays. This confirms both the gain and in-place routing.","troubleshooting":"If the status is not `ok`, use the [error table](doc:contracts#status) before inspecting samples. If the output is silent, confirm the input and host routing."},{"title":"Connect your callback","body":"Keep the prepared instance on one audio owner. Supply two valid planar channels for each block of at most 512 frames. Reuse the prepared state on successive calls.","result":"Each callback block receives the same gain without allocating processor storage.","troubleshooting":"Convert interleaved buffers before calling this planar API; [buffer rules](doc:buffers) explain views and pointer-table lifetimes."}]}
```

## Compose processors {#compose}

Prepare the next filter/effect with the same `ProcessSpec`, then process the preceding stage's output. Check every `Status`. Preparing several objects is not a transaction for the whole chain: publish a new chain only after all its members form a coherent prepared state.

For separate output, allocate an `AudioBuffer` before the callback. For parallel branches, use [graphs](doc:graphs) or explicitly align [latency](doc:contracts#timing).

```diagram
{"type":"sequence","title":"Preparation and repeated processing","description":"Prepare before processing. The audio owner then reuses the same instance and checks each returned status.","actors":[{"id":"host","label":"Host setup"},{"id":"gain","label":"StereoGain"},{"id":"audio","label":"Audio owner"}],"messages":[{"from":"host","to":"gain","label":"prepare()"},{"from":"gain","to":"host","label":"Status::ok","reply":true},{"from":"audio","to":"gain","label":"process(left, right, frames)"},{"from":"gain","to":"audio","label":"Status + processed block","reply":true}]}
```
