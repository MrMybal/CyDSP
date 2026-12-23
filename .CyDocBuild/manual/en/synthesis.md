---
id: synthesis
title: Oscillators and envelopes
description: Generate waveforms, FM/PM, wavetable morphs and control envelopes.
section: Sound generation
kind: guide
order: 22
revision: 2
previous:
next: sampling
---

## Oscillators and band limits {#oscillators}

Oscillator generates sine, triangle, saw, square and white noise with prepared sample rate/channel count. `next` advances one sample and `process` renders a block; do not call both for the same interval unintentionally. Wavetable prepares harmonic-band versions and WavetableOscillator selects a suitable bank once per block at its fixed frequency.

ModulatedOscillator supports audio-rate FM/PM, hard sync, table morphing and unison. These modes have their prepared oversampling/bandlimit contract; increasing modulation, sync discontinuities or pitch can still create aliasing. Do not assume fixed-frequency table selection alone solves every modulated spectrum.

## Envelopes and LFOs {#envelopes}

`Adsr` uses seconds for attack, decay and release, and a linear sustain level. Use `noteOn` and `noteOff` to trigger stages. You can call `setParameters` every block. The active stage keeps its progress. For example, halfway through a release, changing its duration to 200 ms leaves 100 ms to reach silence.

`process(span)` writes the same sequence as successive `next` calls. Split blocks at note events and read `active()` and `value()` on the processing thread.

MultiSegmentEnvelope supplies a prepared segment sequence. ModulationLfo includes sample-and-hold and seeded behavior; ProceduralSource generates bounded configured textures. Resets use per-instance phase/random state rather than global random generators. The host owns MIDI allocation, note scheduling, gain staging and the final output limiter.

## Public API {#api}

- [cydsp/processors/Generators.h](doc:api-processors-generators)
- [cydsp/synthesis/AdvancedSynthesis.h](doc:api-synthesis-advancedsynthesis)
- [cydsp/synthesis/Wavetable.h](doc:api-synthesis-wavetable)
