---
id: mixing
title: Gain, panning and routing
description: Route and mix planar channels with explicit gain laws.
section: Audio processing / Filters and levels
kind: guide
order: 9
revision: 2
previous:
next: filters
---

## Gain and pan {#gain}

Gain uses linear amplitude; `decibelsToGain` converts dB. Gain ramps advance once per frame across channels and across block boundaries. Reset snaps to the current target. Select a Panner/DryWetMixer law explicitly: equal-power and linear fades have different midpoint behavior, and correlated wet/dry signals can sum above unity.

WaveShaper provides elementary static shapes; AdaaSaturator adds antialiasing/stateful choices described in [advanced dynamics](doc:advanced-dynamics). Bias adds a DC offset; it is not a DC-removal filter.

## Channel matrices {#matrix}

ChannelMatrix coefficients are output-major: `coefficients[out * inputChannels + in]`. Each output is the sum of its weighted inputs. Coefficients round to the sample type. The matrix itself applies no speaker mapping, loudness compensation, clipping or normalization.

`setMatrix` preserves shape and can ramp gains once per frame. Repeated identical targets retain ramp progress. Reset snaps to target. Exact cross-channel aliases support permutations and rectangular in-place mixes through retained input snapshots; partial overlap and output/output overlap fail. Separate read-only input channels may alias.

Use application-specific coefficients, or those of the named layouts below, and document their headroom. Muted coefficients omit their source contribution; unmuted extreme sums can overflow.

## Named channel layouts {#layouts}

A `ChannelLayout` is an ordered list of speakers. Eight layouts have a name, found by `findLayout`:

| Name | Channels, in order |
| --- | --- |
| `mono` | M |
| `stereo` | L R |
| `lcr` | L R C |
| `quad` | L R Ls Rs |
| `5.0` | L R C Ls Rs |
| `5.1` | L R C LFE Ls Rs |
| `7.0` | L R C Lb Rb Ls Rs |
| `7.1` | L R C LFE Lb Rb Ls Rs |

`layoutMatrix(from, to, coefficients)` writes the gains expected by `ChannelMatrix::setMatrix`:

```cpp
std::array<double, 12> gains; // 2 outputs, 6 inputs
auto status = cydsp::layoutMatrix(cydsp::channelLayouts::surround51,
                                  cydsp::channelLayouts::stereo, gains);
if (status == cydsp::Status::ok) status = matrix.setMatrix(gains, 480);
```

A speaker found in both layouts is kept. A missing centre goes to left and right at −3 dB. A missing surround speaker goes to the other one of its side, or to the front of its side at −3 dB. The LFE is dropped when the target has none. Mono feeds left and right at full level; towards mono, the sound is reduced to stereo, then each side counts for half.

`speakerDirections` gives the positions for VBAP and `loudnessWeights` the channel weights for LoudnessMeter. You can describe other layouts, with more than eight channels and height speakers. `defaultChannelMatrix` remains for channels without a position: from 5.1 to stereo, it keeps the first two channels only.

## Public API {#api}

- [cydsp/processors/ChannelLayout.h](doc:api-processors-channellayout)
- [cydsp/processors/ChannelMatrix.h](doc:api-processors-channelmatrix)
- [cydsp/processors/Gain.h](doc:api-processors-gain)
- [cydsp/processors/Mixing.h](doc:api-processors-mixing)
