---
id: synthesis
title: Oscillators and envelopes
description: Generate waveforms, FM/PM, wavetable morphs and control envelopes.
section: Sound generation
kind: guide
order: 22
revision: 3
previous:
next: sampling
---

## Oscillators and band limits {#oscillators}

Oscillator generates sine, triangle, saw, square and white noise with prepared sample rate/channel count. `next` advances one sample and `process` renders a block; do not call both for the same interval unintentionally. Wavetable prepares harmonic-band versions and WavetableOscillator selects a suitable bank once per block at its fixed frequency.

ModulatedOscillator supports audio-rate FM/PM, hard sync, table morphing and unison. These modes have their prepared oversampling/bandlimit contract; increasing modulation, sync discontinuities or pitch can still create aliasing. Do not assume fixed-frequency table selection alone solves every modulated spectrum.

## Waveforms driven by your phase {#phase}

`PhaseWaveforms.h` provides stateless functions for a voice that already owns its phase. The phase is in cycles and may take any finite value. The increment is the frequency divided by the sample rate, from 0 to 0.5.

```cpp
#include <cydsp/CyDSP.h>
double nextSaw(double& phase, double frequency, double sampleRate) noexcept {
    const double increment = frequency / sampleRate;
    const double value = cydsp::sawAtPhase(phase, increment);
    phase = cydsp::wrapPhase(phase + increment);
    return value;
}
```

`sineAtPhase` and `triangleAtPhase` need only a phase. The triangle is -1 at phase 0. `sawAtPhase`, `pulseAtPhase` and `centeredPulseAtPhase` soften their jumps with PolyBLEP, and return 0 for an increment outside its range. The centered pulse has no DC offset. `wrappedSaw` skips the checks: use it only when your loop already keeps the phase in [0, 1[ and has validated the increment.

## Envelopes and LFOs {#envelopes}

`Adsr` uses seconds for attack, decay and release, and a linear sustain level. Use `noteOn` and `noteOff` to trigger stages. You can call `setParameters` every block. The active stage keeps its progress. For example, halfway through a release, changing its duration to 200 ms leaves 100 ms to reach silence.

`process(span)` writes the same sequence as successive `next` calls. Split blocks at note events and read `active()` and `value()` on the processing thread.

`ExponentialAdsr` follows exponential curves and is set with time constants in seconds instead of stage durations. A `PreparedExponentialAdsr` holds the settings and is shared by the voices. `next(settings)` advances by one step, whose length you choose with `prepare`. `next(settings, fraction)` advances by part of a step, when a block ends or a note event falls between two steps. A new `noteOn` starts from the current level.

MultiSegmentEnvelope supplies a prepared segment sequence. ModulationLfo includes sample-and-hold and seeded behavior; ProceduralSource generates bounded configured textures. Resets use per-instance phase/random state rather than global random generators. The host owns MIDI allocation, note scheduling, gain staging and the final output limiter.

## Public API {#api}

- [cydsp/processors/Generators.h](doc:api-processors-generators)
- [cydsp/processors/PhaseWaveforms.h](doc:api-processors-phasewaveforms)
- [cydsp/synthesis/AdvancedSynthesis.h](doc:api-synthesis-advancedsynthesis)
- [cydsp/synthesis/Wavetable.h](doc:api-synthesis-wavetable)
