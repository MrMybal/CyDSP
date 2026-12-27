---
id: overview
title: CyDSP 0.7.0
description: Choose and combine numerical audio processors.
section: Start here
kind: guide
order: 0
revision: 7
previous:
next: installation
---

## What you can build {#purpose}

CyDSP is a C++20 audio digital signal processing library. Use its float/double processors in an effect, synthesizer, DAW, game or audio engine. It supplies filters, dynamics, convolution, spectral processing, synthesis, sampling, analysis, restoration and 3D sound through prepared storage and a common planar API.

Start with [installation](doc:installation), then build a [first processing chain](doc:quickstart). Read the [processing contracts](doc:contracts) before connecting a realtime callback. The [API reference](doc:api) covers every public header, including configuration fields, exact signatures and default arguments.

## Choose your starting point {#getting-started}

New to the library? Follow **[build and link](doc:installation) → [first stereo gain](doc:quickstart) → [processing contracts](doc:contracts) → [host integration](doc:integration)**. The previous/next links follow this learning path; the tree groups topics by domain.

Already integrating audio? Start from [buffers and layouts](doc:buffers), [automation](doc:parameters) or [graphs and sidechains](doc:graphs). For a returned error or unexpected sound, use [troubleshooting](doc:troubleshooting). For an exact type or signature, open the [public C++ API](doc:api).

## Find the right domain {#domains}

| Task | Guide |
| --- | --- |
| Filter, equalize and control levels | [Filters](doc:filters), [dynamics](doc:dynamics), [nonlinear processing](doc:advanced-dynamics) |
| Reverb or impulse processing | [Convolution](doc:convolution), [partition choices](doc:convolution-options), [reverb](doc:reverb) |
| Generate or transform a sound | [Synthesis](doc:synthesis), [samples](doc:sampling), [granulation](doc:granular), [pitch/time](doc:pitch) |
| Match a clip to a session | [Tempo and key](doc:analysis#whole-sound), [clip stretching](doc:playback#stretch), [variable speed](doc:playback#speed) |
| Build an instrument | [Filter cells](doc:filters#sample), [delay cells](doc:delay#cells), [sound models](doc:sound-models), [dense networks](doc:neural-networks) |
| Route a session during playback | [Channel layouts](doc:mixing#layouts), [live graphs](doc:graphs#live), [host threads](doc:graphs#threads) |
| Inspect or repair audio | [Meters](doc:metering), [analysis](doc:analysis), [diagnostics](doc:diagnostics), [restoration](doc:restoration) |
| Render game audio in space | [Coordinates](doc:spatial), [acoustics](doc:acoustics), [binaural](doc:binaural), [Ambisonics](doc:ambisonics) |

## Library integration {#integration}

CyDSP processes in-memory audio. Your application supplies the audio callback, stream ownership and surrounding services. CyAudioCore is one project using its public API. You can link CyDSP directly into another application.

Version 0.7.0 is in development. [Platform and model limits](doc:limits) distinguish available algorithms from targets requiring execution validation. Keep the [MIT and component notices](doc:licensing) with redistributed software.

## Public API {#api}

- [cydsp/CyDSP.h](doc:api-cydsp)
