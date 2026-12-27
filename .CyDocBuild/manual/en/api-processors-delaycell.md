---
id: api-processors-delaycell
title: DelayCell
description: Per-sample delay and modulated all-pass on memory of the caller, complete in the header.
section: API reference
kind: api
order: 1144
revision: 1
parent: api-processors
symbol: cydsp::DelayCell
---

Per-sample delay and modulated all-pass on memory of the caller, complete in the header.

## Include {#include}

```cpp
#include <cydsp/processors/DelayCell.h>
```

[Usage and contracts](doc:delay) · [Common processing rules](doc:contracts)

## `DelayState` {#symbol-delaystate}

```cpp
struct DelayState;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `format` | `StateFormat` | — | Value/configuration in the declared type; apply the linked module contract. |
| `frames` | `std::uint64_t` | `0` | Frame count or offset; one frame contains one sample per channel. |

## `DelayCell` {#symbol-delaycell}

```cpp
template <Sample T> requires(!std::is_const_v<T>) class DelayCell;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `stateFormat` | `StateFormat` | `{StateKind::delay, statePrecision<T>, 1}` | Value/configuration in the declared type; apply the linked module contract. |

### `DelayCell::memoryFrames` {#symbol-delaycell-memoryframes}

```cpp
static constexpr std::size_t memoryFrames(std::size_t maximumAge) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `maximumAge` | `std::size_t` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `std::size_t` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `DelayCell::attach` {#symbol-delaycell-attach}

```cpp
constexpr Status attach(std::span<T> memory) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `memory` | `std::span<T>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |

Return: `Status` — Check Status; ok reports success.

### `DelayCell::capacity` {#symbol-delaycell-capacity}

```cpp
constexpr std::size_t capacity() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `std::size_t` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `DelayCell::push` {#symbol-delaycell-push}

```cpp
CYDSP_ALWAYS_INLINE constexpr void push(T input) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `input` | `T` | — | Value/configuration in the declared type; apply the linked module contract. |

### `DelayCell::read` {#symbol-delaycell-read}

```cpp
CYDSP_ALWAYS_INLINE constexpr T read(std::size_t age) const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `age` | `std::size_t` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `T` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `DelayCell::readLinear` {#symbol-delaycell-readlinear}

```cpp
CYDSP_ALWAYS_INLINE constexpr T readLinear(double age) const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `age` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `T` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `DelayCell::readCubic` {#symbol-delaycell-readcubic}

```cpp
CYDSP_ALWAYS_INLINE constexpr T readCubic(double age) const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `age` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `T` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `DelayCell::readLagrange` {#symbol-delaycell-readlagrange}

```cpp
CYDSP_ALWAYS_INLINE constexpr T readLagrange(double age) const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `age` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `T` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `DelayCell::reset` {#symbol-delaycell-reset}

```cpp
constexpr void reset() noexcept;
```

Clear/restart signal history while retaining prepared storage; parameters and transition behavior follow the module contract.

### `DelayCell::saveState` {#symbol-delaycell-savestate}

```cpp
constexpr Status saveState(DelayState& state, std::span<T> samples) const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `state` | `DelayState &` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |
| `samples` | `std::span<T>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |

Return: `Status` — Check Status; ok reports success.

### `DelayCell::restoreState` {#symbol-delaycell-restorestate}

```cpp
constexpr Status restoreState(const DelayState& state, std::span<const T> samples) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `state` | `const DelayState &` | — | Value/configuration in the declared type; apply the linked module contract. |
| `samples` | `std::span<const T>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |

Return: `Status` — Check Status; ok reports success.

## `AllPassCell` {#symbol-allpasscell}

```cpp
template <Sample T> requires(!std::is_const_v<T>) class AllPassCell;
```

### `AllPassCell::memoryFrames` {#symbol-allpasscell-memoryframes}

```cpp
static constexpr std::size_t memoryFrames(std::size_t maximumDelay) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `maximumDelay` | `std::size_t` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `std::size_t` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `AllPassCell::attach` {#symbol-allpasscell-attach}

```cpp
constexpr Status attach(std::span<T> memory) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `memory` | `std::span<T>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |

Return: `Status` — Check Status; ok reports success.

### `AllPassCell::next` {#symbol-allpasscell-next}

```cpp
CYDSP_ALWAYS_INLINE constexpr T next(T input, std::size_t delay, double feedback) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `input` | `T` | — | Value/configuration in the declared type; apply the linked module contract. |
| `delay` | `std::size_t` | — | Value/configuration in the declared type; apply the linked module contract. |
| `feedback` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `T` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `AllPassCell::nextLinear` {#symbol-allpasscell-nextlinear}

```cpp
CYDSP_ALWAYS_INLINE constexpr T nextLinear(T input, double delay, double feedback) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `input` | `T` | — | Value/configuration in the declared type; apply the linked module contract. |
| `delay` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `feedback` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `T` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `AllPassCell::nextCubic` {#symbol-allpasscell-nextcubic}

```cpp
CYDSP_ALWAYS_INLINE constexpr T nextCubic(T input, double delay, double feedback) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `input` | `T` | — | Value/configuration in the declared type; apply the linked module contract. |
| `delay` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `feedback` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `T` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `AllPassCell::line` {#symbol-allpasscell-line}

```cpp
constexpr DelayCell<T>& line() noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `DelayCell<T> &` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `AllPassCell::line` {#symbol-allpasscell-line-2}

```cpp
constexpr const DelayCell<T>& line() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `const DelayCell<T> &` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `AllPassCell::reset` {#symbol-allpasscell-reset}

```cpp
constexpr void reset() noexcept;
```

Clear/restart signal history while retaining prepared storage; parameters and transition behavior follow the module contract.
