---
id: api-processors-phasewaveforms
title: PhaseWaveforms
description: Stateless sine, triangle, PolyBLEP saw and pulse for a phase owned by the caller.
section: API reference
kind: api
order: 1157
revision: 1
parent: api-processors
symbol: cydsp::wrapPhase
---

Stateless sine, triangle, PolyBLEP saw and pulse for a phase owned by the caller.

## Include {#include}

```cpp
#include <cydsp/processors/PhaseWaveforms.h>
```

[Usage and contracts](doc:synthesis) · [Common processing rules](doc:contracts)

## `wrapPhase` {#symbol-wrapphase}

```cpp
CYDSP_ALWAYS_INLINE constexpr double wrapPhase(double phase) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `phase` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `isPhaseIncrement` {#symbol-isphaseincrement}

```cpp
constexpr bool isPhaseIncrement(double increment) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `increment` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `bool` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `polyBlep` {#symbol-polyblep}

```cpp
CYDSP_ALWAYS_INLINE double polyBlep(double phase, double increment) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `phase` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `increment` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `sineAtPhase` {#symbol-sineatphase}

```cpp
CYDSP_ALWAYS_INLINE double sineAtPhase(double phase) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `phase` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `triangleAtPhase` {#symbol-triangleatphase}

```cpp
CYDSP_ALWAYS_INLINE double triangleAtPhase(double phase) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `phase` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `wrappedSaw` {#symbol-wrappedsaw}

```cpp
CYDSP_ALWAYS_INLINE double wrappedSaw(double phase, double increment) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `phase` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `increment` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `sawAtPhase` {#symbol-sawatphase}

```cpp
CYDSP_ALWAYS_INLINE double sawAtPhase(double phase, double increment) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `phase` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `increment` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `centeredPulseAtPhase` {#symbol-centeredpulseatphase}

```cpp
CYDSP_ALWAYS_INLINE double centeredPulseAtPhase(double phase, double increment, double width) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `phase` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `increment` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `width` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `pulseAtPhase` {#symbol-pulseatphase}

```cpp
CYDSP_ALWAYS_INLINE double pulseAtPhase(double phase, double increment, double width) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `phase` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `increment` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `width` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.
