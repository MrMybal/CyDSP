---
id: analysis
title: Spectral and musical analysis
description: Interpret FFT/PSD bands, constant-Q, pitch and musical estimates.
section: Analysis and restoration
kind: guide
order: 32
revision: 3
previous: metering
next: diagnostics
parent: metering
---

## Spectrum and band units {#spectrum}

SpectrumAnalyzer prepares a periodic window and a double real FFT even for float input. N is a power of two 16–65536; hop is 1–N. The first result follows a full window, then each hop. Getters retain the latest completed frame; large calls may replace intermediate frames. Borrowed result spans change on analysis/reset and are invalidated by successful reprepare/destruction.

complexSpectrum contains raw windowed bins. Interior magnitudes are `2*abs(X)/sum(window)`; DC/Nyquist use factor 1. PSD is one-sided `abs(X)^2/(Fs*sum(window^2))`, doubled for interior bins. Sum PSD and multiply by Fs/N to obtain window-weighted mean square. Amplitude squared and mean PSD are different units.

SpectralBands builds normalized Mel/log triangular averages. Supplying PSD gives mean PSD, not integrated band energy. Unsupported empty bands fail preparation: increase FFT size or reduce bands. Features include centroid, rolloff, flatness, dominant bin and positive normalized flux. Dominant bin is not a refined fundamental estimate.

## Constant-Q and music {#music}

ConstantQAnalyzer uses direct variable-length Hann-windowed complex projections. Lower frequencies require longer kernels; budget total kernel length, channel count and hop. Results share an end timestamp but have different effective center delays. Defaults are 55 Hz, 12 bins/octave, 96 bins and 512-frame hop.

MusicalAnalyzer uses FFT-accelerated YIN for monophonic pitch/confidence, plus onset, tempo/beat, chroma, MFCC and key estimates. Choose N large enough for the minimum pitch; analysis starts after N samples. Key classes are 0=C through 11=B. Tempo, attacks and tonal key are heuristic and need confidence gating. A noexcept callback can receive completed features; it follows the same allocation-free owner contract as processing.

Call `MusicalAnalyzer::setCallback` after each successful `prepare`. An unprepared analyzer ignores the call and a new preparation clears the previous callback.

## Tempo and key of a whole sound {#whole-sound}

`SoundAnalyzer` takes a sound in pieces of any size, on a worker thread, then answers for all of it. MusicalAnalyzer above follows a live signal instead.

```cpp
#include <algorithm>
#include <atomic>
#include <cydsp/CyDSP.h>
cydsp::Status analyzeSound(cydsp::AudioBlock<const float> sound, double sampleRate,
                           const std::atomic<bool>& cancel, cydsp::SoundAnalysis& result) {
    cydsp::SoundAnalyzer<float> analyzer;
    auto status = analyzer.prepare({sampleRate, 4096, sound.channels()}, sound.frames());
    for (std::size_t at = 0; status == cydsp::Status::ok && at < sound.frames(); at += 4096) {
        if (cancel) return cydsp::Status::would_block;
        const auto count = std::min<std::size_t>(4096, sound.frames() - at);
        status = analyzer.process(sound.subBlock(at, count));
    }
    return status == cydsp::Status::ok ? analyzer.analyze(result, &cancel) : status;
}
```

`bpm` is 0 when the sound has no steady tempo: noise, a held chord, irregular hits. `firstBeat` is in frames. `halfConfidence` and `doubleConfidence` tell whether half or twice the tempo would fit too, so that you can offer them. `attacks()` lists the attacks in order, with their strength. The key comes with the tuning in cents. The tempo is looked for from 60 to 200 BPM unless you choose another range of at least an octave and a half.

## Public API {#api}

- [cydsp/analysis/ConstantQAnalyzer.h](doc:api-analysis-constantqanalyzer)
- [cydsp/analysis/MusicalAnalyzer.h](doc:api-analysis-musicalanalyzer)
- [cydsp/analysis/SoundAnalyzer.h](doc:api-analysis-soundanalyzer)
- [cydsp/analysis/SpectrumAnalyzer.h](doc:api-analysis-spectrumanalyzer)
