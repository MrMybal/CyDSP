---
id: api-analysis
title: Audio analysis
description: Audio analysis
section: API reference
kind: api
order: 1008
revision: 1
parent: api
---

| Header | Purpose |
| --- | --- |
| [ConstantQAnalyzer.h](doc:api-analysis-constantqanalyzer) | Direct variable-length complex projections with explicit kernel-size budgets. |
| [Diagnostics.h](doc:api-analysis-diagnostics) | Frequency/phase response, transfer/coherence, distortion and measurement sweeps. |
| [ImpulseAnalysis.h](doc:api-analysis-impulseanalysis) | Onset, early reflections, decay/RT60 and nominal FDN matching from an in-memory IR. |
| [LevelMeter.h](doc:api-analysis-levelmeter) | Sliding sample peak, RMS, DC, crest factor and stereo correlation. |
| [LoudnessMeter.h](doc:api-analysis-loudnessmeter) | K-weighted momentary, short-term and integrated loudness with exact bounded history. |
| [MusicalAnalyzer.h](doc:api-analysis-musicalanalyzer) | YIN pitch/confidence, onset, tempo/beat, chroma, MFCC and key estimates. |
| [SoundAnalyzer.h](doc:api-analysis-soundanalyzer) | Tempo, first beat, attacks and key of a whole sound given in pieces. |
| [SpectrumAnalyzer.h](doc:api-analysis-spectrumanalyzer) | Real-FFT amplitude and PSD spectra, spectral features and Mel/logarithmic bands. |
| [TruePeakMeter.h](doc:api-analysis-truepeakmeter) | Oversampled intersample-peak estimation with explicit reconstruction delay. |
