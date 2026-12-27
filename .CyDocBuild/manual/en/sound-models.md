---
id: sound-models
title: Recorded notes as sound models
description: Play an instrument from tables of partials and noise.
section: Sound generation
kind: guide
order: 28
revision: 1
previous: physical
next: neural-networks
parent: synthesis
---

## What a model holds {#model}

A `SoundModel` describes recorded notes by their parts instead of their samples: the level of each partial over time, the noise by bands, the pitch curve, and the first moments of the recording. Each note is a `SoundModelZone`. You can then change the pitch, the brightness, the duration or the noise separately.

CyDSP plays models. It neither makes them out of recordings nor reads their files: that belongs to your application or to a library above CyDSP.

`SoundModel::create` checks every table once. False data returns `invalid_argument`. The model never changes afterwards, and any number of voices on any threads can share it.

```cpp
#include <cmath>
#include <cydsp/CyDSP.h>
#include <memory>
#include <vector>
// A plain decaying note: ten partials, two seconds, one row each 10 ms.
cydsp::Status makeModel(std::shared_ptr<const cydsp::SoundModel>& model) {
    cydsp::SoundModelZone zone;
    zone.rootNote = 57;
    zone.f0 = 220;
    zone.frames = 200;
    zone.harmonicCount = 10;
    for (int row = 0; row < zone.frames; ++row)
        for (int k = 1; k <= zone.harmonicCount; ++k)
            zone.harmonics.push_back(float(0.2 / k * std::exp(-0.02 * k * row)));
    return cydsp::SoundModel::create({zone}, model);
}
```

## Play it {#voice}

One `SoundModelVoice` plays one note. Prepare as many voices as your polyphony, each with its own `seed` so that their noises differ. The voice borrows the model: keep it alive until the note ends.

- `start(model, settings, note, velocity)` blends the zones around that note and velocity.
- `release()` ends a looped or held note, over `releaseSeconds` or as recorded.
- `setSettings` and `setPitchRatio` act while the note plays, without a click. They are read every 32 frames, whatever the blocks.
- `setPartialLimit` lightens the load at any time: partials are most of the cost.
- `render` writes one or two channels. `active()` tells when the note has ended.

A zone may describe a plucked string instead of partials: a loop with its losses, its stiffness and its body. The [compiled example](https://github.com/MrMybal/CyDSP/blob/main/examples/InstrumentModels.cpp) is a complete 16-voice instrument.

## Public API {#api}

- [cydsp/synthesis/SoundModel.h](doc:api-synthesis-soundmodel)
