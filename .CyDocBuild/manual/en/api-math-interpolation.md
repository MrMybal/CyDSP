---
id: api-math-interpolation
title: Interpolation
description: Linear, Lagrange and Catmull–Rom curves shared by the delay readers.
section: API reference
kind: api
order: 1124
revision: 1
parent: api-math
symbol: cydsp::interpolateLinear
---

Linear, Lagrange and Catmull–Rom curves shared by the delay readers.

## Include {#include}

```cpp
#include <cydsp/math/Interpolation.h>
```

[Usage and contracts](doc:delay) · [Common processing rules](doc:contracts)

## `interpolateLinear` {#symbol-interpolatelinear}

```cpp
CYDSP_ALWAYS_INLINE constexpr double interpolateLinear(double b, double c, double t) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `b` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `c` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `t` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `interpolateLagrange` {#symbol-interpolatelagrange}

```cpp
CYDSP_ALWAYS_INLINE constexpr double interpolateLagrange(double a, double b, double c, double d, double t) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `a` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `b` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `c` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `d` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `t` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `interpolateCatmullRom` {#symbol-interpolatecatmullrom}

```cpp
CYDSP_ALWAYS_INLINE constexpr double interpolateCatmullRom(double a, double b, double c, double d, double t) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `a` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `b` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `c` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `d` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `t` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.
