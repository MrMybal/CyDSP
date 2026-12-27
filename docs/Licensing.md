# Licensing and provenance

Original CyDSP code is distributed under the MIT license.
Copyright (c) 2026 MrMybal CyberAlien. The complete grant is in the root LICENSE
file, also installed beside this document in CMake packages. Adapted third-party
code retains its original copyright and complete permissive notices below.

| Upstream MIT component | Adapted scope | Source in CyDSP |
| --- | --- | --- |
| DSPFilters / Vinnie Falco | RBJ low/high/band-pass, notch, all-pass, peaking and shelf equations | include/cydsp/processors/BiquadDesign.h |
| FFTConvolver / HiFi-LoFi | Partitioning and overlap-add, including progressive shared MIMO | src/processors/PartitionedConvolver.cpp; src/processors/MatrixConvolver.cpp; src/processors/ScheduledConvolver.cpp |
| Signalsmith Stretch / Geraint Luff | Pitch/time/formants, common lifecycle and CyDSP STFT | src/detail/StretchAlgorithm.h |
| Signalsmith Linear / Signalsmith Audio | Half-bin packed real FFT reconstruction and STFT/window normalization, with CyDSP SIMD transforms | src/detail/StretchFft.h; src/detail/StretchStft.h |
| r8brain-free-src / Aleksey Vaneev | Windowed-sinc and cosine window equations | src/math/WindowedSinc.cpp |

CyDSP rewrites lifecycle, public types, validation, channel state and memory use
under common conventions. Convolution uses CyDSP FFT/math rather than upstream
AudioFFT. Resampling is an independent rational streaming implementation; only
specified equations are adapted, not the complete r8brain conversion pipeline.

third_party/manifest.json records exact 40-character revisions, original URLs,
archive paths, SHA-256 digests, attribution, notice paths and adaptation scope.
Original files remain under third_party (the initial components use upstream subdirectories), with exact pinned bytes. Complete MIT
notices remain under third_party/licenses and attribution stays in adapted sources.
The source verifier checks every component independently. CMake installation carries
the CyDSP LICENSE, all imported component notices, the manifest and this document. Source redistribution
must retain the attribution, notices and archived provenance.

The original FFT, buffers, gain, SIMD kernels, FIR, delay and shared infrastructure
have no imported copyleft dependency. No FFTW, JUCE, KFR, Eigen, Intel IPP, PFFFT,
LLVM runtime or complete external DSP framework is bundled. Future imports require
a separate per-file and dependency review; a repository label alone is insufficient.

## Code from CyDAW

Parts of ChannelLayout, GraphPlan, ClipStretch, VariableSpeedPlayer, SoundAnalyzer and SoundModel
come from CyDAW, a program by the author of CyDSP, who relicensed this code as MIT on
2026-12-26. [The files concerned (French)](CynaphorDelivery.fr.md#fichiers-repris-de-cydaw).
CyDAW itself keeps its own license.

## Project split

Audio devices, file codecs, MIDI system declarations and plugin runtimes now belong
to CyAudioCore. The core retains the five MIT numerical adaptations listed above. Optional SOFA readers are described below.
Each original notice and pinned upstream file remains with its owning project.

## Ten-lot numerical extension

The DSP/3D expansion uses original CyDSP implementations and the existing MIT
numerical primitives. No additional dependency, HRTF dataset, application/plugin
source or copyleft code was imported. Public mathematical papers and standards
are references for equations, not bundled software. Host-supplied HRIR/IR/sample
data remains the host’s licensing responsibility.

The second advanced extension adds original MIT CyDSP algorithms and reuses the
existing five pinned adaptations; no new third-party source or HRTF dataset is
imported. See [the advanced guide](AdvancedExpansionGuide.fr.md).

## Optional SOFA import (0.4.0)

The core and decoded-asset/cache target do not depend on a file-format library.
CyDSP::Sofa optionally adds a memory-only reader adapted from libmysofa
(BSD-3-Clause), its portable-endian permissive grant, and miniz (MIT) for inflate.
Only the listed reader files are included, not libmysofa's renderer, resampler,
normalization or datasets. Original CyDSP code remains MIT; upstream parts retain
their own licenses/notices.

The complete reader optionally links external HDF5 (BSD-3-Clause) and zlib
(Zlib license). Neither SDK is vendored or downloaded by CMake. Supplied SDK notices
correspond to reviewed HDF5 2.2.0/zlib 1.3.1; distributors must retain notices for
their actual SDK build and enabled dependencies. No GPL/AGPL/LGPL component is added.

These legal texts are installed under share/CyDSP/licenses and included in CyDoc.
Measured HRTF banks have separate rights; the optional selection below is
Apache-2.0. Synthetic test fixtures remain original CyDSP signals under MIT.

## Original HOA decoder and analytic HRIR additions

The MagLS/weighted-LS designer, max-rE Legendre taper, Fibonacci generator and
owning analytic HRIR helper are original CyDSP MIT code using its existing FFT,
matrix convolution and analytic binaural processor. The DAGA 2018 publication is
a mathematical reference. No IEM/SPARTA implementation, extra dependency or
measured HRTF dataset is included.

## Optional measured HRTF selection (0.4.1)

data/hrtf/sadie-ii-v2-2 contains original SADIE II version 2-2 SOFA files:
KU100/D1, KEMAR/D2 and human/H10, each at 48 kHz, 256 samples per ear.
Signal files total 81,375,249 bytes. This separately licensed data does not
change the MIT license of original CyDSP code and is not embedded in static
archives. CYDSP_INSTALL_HRTF_DATA explicitly enables installation.

Copyright 2018 University of York. The complete original Apache-2.0 grant is
retained in the data folder's LICENSE.txt and third_party/licenses/SADIE-II-Apache-2.0.txt.
NOTICE.txt and third_party/licenses/SADIE-II-NOTICE.txt preserve attribution,
original DOI and the selected subjects. Keep these with redistributed data,
retain applicable notices and identify later modifications. The SOFA files are
unmodified byte-for-byte copies, with pinned archive/member provenance and SHA-256
digests in manifest.json. Source: https://zenodo.org/records/12092466.

The optional fetcher puts a larger original training corpus under ignored build/
storage; it does not change the shipped selection or train a model. Dataset
rights remain Apache-2.0. Other host-supplied datasets retain their own terms.
