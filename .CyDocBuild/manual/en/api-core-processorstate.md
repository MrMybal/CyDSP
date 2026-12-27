---
id: api-core-processorstate
title: ProcessorState
description: Description of a saved processor state: kind, precision and format version.
section: API reference
kind: api
order: 1117
revision: 1
parent: api-core
symbol: cydsp::StateKind
---

Description of a saved processor state: kind, precision and format version.

## Include {#include}

```cpp
#include <cydsp/core/ProcessorState.h>
```

[Usage and contracts](doc:filters) · [Common processing rules](doc:contracts)

## `StateKind` {#symbol-statekind}

```cpp
enum class StateKind { biquad = 1, exponentialAdsr = 2, delay = 3 };
```

## `StatePrecision` {#symbol-stateprecision}

```cpp
enum class StatePrecision { float32 = 1, float64 = 2 };
```

## `StateFormat` {#symbol-stateformat}

```cpp
struct StateFormat;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `kind` | `StateKind` | `{}` | Value/configuration in the declared type; apply the linked module contract. |
| `precision` | `StatePrecision` | `{}` | Value/configuration in the declared type; apply the linked module contract. |
| `version` | `std::uint32_t` | `0` | Value/configuration in the declared type; apply the linked module contract. |

## `checkStateFormat` {#symbol-checkstateformat}

```cpp
constexpr Status checkStateFormat(const StateFormat& saved, const StateFormat& expected) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `saved` | `const StateFormat &` | — | Value/configuration in the declared type; apply the linked module contract. |
| `expected` | `const StateFormat &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.
