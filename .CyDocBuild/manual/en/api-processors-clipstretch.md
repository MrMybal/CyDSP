---
id: api-processors-clipstretch
title: ClipStretch
description: Streaming stretch of drums and textures along a speed and pitch curve.
section: API reference
kind: api
order: 1141
revision: 1
parent: api-processors
symbol: cydsp::ClipStretch
---

Streaming stretch of drums and textures along a speed and pitch curve.

## Include {#include}

```cpp
#include <cydsp/processors/ClipStretch.h>
```

[Usage and contracts](doc:playback) · [Common processing rules](doc:contracts)

## `ClipStretchMode` {#symbol-clipstretchmode}

```cpp
enum class ClipStretchMode { beats, texture };
```

## `StretchPoint` {#symbol-stretchpoint}

```cpp
struct StretchPoint;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sourceFrame` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `pitchSemitones` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |

## `StretchTimeline` {#symbol-stretchtimeline}

```cpp
struct StretchTimeline;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `context` | `const void *` | `nullptr` | Borrowed callback context; the application owns lifetime and synchronization. |
| `at` | `StretchPoint (*)(const void *, double) noexcept` | `nullptr` | Borrowed callback context; the application owns lifetime and synchronization. |

## `StretchAnchor` {#symbol-stretchanchor}

```cpp
struct StretchAnchor;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `outputFrame` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `sourceFrame` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `pitchSemitones` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |

## `StretchAnchors` {#symbol-stretchanchors}

```cpp
class StretchAnchors;
```

### `StretchAnchors::prepare` {#symbol-stretchanchors-prepare}

```cpp
Status prepare(std::span<const StretchAnchor>) noexcept;
```

Prepare outside the audio callback; check Status before using the new configuration.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `std::span<const StretchAnchor>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |

Return: `Status` — Check Status; ok reports success.

### `StretchAnchors::at` {#symbol-stretchanchors-at}

```cpp
StretchPoint at(double outputFrame) const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `outputFrame` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `StretchPoint` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `StretchAnchors::timeline` {#symbol-stretchanchors-timeline}

```cpp
StretchTimeline timeline() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `StretchTimeline` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `ClipStretchConfig` {#symbol-clipstretchconfig}

```cpp
struct ClipStretchConfig;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mode` | `ClipStretchMode` | `ClipStretchMode::beats` | Value/configuration in the declared type; apply the linked module contract. |
| `minimumSpeed` | `double` | `0.25` | Value/configuration in the declared type; apply the linked module contract. |
| `maximumSpeed` | `double` | `4` | Value/configuration in the declared type; apply the linked module contract. |
| `maximumPitchSemitones` | `double` | `12` | Value/configuration in the declared type; apply the linked module contract. |
| `transitionFrames` | `std::size_t` | `64` | Frame count or offset; one frame contains one sample per channel. |

## `ClipStretch` {#symbol-clipstretch}

```cpp
template <Sample T> requires(!std::is_const_v<T>) class ClipStretch;
```

### `ClipStretch::ClipStretch<T>` {#symbol-clipstretch-clipstretch-t}

```cpp
ClipStretch();
```

Construct an instance; prepare it before processing when the API requires preparation.

### `ClipStretch::~ClipStretch<T>` {#symbol-clipstretch-clipstretch-t-2}

```cpp
~ClipStretch();
```

Destroy only when no processing or borrowed users remain; destruction may release storage.

### `ClipStretch::ClipStretch<T>` {#symbol-clipstretch-clipstretch-t-3}

```cpp
ClipStretch(ClipStretch&&) noexcept;
```

Construct an instance; prepare it before processing when the API requires preparation.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `ClipStretch<T> &&` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

### `ClipStretch::operator=` {#symbol-clipstretch-operator}

```cpp
ClipStretch& operator=(ClipStretch&&) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `ClipStretch<T> &&` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

Return: `ClipStretch<T> &` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `ClipStretch::prepare` {#symbol-clipstretch-prepare}

```cpp
Status prepare(const ProcessSpec& input, std::size_t maximumOutputFrames, const ClipStretchConfig& = {}, CpuBackend = CpuBackend::automatic) noexcept;
```

Prepare outside the audio callback; check Status before using the new configuration.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `input` | `const ProcessSpec &` | — | Prepared rate, maximum block size and channel count. |
| `maximumOutputFrames` | `std::size_t` | — | Frame count or offset; one frame contains one sample per channel. |
| `argument 3` | `const ClipStretchConfig &` | `{}` | Value/configuration in the declared type; apply the linked module contract. |
| `argument 4` | `CpuBackend` | `CpuBackend::automatic` | Compiled CPU/OS-supported kernel choice; automatic selects during preparation. |

Return: `Status` — Check Status; ok reports success.

### `ClipStretch::prime` {#symbol-clipstretch-prime}

```cpp
Status prime(AudioBlock<const T> history, const StretchTimeline&, std::uint64_t outputFirst) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `history` | `AudioBlock<const T>` | — | Borrowed read-only planar audio; keep samples and pointer table alive. |
| `argument 2` | `const StretchTimeline &` | — | Value/configuration in the declared type; apply the linked module contract. |
| `outputFirst` | `std::uint64_t` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `ClipStretch::process` {#symbol-clipstretch-process}

```cpp
Status process(AudioBlock<const T> input, AudioBlock<T> output, const StretchTimeline&) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `input` | `AudioBlock<const T>` | — | Borrowed read-only planar audio; keep samples and pointer table alive. |
| `output` | `AudioBlock<T>` | — | Borrowed planar audio view; its sample constness determines writable access. |
| `argument 3` | `const StretchTimeline &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `ClipStretch::inputNeeded` {#symbol-clipstretch-inputneeded}

```cpp
double inputNeeded(const StretchTimeline&, std::uint64_t outputEnd) const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const StretchTimeline &` | — | Value/configuration in the declared type; apply the linked module contract. |
| `outputEnd` | `std::uint64_t` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `ClipStretch::inputLatency` {#symbol-clipstretch-inputlatency}

```cpp
std::size_t inputLatency() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `std::size_t` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `ClipStretch::outputLatency` {#symbol-clipstretch-outputlatency}

```cpp
std::size_t outputLatency() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `std::size_t` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `ClipStretch::nextInputFrame` {#symbol-clipstretch-nextinputframe}

```cpp
std::int64_t nextInputFrame() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `std::int64_t` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `ClipStretch::nextOutputFrame` {#symbol-clipstretch-nextoutputframe}

```cpp
std::uint64_t nextOutputFrame() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `std::uint64_t` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `ClipStretch::reset` {#symbol-clipstretch-reset}

```cpp
void reset() noexcept;
```

Clear/restart signal history while retaining prepared storage; parameters and transition behavior follow the module contract.

### `ClipStretch::backend` {#symbol-clipstretch-backend}

```cpp
CpuBackend backend() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `CpuBackend` — Returned value/view; respect borrowed lifetime and the units named by this API.
