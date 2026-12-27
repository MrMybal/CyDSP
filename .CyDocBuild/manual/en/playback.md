---
id: playback
title: Clip stretching and variable speed
description: Stretch drums and textures, or play a sound at any speed.
section: Sound generation
kind: guide
order: 24
revision: 1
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

To start or to jump, call `prime` with the source frames that begin `inputLatency()` before the target. Then, for each block, give `process` the source frames up to `inputNeeded`. If they are not there yet, it returns `would_block` and nothing changes. Past the end of the source, give silence.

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

Give it with `setSource`, then call `process(speed, keepPitch, output)` for each block. The speed goes from one block's value to the next one's across the block. At speed 1 and at the rate of the source, the output is the source, sample for sample. `jump`, `setLoop` and any change of reading crossfade, 3 ms by default.

With `keepPitch`, the pitch is kept forwards between 0.3 and 3 times the speed; elsewhere it follows the speed, as on a turntable. An attack may then move by up to 10 ms at speeds near 1, and 25 ms at speed 1.5. Playing at another speed costs more than a four-point interpolation, because it filters what would alias: see the [measurements](https://github.com/MrMybal/CyDSP/blob/main/docs/Measurements.md).

## Public API {#api}

- [cydsp/processors/ClipStretch.h](doc:api-processors-clipstretch)
- [cydsp/processors/VariableSpeedPlayer.h](doc:api-processors-variablespeedplayer)
