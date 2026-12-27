# CyDSP 0.7.0


**IN DEVELOPMENT.** Source distribution; no binary release is published.

## Changes

### 0.7.0

Added:

- `DelayCell` and `AllPassCell`: a mono delay on memory owned by the caller, for loops that compute one sample at a time. Whole, linear or cubic reads, an all-pass whose delay moves at every sample, a state that can be saved and restored. The values are those of `CircularHistory`. Headers only. `designResonantShelfBiquad` sets a shelf by its Q.
- `ClipStretch`: streaming stretch with speed and pitch curves. `beats` keeps attacks sharp, `texture` stretches pads and noises. All channels stay aligned.
- `VariableSpeedPlayer`: plays at any speed, forwards, backwards or stopped, with the pitch kept or not. Jumps, loops and changes are crossfaded. The host supplies the samples through a reading function.
- `SoundAnalyzer`: tempo, first beat, attacks and key of a whole sound given in pieces. Answers "no tempo" when there is none. The analysis can be interrupted.
- `SoundModel` and `SoundModelVoice`: a shared sound model (partials, noise, attack, loops, string) and the voice that plays it. This is the real-time part of CyASM.
- `DenseNetwork` and `DenseNetworkRunner`: a network of dense layers loaded from memory, checked, shared between voices, computed per sample or per block. This is the real-time part of CyNAM.

Fixed:

- With MSVC and Ninja, standard functions compiled for AVX2 or AVX-512 could end up in generic code, which could then stop on a processor without these instructions. Visual Studio projects were not affected.

No public function is removed or changed. `find_package` accepts the same minor version only: consumers request `CyDSP 0.7.0` and rebuild. [State of the ten CYNAPHOR needs (French)](docs/CynaphorDelivery.fr.md).

### 0.6.0

Additions:

- `LiveGraph`: a graph whose nodes, connections and external buses change while it plays. A new version is prepared by a control thread, then published. Nodes with the same id and context go on without a reset and run once per block; only the connections crossfade. Changed alignment delays crossfade too. A wiring that would form a loop with the one before waits until that one has closed.
- `GraphExecutor`: the host may supply its threads to `MultiBusGraph` and `LiveGraph`. A node starts as soon as its inputs are ready. The samples and the returned status are the same with any number of threads. CyDSP itself creates no thread.
- `setGain` on both graphs changes the gain of a connection with a ramp, without a new preparation.
- `GraphLimits`: the largest accepted graph is chosen at preparation. The defaults keep the former limits.
- `ChannelLayout.h`: eight named layouts from mono to 7.1, their 64 conversions for `ChannelMatrix`, speaker directions for VBAP and channel weights for loudness. Other layouts can be described, without a limit of eight channels. `defaultChannelMatrix` is unchanged.
- `DspNode::bypassed`: a node may start bypassed.

Changes:

- `designBiquad`, `designPeakingBiquad`, `designShelfBiquad`, `PeakingBiquadDesigner`, `PreparedExponentialAdsr` and the fractional step of `ExponentialAdsr` are complete in the headers. Sample-level primitives and their preparation need the installed headers only, without the library. Coefficients and envelopes keep the same bits.
- `src/processors/BiquadDesign.cpp` is gone. A project that compiled this private file removes it and includes `cydsp/processors/BiquadDesign.h`.
- `MultiBusGraph` runs on a new engine shared with `LiveGraph`. Its output, its order of calls and its errors are the same as before.

[What the CyAL, CyAudioCore, CyRTC and CyDAW projects must change, and the proof of each need](docs/CynaphorDelivery.fr.md) (in French). `find_package` accepts one minor version only, so consumers request `CyDSP 0.6.0` and recompile.

### 0.5.0

Corrections:

- `Adsr::setParameters` keeps the progress of the running stage. Sending parameters on every block no longer restarts the envelope or prevents its release from ending.
- `DynamicEqualizer` bands removed and added back, `ModalResonator` modes, `MultibandDynamics` processors and `PitchEffects` voices switched back in start from a clear history instead of replaying old energy.
- `LinkwitzRiley` and `Dehum` run in double precision for both sample types. With `float`, low crossovers and 50/60 Hz notches lost several decibels of accuracy at high sample rates. Settings formerly rejected because of float rounding are now accepted. `TptFilter` rejects unknown modes.
- `Waveguide` strings and tubes compensate the delay of their loss filter: they were up to 77 cents flat at 880 Hz. `ModulatedOscillator` hard sync restarts at the exact instant between two frames.
- `SpectralPitchShifter` no longer loses level through phase cancellation between neighbouring bins, about 3 dB near the original pitch and more for large shifts.
- Looped grains re-enter after the loop crossfade (`Granulator`), follow the sample loop (`SourceBatch`), and `SampleData` no longer mixes the loop start into positions beyond the loop.
- `MultiBusGraph::setBypassed` completes its fade when the same request is repeated on every block. `Resampler::setRates` restores the nominal ratio after `setRatio`. `EchoCanceller` accepts an exact in-place residual. `DelayEffect` ducking times no longer depend on the sample rate.
- `LevelMeter` and `LoudnessMeter` recover after an extreme peak. A `Wavetable` phase rounded to 1 no longer reads past its table.
- The compact SOFA reader bounds recursion, object sizes and chunk indices: malformed files that crashed it, corrupted memory or looped are now rejected.
- Helper functions compiled in the AVX2/AVX-512/SVE files keep local linkage, so the linker cannot select them for a processor without these instructions. `scripts/verify_simd.py` checks it.

Additions for loops that compute one sample at a time, prepared for CyAPL ([guide in French](docs/SamplePrimitives.fr.md)):

- `BiquadCell` and `PreparedBiquad`: the arithmetic of `Biquad` without a block, for feedback loops. The settings are shared and each voice keeps its own memory.
- `PhaseWaveforms.h`: sine, triangle, PolyBLEP saw and variable-width pulse for a phase owned by the caller.
- `ExponentialAdsr`: envelope with exponential stages and fractional steps. `Adsr` keeps its curves.
- `saveState` and `restoreState` continue a filter or an envelope in another instance. An incompatible state is refused and leaves the destination unchanged.

A voice built from them costs about the same as a hand-written loop. Existing processors keep bit-identical output.

Performance: polyphase oversampling, contiguous FIR and multi-tap windows, sorted declicker windows, grouped graph routes, cached synthesis tables and idle paths. [Measurements](docs/Measurements.md) list the gains per processor. `Fir` evaluates groups of 16 frames together with AVX2/AVX-512: cutting a stream into different blocks can change its last bits.

Private class layouts changed: rebuild the library and its consumers together. `find_package` accepts one minor version only, so consumers request `CyDSP 0.5.0`.

### 0.4.7 and earlier

- **0.4.7** adds optional implementation tracing through the published CyInsightLib 0.1.1 runtime. The application owns the session; `Gain`, `Biquad`, `RealFft` and `TimeStretch` publish timing scopes. `CYDSP_ENABLE_INSIGHT` defaults off, with no tracing dependency in ordinary builds. Instrumented installed packages declare their common runtime dependency.
- The explicit validation helper covers GitHub-pinned sources and frozen local working trees, static/shared runtimes, ON/OFF audio equality, installed consumers, allocation audits and coroutine tracks. The 0.4.7 integration has Windows x64 runtime coverage; other tracing targets require validation. See [integration and results](docs/CyInsightIntegration.md).

- **0.4.6** fixes reverse grain playback, oscillator recovery after overlapping outputs, logarithmic automation endpoints, empty dry/wet blocks and graph bypass. Invalid mix and pan laws and unrepresentable dehum coefficients now preserve the previous settings. Spatial fixes cover continuous 3D VBAP panning across coplanar speakers, unity gain for sub-sample acoustic delays on constant input, and medium absorption in weighted portal routing. Build presets now support CMake 3.24.
- `MusicalAnalyzer` prepares the nonzero Mel weights and DCT cosines once. In the 48 kHz mono benchmark, time per 256-frame hop fell by 42.2% on Ryzen 9 7900X and 31.5% on Quest 3. The measured MFCCs matched the previous implementation on each target. [Measurements and test conditions](docs/Measurements.md)

- 0.4.5: Optional removal of the earliest common acoustic HRTF delay at preparation. One bank-wide offset preserves interaural and directional timing; `removedCommonDelayFrames()` reports the actual advance in target-rate frames. Measurement timing is retained by default.

- 0.4.4: Specialized double-precision neural cascades on existing CyDSP SIMD kernels; explicit four-voice batch rendering and grouped design updates. Fading targets replay 512 retained input frames by default (configurable 0–65536); unchanged model assets and static transfer. Rebuild the static library and consumers together.

- 0.4.3: Allocation-free HRTF interpolation; direct/FFT/automatic HRIR rendering with shared input history, continuous FIR crossfades and no added block latency. Diffuse-field reference/decoder energy and a common level-compensation gain are reported by both HOA preparation paths. The causal least-squares path retains its low latency; spectral MagLS retains its declared half-FFT delay.

- 0.4.2: Experimental native neural HRTF API: immutable shared model, memory-only bounded assets, SIMD prediction, compensated ITD, double-precision binaural cascades and full-output crossfades. Optional 48/96 kHz training/export/quality tools; weights are separate experimental assets.

- 0.4.1: Optional original SADIE II SOFA selection: KU100, KEMAR and one human listener at 48 kHz, 81.38 MB of measurements. Apache-2.0 data/notices stay separate from MIT code. Explicit installation, integrity checks and a larger ignored 96 kHz training-corpus fetcher; no packaged neural renderer or rendering API change.

- 0.4.0: Optional memory-only SOFA import, decoded HRTF cache, diffuse-field EQ, common level normalization, nearest-direction index and explicit HRTF quality profiles. Core MIT; optional reader notices accompany the library.
- 0.4.0: Original MagLS/weighted HOA decoder design, optional max-rE, owned analytic HRIR generation and a procedural Fibonacci grid; explicit latency and numerical diagnostics.

- 0.3.2: fuse the direct wavefolder input/shape/mix in the x64 and ARM64 SIMD backends. Cache the saturation DC compensation when its shape/bias changes.
- 0.3.2: vectorize the precise transient's rational/decibel stage while retaining each scalar `std::pow(10, exponent)` and its original exponent. Two-lane NEON retains the faster original scalar precise loop measured on Quest 3. Process independent dynamic-EQ channels in pairs, with unchanged ordered double filter/envelope recurrences; cache unchanged band coefficients and time constants.
- 0.3.2: avoid convolution snapshots for disjoint input/output, duplicate clears of mapped outputs and repeated internal span validation; use the SIMD overlap emitter in regular partition tiers. Zero latency, routing, alias handling and scheduled work budgets are preserved.
- Public processing signatures and quality defaults are unchanged. Rebuild the archive and its consumers together: the private layout of `MatrixConvolver` changed. A fused tanh experiment was rejected after it slowed both measured CPUs; its original tiled path is retained.

- 0.3.1: share saturation and dynamics tile laws across AVX2, AVX-512, ARM64 NEON and vector-length-agnostic SVE. Add SIMD cubic (direct and ADAA), and vector tanh evaluation for the hysteresis model while retaining its sequential memory recurrence. Public APIs and default quality policies are unchanged. NEON retains the faster cached scalar primitive for cubic ADAA; its direct path is fused SIMD.
- 0.3.1: bound fused progressive FFT jobs to 64 butterflies, simplify partial real-partition packing and vectorize overlap publication. Existing latency and work-budget contracts remain in force.

- Version 0.3.1. The package version had stayed at 0.2.0 through several API additions; it now covers everything listed below. `find_package` accepts one minor version only, so consumers request `CyDSP 0.3.1` and rebuild their archives with these headers. `cydsp/core/Version.h` gives the version at compile time.
- Add block forms that return the same samples as their per-sample calls: `Adsr::process` and `SampleData::render` (one mip selection per block, loop wrap and crossfade included). `SpscQueue` advances its indices without an integer division.

- Evaluate saturation and dynamics as 64-frame tiles with width-generic x64 kernels (four doubles in AVX2, eight in AVX-512). Tanh and atan ADAA return the exact mean between consecutive samples (absolute error near 1e-15, no scalar fallback); unlinked, sidechained, lookahead, expander and gate dynamics, the dynamic equalizer and the `fast` transient gain use vector transfer curves; input validation is branch-free. Results: [tile kernel report](docs/TileKernelOptimization.fr.md).
- Add the opt-in `ConvolutionConfig::spectralHead` for MatrixConvolver: whole early partitions convolve their first taps with the early tier's own transforms instead of the direct FIR, at zero latency.
- Fuse the FFT bit-reversal with its first two stages, vectorize the inverse real-spectrum merge and scaling, and use ranged split/merge kernels in the progressive convolution tiers. Results stay bit-identical to the reference transform.

- Add SIMD source batches and shared banks, HRTF preparation (onsets, alignment, conversion and interpolation), order-7 Ambisonics and binaural HOA, diffraction, detailed IR analysis, harmonic/percussive separation, spectral pitch/formants, physical contacts, echo cancellation with double-talk gating and quality profiles with prepared transitions. See the [advanced API guide](docs/AdvancedExpansionGuide.fr.md).

- Ten-lot DSP/3D expansion: shared foundations, multibus/PDC graphs, propagation, acoustic rooms/reverbs, binaural/VBAP/HOA, advanced dynamics, effects/synthesis, musical/physical processing and restoration/diagnostics. Original MIT APIs; see [contracts and limits (French)](docs/ExpansionGuide.fr.md).

- Add original granular synthesis and audio-analysis APIs: levels/correlation, true peak, spectra/features, Mel/log bands, constant-Q and LUFS/LRA. Reuse CyDSP numerical kernels and bounded prepared storage; see [contracts and limits](docs/GranulationAndAnalysis.md).

- Provide a standalone numerical DSP library through the `cydsp` namespace, public `cydsp/` headers and exported CMake targets.
- Select wavetable harmonic banks once per block, calculate gate gains directly and reduce repeated dynamics calculations.
- Optimize AVX-512 copy, scale, scaled accumulation and fill while retaining bounds-masked tails.
- Add repeated before/after measurements and independent numerical, lifecycle and realtime regression coverage. Detailed results and workload limits are in [Measurements.md](docs/Measurements.md).

## Platforms and known limitations

Windows x64 MSVC/clang-cl and Android ARM64 on Quest 3 have executed regression coverage. Linux x64 has GCC 13 and Clang 18/libc++ coverage in an Ubuntu 24.04 VirtualBox VM, including address/undefined-behavior sanitizers. Linux ARM64 executables pass under QEMU user-mode emulation with NEON and SVE at 128, 384 and 2048 bits. Windows ARM64 has static compilation coverage. Native Linux ARM64/SVE hardware, macOS and Windows ARM64 execution remain unverified. For the unreleased changes, only Windows x64 and x86 have been executed; Quest 3 and Linux have to be rerun. ARM32 has not been rerun. See [Validation.md](docs/Validation.md).

CyDSP provides numerical audio processing through its public C++ API. Performance depends on CPU, backend, block dimensions and algorithm settings; measured gains do not apply to the entire library.


An optional SADIE II selection is supplied under Apache-2.0, separately from MIT code; installation defaults off. Other HRTF datasets are supplied by the host. Diffraction uses a thin-screen approximation, echo cancellation assumes a linear path and aligned reference, and formant/transient/music processing needs source-specific assessment. The [advanced contracts](docs/AdvancedExpansionGuide.fr.md) detail these limits.

No separate bug-by-bug release list is published. Report reproducible issues through the [issue tracker](https://github.com/MrMybal/CyDSP/issues).
