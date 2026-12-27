---
id: api-processors-biquaddesign
title: BiquadDesign
description: Biquad, peaking and shelf designs complete in the header, usable without the library.
section: API reference
kind: api
order: 1138
revision: 1
parent: api-processors
symbol: cydsp::BiquadType
---

Biquad, peaking and shelf designs complete in the header, usable without the library.

## Include {#include}

```cpp
#include <cydsp/processors/BiquadDesign.h>
```

[Usage and contracts](doc:filters) · [Common processing rules](doc:contracts)

## `BiquadType` {#symbol-biquadtype}

```cpp
enum class BiquadType { lowPass, highPass, bandPass, notch, allPass };
```

## `BiquadCoefficients` {#symbol-biquadcoefficients}

```cpp
struct BiquadCoefficients;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `b0` | `double` | `1` | Value/configuration in the declared type; apply the linked module contract. |
| `b1` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `b2` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `a1` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `a2` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |

### `BiquadCoefficients::isStable` {#symbol-biquadcoefficients-isstable}

```cpp
constexpr bool isStable() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `bool` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `designBiquad` {#symbol-designbiquad}

```cpp
CYDSP_ALWAYS_INLINE Status designBiquad(BiquadType type, double sampleRate, double frequency, double q, BiquadCoefficients& result) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `type` | `BiquadType` | — | Value/configuration in the declared type; apply the linked module contract. |
| `sampleRate` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `frequency` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `q` | `double` | — | Positive finite filter quality factor. |
| `result` | `BiquadCoefficients &` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

Return: `Status` — Check Status; ok reports success.

## `designPeakingBiquad` {#symbol-designpeakingbiquad}

```cpp
CYDSP_ALWAYS_INLINE Status designPeakingBiquad(double sampleRate, double frequency, double q, double gain, BiquadCoefficients& result) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sampleRate` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `frequency` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `q` | `double` | — | Positive finite filter quality factor. |
| `gain` | `double` | — | Linear amplitude multiplier; follow the processor bounds and mixing law. |
| `result` | `BiquadCoefficients &` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

Return: `Status` — Check Status; ok reports success.

## `designShelfBiquad` {#symbol-designshelfbiquad}

```cpp
CYDSP_ALWAYS_INLINE Status designShelfBiquad(bool high, double sampleRate, double frequency, double slope, double gain, BiquadCoefficients& result) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `high` | `bool` | — | Explicit true/false option or predicate. |
| `sampleRate` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `frequency` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `slope` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `gain` | `double` | — | Linear amplitude multiplier; follow the processor bounds and mixing law. |
| `result` | `BiquadCoefficients &` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

Return: `Status` — Check Status; ok reports success.

## `designResonantShelfBiquad` {#symbol-designresonantshelfbiquad}

```cpp
CYDSP_ALWAYS_INLINE Status designResonantShelfBiquad(bool high, double sampleRate, double frequency, double q, double gain, BiquadCoefficients& result) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `high` | `bool` | — | Explicit true/false option or predicate. |
| `sampleRate` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `frequency` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `q` | `double` | — | Positive finite filter quality factor. |
| `gain` | `double` | — | Linear amplitude multiplier; follow the processor bounds and mixing law. |
| `result` | `BiquadCoefficients &` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

Return: `Status` — Check Status; ok reports success.

## `PeakingBiquadDesigner` {#symbol-peakingbiquaddesigner}

```cpp
class PeakingBiquadDesigner;
```

### `PeakingBiquadDesigner::prepare` {#symbol-peakingbiquaddesigner-prepare}

```cpp
CYDSP_ALWAYS_INLINE Status prepare(double sampleRate, double frequencyHz, double q) noexcept;
```

Prepare outside the audio callback; check Status before using the new configuration.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sampleRate` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `frequencyHz` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `q` | `double` | — | Positive finite filter quality factor. |

Return: `Status` — Check Status; ok reports success.

### `PeakingBiquadDesigner::design` {#symbol-peakingbiquaddesigner-design}

```cpp
CYDSP_ALWAYS_INLINE Status design(double gainDb, BiquadCoefficients&) const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `gainDb` | `double` | — | Logarithmic level in the indicated dB reference. |
| `argument 2` | `BiquadCoefficients &` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

Return: `Status` — Check Status; ok reports success.

### `PeakingBiquadDesigner::designFor` {#symbol-peakingbiquaddesigner-designfor}

```cpp
template <Sample T> [[nodiscard]] Status designFor(double gainDb, BiquadCoefficients& output) const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `gainDb` | `double` | — | Logarithmic level in the indicated dB reference. |
| `output` | `BiquadCoefficients &` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

Return: `Status` — Check Status; ok reports success.

## `prepare` {#symbol-prepare}

```cpp
CYDSP_ALWAYS_INLINE Status PeakingBiquadDesigner::prepare(double sampleRate, double frequency, double q) noexcept;
```

Prepare outside the audio callback; check Status before using the new configuration.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sampleRate` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `frequency` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `q` | `double` | — | Positive finite filter quality factor. |

Return: `Status` — Check Status; ok reports success.

## `design` {#symbol-design}

```cpp
CYDSP_ALWAYS_INLINE Status PeakingBiquadDesigner::design(double gain, BiquadCoefficients& result) const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `gain` | `double` | — | Linear amplitude multiplier; follow the processor bounds and mixing law. |
| `result` | `BiquadCoefficients &` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

Return: `Status` — Check Status; ok reports success.
