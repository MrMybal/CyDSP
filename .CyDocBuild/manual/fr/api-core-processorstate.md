---
id: api-core-processorstate
title: ProcessorState
description: Description d’un état de processeur sauvegardé : type, précision et version du format.
section: Référence API
kind: api
order: 1117
sourceRevision: 1
parent: api-core
symbol: cydsp::StateKind
---

Description d’un état de processeur sauvegardé : type, précision et version du format.

## Inclusion {#include}

```cpp
#include <cydsp/core/ProcessorState.h>
```

[Utilisation et contrats](doc:filters) · [Règles communes de traitement](doc:contracts)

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

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `kind` | `StateKind` | `{}` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `precision` | `StatePrecision` | `{}` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `version` | `std::uint32_t` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

## `checkStateFormat` {#symbol-checkstateformat}

```cpp
constexpr Status checkStateFormat(const StateFormat& saved, const StateFormat& expected) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `saved` | `const StateFormat &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `expected` | `const StateFormat &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.
