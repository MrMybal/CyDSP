---
id: playback
title: Clip stretching and variable speed
description: Stretch drums and textures, or play a sound at any speed.
section: Sound generation
kind: guide
order: 24
revision: 2
previous: sampling
next: granular
parent: sampling
---

## Which one {#which}

| Need | Use |
| --- | --- |
| A drum loop at another tempo, sharp attacks | `ClipStretch`, `beats` |
| A pad or a noise, up to very long stretches | `ClipStretch`, `texture` |
| A melody, a voice, a full mix | `TimeStretch`, in the optional `CyDSP::Stretch` |
| A turntable: speed that changes, stops, goes backwards | `VariableSpeedPlayer` |
| A note of a sampler | [SampleData](doc:sampling) |

## Stretch a clip {#stretch}

You describe the way through the source: which source frame each output frame plays, and its transposition. `StretchAnchors` makes it out of points; a function of yours can do it too. The source never goes back.

```cpp
#include <array>
#include <cydsp/CyDSP.h>
struct DrumClip {
    cydsp::StretchAnchors anchors;
    cydsp::ClipStretch<float> stretch;
    cydsp::Status prepare(const cydsp::ProcessSpec& input, std::size_t maximumOutput) {
        // Two bars of source at 100 BPM played at 120 BPM, at 48 kHz.
        const std::array<cydsp::StretchAnchor, 2> points{{{0, 0, 0}, {192000, 230400, 0}}};
        auto status = anchors.prepare(points);
        if (status != cydsp::Status::ok) return status;
        cydsp::ClipStretchConfig config;
        config.mode = cydsp::ClipStretchMode::beats;
        config.minimumSpeed = 0.5;
        config.maximumSpeed = 2;
        return stretch.prepare(input, maximumOutput, config);
    }
};
```

At 100 BPM, eight beats last 4.8 seconds. At 120 BPM the same beats last 4 seconds. The second anchor maps output frame 192000 to source frame 230400 at 48 kHz. Zero semitones keeps the original pitch.

1. Start or seek with `prime(history, anchors.timeline(), outputFirst)`. Begin the history at `floor(anchors.at(outputFirst).sourceFrame) - inputLatency()`. Supply at least `inputLatency()` frames, padding negative positions with silence. Size `input.maxBlockFrames` to fit that history.
2. For each output block, compute `end = stretch.nextOutputFrame() + output.frames()`. The exclusive source boundary is `stretch.inputNeeded(anchors.timeline(), end)`. Supply the missing frames from `stretch.nextInputFrame()` up to that boundary, padding beyond the clip with silence.
3. Call `stretch.process(input, output, anchors.timeline())` with separate buffers. On `would_block` both cursors stay in place. Keep the unconsumed input, add the missing frames and retry the same output block.

All channels are cut or turned together, so a surround image stays in place. The output does not depend on the block sizes. `texture` is not transparent, even at normal speed.

## Play at any speed {#speed}

`VariableSpeedPlayer` asks your `WindowReader` for the frames it needs, forwards or backwards, in any order. This function runs on the audio thread: it must not block or allocate, and it writes silence outside the sound.

```cpp
#include <cydsp/CyDSP.h>
// A decoded sound, kept alive by the host.
cydsp::Status readWindow(void* context, std::int64_t first,
                         cydsp::AudioBlock<float> into) noexcept {
    const auto& sound = *static_cast<const cydsp::AudioBlock<const float>*>(context);
    for (std::size_t ch = 0; ch < into.channels(); ++ch)
        for (std::size_t i = 0; i < into.frames(); ++i) {
            const auto at = first + std::int64_t(i);
            const bool inside = at >= 0 && at < std::int64_t(sound.frames());
            into.channel(ch)[i] = inside ? sound.channel(ch)[std::size_t(at)] : 0.f;
        }
    return cydsp::Status::ok;
}
```

Pass the reader and source sample rate to `setSource`, then call `process(speed, keepPitch, output)` for each block. Speed ramps across a block. At speed 1, starting on a whole frame with matching sample rates, the output copies the source exactly. Speed 0 gives silence. Jumps and loop boundaries crossfade over 3 ms by default. A loop must span at least 16 source frames.

If the reader fails, the player substitutes silence for the missing samples and returns the error after completing the block. Resume from `position()` and check the host cache outside the callback.

With `keepPitch` enabled, both ends of the speed ramp must be strictly above 0.3× and below 3×. If either endpoint falls outside this open interval, including reverse playback, the player selects direct reading for the block and pitch follows speed. Preserving pitch can shift an attack by up to 10 ms near 1× and 25 ms at 1.5×. See the [measurements](https://github.com/MrMybal/CyDSP/blob/main/docs/Measurements.md).

## Public API {#api}

- [cydsp/processors/ClipStretch.h](doc:api-processors-clipstretch)
- [cydsp/processors/VariableSpeedPlayer.h](doc:api-processors-variablespeedplayer)
