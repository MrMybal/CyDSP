---
id: filters
title: Filters and equalizers
description: Choose biquads, cascades, FIR, TPT or ladder processing.
section: Audio processing / Filters and levels
kind: guide
order: 10
revision: 5
previous: mixing
next: filter-design
---

## Coefficients and state {#biquad}

BiquadCoefficients normalize a0 to 1. Feedback is subtracted: `-a1*y[n-1] - a2*y[n-2]`. Use validated design functions; frequency is strictly between zero and Nyquist and Q is positive/finite. Peaking gain uses dB; shelf slope is in (0,1].

```cpp
#include <cydsp/CyDSP.h>
cydsp::Status prepareLowPass(cydsp::Biquad<float>& filter) noexcept {
    auto status = filter.prepare({48000.0, 512, 2});
    if (status != cydsp::Status::ok) return status;
    cydsp::BiquadCoefficients c;
    status = cydsp::designBiquad(cydsp::BiquadType::lowPass, 48000.0, 8000.0, 0.707, c);
    if (status != cydsp::Status::ok) return status;
    return filter.setCoefficients(c);
}
```

Biquad shares coefficients across channels with independent histories. BiquadBank gives each channel/voice its own coefficients and can vectorize independent voices. A cascade applies ordered sections; an empty cascade bypasses. Parameter edits preserve histories unless the specific transition/reset contract says otherwise.

## One sample at a time {#sample}

A feedback loop needs each output before the next input. `BiquadCell` runs the same arithmetic as `Biquad` on one sample, without a block:

```cpp
#include <cydsp/CyDSP.h>
// settings is shared by the voices; memory belongs to this one.
float filterWithFeedback(const cydsp::PreparedBiquad<float>& settings,
                         cydsp::BiquadCell<float>& memory, float input,
                         float feedback, float& previous) noexcept {
    previous = memory.next(settings, input + feedback * previous);
    return previous;
}
```

Call `PreparedBiquad::setCoefficients` when the design changes, not at every sample. It rejects unstable values and keeps the previous ones. The memory is kept when coefficients change. In a long loop, work on a local copy of the cell and write it back at the end.

`saveState` and `restoreState` move a filter memory to another cell or `Biquad` channel of the same sample type. Call them between blocks on the processing thread. A refused state leaves the destination unchanged.

`PreparedBiquad`, `BiquadCell` and the designs of `BiquadDesign.h` are complete in the headers. A program that uses only the sample-level primitives does not link the library.

`designShelfBiquad` takes a slope up to 1, without a bump. `designResonantShelfBiquad` takes a Q: 0.707 is the slope 1, and a higher Q raises the response beside the frequency.

Avoid calling `Biquad::process` with one-frame blocks: each call validates the buffers again. Your program compiles the cell with its own options; fast-math or FMA contraction can change its last bits.

## Automation and alternatives {#alternatives}

SmoothedBiquad and SmoothedBiquadCascade crossfade stable banks. A new nonzero-duration target during a fade coalesces to the latest following target; zero-duration edits cancel transitions. Reset clears state and snaps to the latest target.

`Fir` multiplies the current sample by `h[0]` without adding block latency. AVX2 and AVX-512 process groups of 16 frames together. Splitting the same stream into different blocks can change the last bits. Use a numerical tolerance when comparing renders across block sizes.

`TptFilter` and `LadderFilter` offer state-variable and ladder responses. `LinkwitzRiley` splits bands using double precision even for `float` audio. See [filter design](doc:filter-design) for high-order families and complementary FIR bands. IIR group delay varies with frequency.

## Public API {#api}

- [cydsp/core/ProcessorState.h](doc:api-core-processorstate)
- [cydsp/processors/Biquad.h](doc:api-processors-biquad)
- [cydsp/processors/BiquadBank.h](doc:api-processors-biquadbank)
- [cydsp/processors/BiquadCascade.h](doc:api-processors-biquadcascade)
- [cydsp/processors/BiquadDesign.h](doc:api-processors-biquaddesign)
- [cydsp/processors/Fir.h](doc:api-processors-fir)
- [cydsp/processors/SmoothedBiquad.h](doc:api-processors-smoothedbiquad)
- [cydsp/processors/SmoothedBiquadCascade.h](doc:api-processors-smoothedbiquadcascade)
- [cydsp/processors/TptFilter.h](doc:api-processors-tptfilter)
