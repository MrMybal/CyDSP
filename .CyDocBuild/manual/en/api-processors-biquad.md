---
id: api-processors-biquad
title: Biquad
description: A prepared multichannel biquad and a cell for sample loops.
section: API reference
kind: api
order: 1135
revision: 2
parent: api-processors
symbol: cydsp::Biquad
---

A prepared multichannel biquad and a cell for sample loops.

## Include {#include}

```cpp
#include <cydsp/processors/Biquad.h>
```

[Usage and contracts](doc:filters) · [Common processing rules](doc:contracts)

Filter designs and coefficients: [BiquadDesign](doc:api-processors-biquaddesign).

## `PreparedBiquad` {#symbol-preparedbiquad}

```cpp
template <Sample T> requires(!std::is_const_v<T>) class PreparedBiquad;
```

### `PreparedBiquad::setCoefficients` {#symbol-preparedbiquad-setcoefficients}

```cpp
constexpr Status setCoefficients(const BiquadCoefficients& value) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `value` | `const BiquadCoefficients &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `PreparedBiquad::coefficients` {#symbol-preparedbiquad-coefficients}

```cpp
constexpr BiquadCoefficients coefficients() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `BiquadCoefficients` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `BiquadState` {#symbol-biquadstate}

```cpp
struct BiquadState;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `format` | `StateFormat` | — | Value/configuration in the declared type; apply the linked module contract. |
| `z1` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `z2` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |

## `BiquadCell` {#symbol-biquadcell}

```cpp
template <Sample T> requires(!std::is_const_v<T>) class BiquadCell;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `stateFormat` | `StateFormat` | `{StateKind::biquad, statePrecision<T>, 1}` | Value/configuration in the declared type; apply the linked module contract. |

### `BiquadCell::next` {#symbol-biquadcell-next}

```cpp
CYDSP_ALWAYS_INLINE constexpr T next(const PreparedBiquad<T>& c, T input) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `c` | `const PreparedBiquad<T> &` | — | Value/configuration in the declared type; apply the linked module contract. |
| `input` | `T` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `T` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `BiquadCell::reset` {#symbol-biquadcell-reset}

```cpp
constexpr void reset() noexcept;
```

Clear/restart signal history while retaining prepared storage; parameters and transition behavior follow the module contract.

### `BiquadCell::saveState` {#symbol-biquadcell-savestate}

```cpp
constexpr BiquadState saveState() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `BiquadState` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `BiquadCell::restoreState` {#symbol-biquadcell-restorestate}

```cpp
constexpr Status restoreState(const BiquadState& state) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `state` | `const BiquadState &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

## `Biquad` {#symbol-biquad}

```cpp
template <Sample T> requires(!std::is_const_v<T>) class Biquad;
```

### `Biquad::Biquad<T>` {#symbol-biquad-biquad-t}

```cpp
Biquad() = default;
```

Construct an instance; prepare it before processing when the API requires preparation.

### `Biquad::Biquad<T>` {#symbol-biquad-biquad-t-2}

```cpp
Biquad(const Biquad&) = delete;
```

This operation is explicitly deleted; do not copy this owning object.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const Biquad<T> &` | — | Value/configuration in the declared type; apply the linked module contract. |

### `Biquad::operator=` {#symbol-biquad-operator}

```cpp
Biquad& operator=(const Biquad&) = delete;
```

This operation is explicitly deleted; do not copy this owning object.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const Biquad<T> &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Biquad<T> &` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `Biquad::Biquad<T>` {#symbol-biquad-biquad-t-3}

```cpp
Biquad(Biquad&& other) noexcept;
```

Construct an instance; prepare it before processing when the API requires preparation.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `other` | `Biquad<T> &&` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

### `Biquad::operator=` {#symbol-biquad-operator-2}

```cpp
Biquad& operator=(Biquad&& other) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `other` | `Biquad<T> &&` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

Return: `Biquad<T> &` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `Biquad::prepare` {#symbol-biquad-prepare}

```cpp
Status prepare(const ProcessSpec&) noexcept;
```

Prepare outside the audio callback; check Status before using the new configuration.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const ProcessSpec &` | — | Prepared rate, maximum block size and channel count. |

Return: `Status` — Check Status; ok reports success.

### `Biquad::reset` {#symbol-biquad-reset}

```cpp
void reset() noexcept;
```

Clear/restart signal history while retaining prepared storage; parameters and transition behavior follow the module contract.

### `Biquad::setCoefficients` {#symbol-biquad-setcoefficients}

```cpp
Status setCoefficients(const BiquadCoefficients&) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const BiquadCoefficients &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `Biquad::process` {#symbol-biquad-process}

```cpp
Status process(AudioBlock<const T>, AudioBlock<T>) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `AudioBlock<const T>` | — | Borrowed read-only planar audio; keep samples and pointer table alive. |
| `argument 2` | `AudioBlock<T>` | — | Borrowed planar audio view; its sample constness determines writable access. |

Return: `Status` — Check Status; ok reports success.

### `Biquad::saveState` {#symbol-biquad-savestate}

```cpp
Status saveState(std::size_t channel, BiquadState&) const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `channel` | `std::size_t` | — | Channel index/count in the declared planar layout. |
| `argument 2` | `BiquadState &` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

Return: `Status` — Check Status; ok reports success.

### `Biquad::restoreState` {#symbol-biquad-restorestate}

```cpp
Status restoreState(std::size_t channel, const BiquadState&) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `channel` | `std::size_t` | — | Channel index/count in the declared planar layout. |
| `argument 2` | `const BiquadState &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

## Choosing coefficients {#designs}

### `BiquadType` {#symbol-biquadtype}

[Choose a filter response](doc:api-processors-biquaddesign#symbol-biquadtype)

### `BiquadCoefficients` {#symbol-biquadcoefficients}

[Inspect the five coefficients](doc:api-processors-biquaddesign#symbol-biquadcoefficients)

### `BiquadCoefficients::isStable` {#symbol-biquadcoefficients-isstable}

[Check pole stability](doc:api-processors-biquaddesign#symbol-biquadcoefficients-isstable)

### `designBiquad` {#symbol-designbiquad}

[Set the frequency and Q](doc:api-processors-biquaddesign#symbol-designbiquad)

### `designPeakingBiquad` {#symbol-designpeakingbiquad}

[Boost or cut a frequency band](doc:api-processors-biquaddesign#symbol-designpeakingbiquad)

### `designShelfBiquad` {#symbol-designshelfbiquad}

[Set a low or high shelf by slope](doc:api-processors-biquaddesign#symbol-designshelfbiquad)

### `PeakingBiquadDesigner` {#symbol-peakingbiquaddesigner}

[Prepare for repeated gain changes](doc:api-processors-biquaddesign#symbol-peakingbiquaddesigner)

### `PeakingBiquadDesigner::prepare` {#symbol-peakingbiquaddesigner-prepare}

[Fix the sample rate, frequency and Q](doc:api-processors-biquaddesign#symbol-peakingbiquaddesigner-prepare)

### `PeakingBiquadDesigner::design` {#symbol-peakingbiquaddesigner-design}

[Compute coefficients for a new gain](doc:api-processors-biquaddesign#symbol-peakingbiquaddesigner-design)

### `PeakingBiquadDesigner::designFor` {#symbol-peakingbiquaddesigner-designfor}

[Check stability at the chosen precision](doc:api-processors-biquaddesign#symbol-peakingbiquaddesigner-designfor)
