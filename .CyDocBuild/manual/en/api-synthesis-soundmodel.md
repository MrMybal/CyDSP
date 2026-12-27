---
id: api-synthesis-soundmodel
title: SoundModel
description: Shared models of recorded notes, and the voice that plays them.
section: API reference
kind: api
order: 1200
revision: 1
parent: api-synthesis
symbol: cydsp::SoundModel
---

Shared models of recorded notes, and the voice that plays them.

## Include {#include}

```cpp
#include <cydsp/synthesis/SoundModel.h>
```

[Usage and contracts](doc:sound-models) · [Common processing rules](doc:contracts)

## `SoundModelString` {#symbol-soundmodelstring}

```cpp
struct SoundModelString;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `gain` | `float` | `0.999f` | Linear amplitude multiplier; follow the processor bounds and mixing law. |
| `pole` | `float` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `zero` | `float` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `order` | `int` | `1` | Value/configuration in the declared type; apply the linked module contract. |
| `dispersion` | `float` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `stages` | `int` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `dips` | `std::vector<Dip>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `start` | `int` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `excitationDb` | `std::vector<float>` | — | Logarithmic level in the indicated dB reference. |
| `bodyEdges` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `bodyDb` | `std::vector<float>` | — | Logarithmic level in the indicated dB reference. |

### `SoundModelString::Dip` {#symbol-soundmodelstring-dip}

```cpp
struct Dip;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `hz` | `float` | `0` | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `q` | `float` | `1` | Positive finite filter quality factor. |
| `db` | `float` | `0` | Logarithmic level in the indicated dB reference. |

## `SoundModelZone` {#symbol-soundmodelzone}

```cpp
struct SoundModelZone;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `rootNote` | `int` | `60` | Value/configuration in the declared type; apply the linked module contract. |
| `f0` | `float` | `261.63f` | Value/configuration in the declared type; apply the linked module contract. |
| `velocity` | `float` | `0.8f` | Value/configuration in the declared type; apply the linked module contract. |
| `gain` | `float` | `1` | Linear amplitude multiplier; follow the processor bounds and mixing law. |
| `frameSeconds` | `float` | `0.01f` | Duration or position in seconds. |
| `frames` | `int` | `0` | Frame count or offset; one frame contains one sample per channel. |
| `keyFrames` | `std::vector<int>` | — | Frame count or offset; one frame contains one sample per channel. |
| `inharmonicity` | `float` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `ratios` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `onset` | `float` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `string` | `SoundModelString` | — | Value/configuration in the declared type; apply the linked module contract. |
| `harmonicCount` | `int` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `harmonics` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `bandCount` | `int` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `noiseEdges` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `noise` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `pitchCents` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `stereoFrames` | `std::vector<int>` | — | Frame count or offset; one frame contains one sample per channel. |
| `partialLeft` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `partialRight` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `phaseCos` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `phaseSin` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `noiseLeft` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `noiseRight` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `noiseCoherence` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `headLeft` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `headRight` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `headPhase` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `headRate` | `float` | `48000` | Value/configuration in the declared type; apply the linked module contract. |
| `headFade` | `int` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `attack` | `std::vector<float>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `attackRate` | `float` | `48000` | Value/configuration in the declared type; apply the linked module contract. |
| `attackGain` | `float` | `1` | Value/configuration in the declared type; apply the linked module contract. |
| `loopStart` | `int` | `-1` | Value/configuration in the declared type; apply the linked module contract. |
| `loopEnd` | `int` | `-1` | Value/configuration in the declared type; apply the linked module contract. |
| `release` | `int` | `-1` | Value/configuration in the declared type; apply the linked module contract. |

## `SoundModel` {#symbol-soundmodel}

```cpp
class SoundModel;
```

### `SoundModel::create` {#symbol-soundmodel-create}

```cpp
static Status create(std::vector<SoundModelZone> zones, std::shared_ptr<const SoundModel>& result) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `zones` | `std::vector<SoundModelZone>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `result` | `std::shared_ptr<const SoundModel> &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `SoundModel::zones` {#symbol-soundmodel-zones}

```cpp
std::span<const SoundModelZone> zones() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `std::span<const SoundModelZone>` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `SoundModel::partials` {#symbol-soundmodel-partials}

```cpp
std::size_t partials() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `std::size_t` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `SoundModelSettings` {#symbol-soundmodelsettings}

```cpp
struct SoundModelSettings;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `harmonics` | `float` | `1` | Value/configuration in the declared type; apply the linked module contract. |
| `noise` | `float` | `1` | Value/configuration in the declared type; apply the linked module contract. |
| `attack` | `float` | `1` | Value/configuration in the declared type; apply the linked module contract. |
| `brightness` | `float` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `formant` | `float` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `inharmonicity` | `float` | `1` | Value/configuration in the declared type; apply the linked module contract. |
| `pitchCurve` | `float` | `1` | Value/configuration in the declared type; apply the linked module contract. |
| `speed` | `float` | `1` | Value/configuration in the declared type; apply the linked module contract. |
| `releaseSeconds` | `float` | `-1` | Duration or position in seconds. |
| `noisePitch` | `float` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `attackPitch` | `float` | `1` | Value/configuration in the declared type; apply the linked module contract. |
| `velocityDb` | `float` | `24` | Logarithmic level in the indicated dB reference. |
| `velocityBrightness` | `float` | `3` | Value/configuration in the declared type; apply the linked module contract. |

## `SoundModelVoiceConfig` {#symbol-soundmodelvoiceconfig}

```cpp
struct SoundModelVoiceConfig;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `maximumPartials` | `std::size_t` | `96` | Value/configuration in the declared type; apply the linked module contract. |
| `seed` | `std::uint32_t` | `0` | Per-instance deterministic random seed. |

## `SoundModelVoice` {#symbol-soundmodelvoice}

```cpp
class SoundModelVoice;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `controlFrames` | `std::size_t` | `32` | Frame count or offset; one frame contains one sample per channel. |

### `SoundModelVoice::SoundModelVoice` {#symbol-soundmodelvoice-soundmodelvoice}

```cpp
SoundModelVoice();
```

Construct an instance; prepare it before processing when the API requires preparation.

### `SoundModelVoice::~SoundModelVoice` {#symbol-soundmodelvoice-soundmodelvoice-2}

```cpp
~SoundModelVoice();
```

Destroy only when no processing or borrowed users remain; destruction may release storage.

### `SoundModelVoice::SoundModelVoice` {#symbol-soundmodelvoice-soundmodelvoice-3}

```cpp
SoundModelVoice(SoundModelVoice&&) noexcept;
```

Construct an instance; prepare it before processing when the API requires preparation.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `SoundModelVoice &&` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

### `SoundModelVoice::operator=` {#symbol-soundmodelvoice-operator}

```cpp
SoundModelVoice& operator=(SoundModelVoice&&) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `SoundModelVoice &&` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

Return: `SoundModelVoice &` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `SoundModelVoice::prepare` {#symbol-soundmodelvoice-prepare}

```cpp
Status prepare(double sampleRate, const SoundModelVoiceConfig& = {}, CpuBackend = CpuBackend::automatic) noexcept;
```

Prepare outside the audio callback; check Status before using the new configuration.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sampleRate` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `argument 2` | `const SoundModelVoiceConfig &` | `{}` | Value/configuration in the declared type; apply the linked module contract. |
| `argument 3` | `CpuBackend` | `CpuBackend::automatic` | Compiled CPU/OS-supported kernel choice; automatic selects during preparation. |

Return: `Status` — Check Status; ok reports success.

### `SoundModelVoice::start` {#symbol-soundmodelvoice-start}

```cpp
Status start(const SoundModel&, const SoundModelSettings&, double note, double velocity) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const SoundModel &` | — | Value/configuration in the declared type; apply the linked module contract. |
| `argument 2` | `const SoundModelSettings &` | — | Value/configuration in the declared type; apply the linked module contract. |
| `note` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `velocity` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `SoundModelVoice::release` {#symbol-soundmodelvoice-release}

```cpp
void release() noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

### `SoundModelVoice::setSettings` {#symbol-soundmodelvoice-setsettings}

```cpp
Status setSettings(const SoundModelSettings&) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const SoundModelSettings &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `SoundModelVoice::setModel` {#symbol-soundmodelvoice-setmodel}

```cpp
void setModel(const SoundModel&) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const SoundModel &` | — | Value/configuration in the declared type; apply the linked module contract. |

### `SoundModelVoice::setPitchRatio` {#symbol-soundmodelvoice-setpitchratio}

```cpp
Status setPitchRatio(double) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `SoundModelVoice::setPartialLimit` {#symbol-soundmodelvoice-setpartiallimit}

```cpp
void setPartialLimit(std::size_t) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `std::size_t` | — | Value/configuration in the declared type; apply the linked module contract. |

### `SoundModelVoice::render` {#symbol-soundmodelvoice-render}

```cpp
template <Sample T> requires(!std::is_const_v<T>) [[nodiscard]] Status render(AudioBlock<T> output) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `output` | `AudioBlock<T>` | — | Borrowed planar audio view; its sample constness determines writable access. |

Return: `Status` — Check Status; ok reports success.

### `SoundModelVoice::active` {#symbol-soundmodelvoice-active}

```cpp
bool active() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `bool` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `SoundModelVoice::reset` {#symbol-soundmodelvoice-reset}

```cpp
void reset() noexcept;
```

Clear/restart signal history while retaining prepared storage; parameters and transition behavior follow the module contract.
