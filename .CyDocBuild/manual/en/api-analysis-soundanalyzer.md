---
id: api-analysis-soundanalyzer
title: SoundAnalyzer
description: Tempo, first beat, attacks and key of a whole sound given in pieces.
section: API reference
kind: api
order: 1106
revision: 1
parent: api-analysis
symbol: cydsp::SoundAnalyzer
---

Tempo, first beat, attacks and key of a whole sound given in pieces.

## Include {#include}

```cpp
#include <cydsp/analysis/SoundAnalyzer.h>
```

[Usage and contracts](doc:analysis) · [Common processing rules](doc:contracts)

## `SoundAnalyzerConfig` {#symbol-soundanalyzerconfig}

```cpp
struct SoundAnalyzerConfig;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `minimumBpm` | `double` | `60` | Value/configuration in the declared type; apply the linked module contract. |
| `maximumBpm` | `double` | `200` | Value/configuration in the declared type; apply the linked module contract. |

## `SoundAttack` {#symbol-soundattack}

```cpp
struct SoundAttack;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `frame` | `std::uint64_t` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `strength` | `float` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `bass` | `float` | `0` | Value/configuration in the declared type; apply the linked module contract. |

## `SoundAnalysis` {#symbol-soundanalysis}

```cpp
struct SoundAnalysis;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `bpm` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `firstBeat` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `confidence` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `halfConfidence` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `doubleConfidence` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `hasKey` | `bool` | `false` | Explicit true/false option or predicate. |
| `keyMinor` | `bool` | `false` | Explicit true/false option or predicate. |
| `keyPitchClass` | `unsigned int` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `keyConfidence` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `tuningCents` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `frames` | `std::uint64_t` | `0` | Frame count or offset; one frame contains one sample per channel. |

## `SoundAnalyzer` {#symbol-soundanalyzer}

```cpp
template <Sample T> requires(!std::is_const_v<T>) class SoundAnalyzer;
```

### `SoundAnalyzer::SoundAnalyzer<T>` {#symbol-soundanalyzer-soundanalyzer-t}

```cpp
SoundAnalyzer();
```

Construct an instance; prepare it before processing when the API requires preparation.

### `SoundAnalyzer::~SoundAnalyzer<T>` {#symbol-soundanalyzer-soundanalyzer-t-2}

```cpp
~SoundAnalyzer();
```

Destroy only when no processing or borrowed users remain; destruction may release storage.

### `SoundAnalyzer::SoundAnalyzer<T>` {#symbol-soundanalyzer-soundanalyzer-t-3}

```cpp
SoundAnalyzer(SoundAnalyzer&&) noexcept;
```

Construct an instance; prepare it before processing when the API requires preparation.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `SoundAnalyzer<T> &&` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

### `SoundAnalyzer::operator=` {#symbol-soundanalyzer-operator}

```cpp
SoundAnalyzer& operator=(SoundAnalyzer&&) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `SoundAnalyzer<T> &&` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

Return: `SoundAnalyzer<T> &` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `SoundAnalyzer::prepare` {#symbol-soundanalyzer-prepare}

```cpp
Status prepare(const ProcessSpec&, std::uint64_t maximumFrames, const SoundAnalyzerConfig& = {}, CpuBackend = CpuBackend::automatic) noexcept;
```

Prepare outside the audio callback; check Status before using the new configuration.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const ProcessSpec &` | — | Prepared rate, maximum block size and channel count. |
| `maximumFrames` | `std::uint64_t` | — | Frame count or offset; one frame contains one sample per channel. |
| `argument 3` | `const SoundAnalyzerConfig &` | `{}` | Value/configuration in the declared type; apply the linked module contract. |
| `argument 4` | `CpuBackend` | `CpuBackend::automatic` | Compiled CPU/OS-supported kernel choice; automatic selects during preparation. |

Return: `Status` — Check Status; ok reports success.

### `SoundAnalyzer::process` {#symbol-soundanalyzer-process}

```cpp
Status process(AudioBlock<const T>) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `AudioBlock<const T>` | — | Borrowed read-only planar audio; keep samples and pointer table alive. |

Return: `Status` — Check Status; ok reports success.

### `SoundAnalyzer::analyze` {#symbol-soundanalyzer-analyze}

```cpp
Status analyze(SoundAnalysis& result, const std::atomic<bool>* cancel = nullptr) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `result` | `SoundAnalysis &` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |
| `cancel` | `const std::atomic<bool> *` | `nullptr` | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `SoundAnalyzer::attacks` {#symbol-soundanalyzer-attacks}

```cpp
std::span<const SoundAttack> attacks() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `std::span<const SoundAttack>` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `SoundAnalyzer::reset` {#symbol-soundanalyzer-reset}

```cpp
void reset() noexcept;
```

Clear/restart signal history while retaining prepared storage; parameters and transition behavior follow the module contract.

### `SoundAnalyzer::backend` {#symbol-soundanalyzer-backend}

```cpp
CpuBackend backend() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `CpuBackend` — Returned value/view; respect borrowed lifetime and the units named by this API.
