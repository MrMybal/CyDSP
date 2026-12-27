---
id: delay
title: Delay, history and interpolation
description: Read fractional history and choose delay transitions.
section: Audio processing / Time and frequency
kind: guide
order: 14
revision: 2
previous:
next: effects
---

## Shared history {#history}

CircularHistory writes each source sample once and supports independent reads. Age zero means the latest written sample; unavailable past/future gives zero. Integer windows are gathered into double. Available interpolation choices include nearest, linear, cubic Lagrange and Catmull–Rom; sinc readers provide a prepared filtered alternative.

Interpolation quality and the allowed read range are separate. Keep positions inside prepared history and preserve causal ordering. ThiranDelay is a sequential first-order allpass for a fractional delay in (0,1], not random-access history.

## Taps and modulation {#taps}

MultiTapDelay routes up to 4096 input/output taps within prepared channel/delay capacity. Delay is in frames. setTaps crossfades complete configurations; editing during transition returns transition_in_progress. Fading readers avoids the pitch glide of continuously moving a delay read head.

DelayEffect deliberately modulates read position for flanger, vibrato and wow/flutter; choose delay/depth/rate/mix rather than relying on a mode name as a hidden preset. See [effects](doc:effects). A changing physical propagation delay already produces Doppler: avoid applying the same pitch change twice.

## Delays inside your loop {#cells}

`DelayCell` is one channel of delay on memory that you own, for a loop that needs each output before the next input, such as a feedback network. It gives the values of CircularHistory at the same ages. Age 0 is the last sample pushed.

```cpp
#include <cydsp/CyDSP.h>
#include <vector>
struct ModulatedEcho {
    std::vector<float> memory;
    cydsp::DelayCell<float> line;
    cydsp::Status prepare(std::size_t longest) { // Allocates.
        memory.resize(cydsp::DelayCell<float>::memoryFrames(longest));
        return line.attach(memory);
    }
    // age: from 2 to the longest one.
    float next(float input, double age, float feedback) noexcept {
        const auto delayed = line.readCubic(age - 1);
        line.push(input + feedback * delayed);
        return delayed;
    }
};
```

`readLinear` accepts ages from 0, the cubic reads from 1. Here the read comes before the push, hence `age - 1`, and 2 as the shortest age. Nothing is checked at each sample. `AllPassCell` is a Schroeder all-pass whose delay may move at every sample. In a long loop, work on a local copy of the cell: the copy uses the same memory. Both are complete in the headers.

## Public API {#api}

- [cydsp/core/CircularHistory.h](doc:api-core-circularhistory)
- [cydsp/math/Interpolation.h](doc:api-math-interpolation)
- [cydsp/processors/DelayCell.h](doc:api-processors-delaycell)
- [cydsp/processors/DelayLine.h](doc:api-processors-delayline)
- [cydsp/processors/MultiTapDelay.h](doc:api-processors-multitapdelay)
- [cydsp/processors/PolynomialInterpolator.h](doc:api-processors-polynomialinterpolator)
- [cydsp/processors/SincInterpolator.h](doc:api-processors-sincinterpolator)
