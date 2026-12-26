---
id: api-processors-phasewaveforms
title: PhaseWaveforms
description: Sinus, triangle, scie et impulsion PolyBLEP sans état, pour une phase gérée par l’appelant.
section: Référence API
kind: api
order: 1157
sourceRevision: 1
parent: api-processors
symbol: cydsp::wrapPhase
---

Sinus, triangle, scie et impulsion PolyBLEP sans état, pour une phase gérée par l’appelant.

## Inclusion {#include}

```cpp
#include <cydsp/processors/PhaseWaveforms.h>
```

[Utilisation et contrats](doc:synthesis) · [Règles communes de traitement](doc:contracts)

## `wrapPhase` {#symbol-wrapphase}

```cpp
CYDSP_ALWAYS_INLINE constexpr double wrapPhase(double phase) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `phase` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `isPhaseIncrement` {#symbol-isphaseincrement}

```cpp
constexpr bool isPhaseIncrement(double increment) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `increment` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `bool` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `polyBlep` {#symbol-polyblep}

```cpp
CYDSP_ALWAYS_INLINE double polyBlep(double phase, double increment) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `phase` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `increment` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `sineAtPhase` {#symbol-sineatphase}

```cpp
CYDSP_ALWAYS_INLINE double sineAtPhase(double phase) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `phase` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `triangleAtPhase` {#symbol-triangleatphase}

```cpp
CYDSP_ALWAYS_INLINE double triangleAtPhase(double phase) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `phase` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `wrappedSaw` {#symbol-wrappedsaw}

```cpp
CYDSP_ALWAYS_INLINE double wrappedSaw(double phase, double increment) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `phase` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `increment` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `sawAtPhase` {#symbol-sawatphase}

```cpp
CYDSP_ALWAYS_INLINE double sawAtPhase(double phase, double increment) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `phase` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `increment` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `centeredPulseAtPhase` {#symbol-centeredpulseatphase}

```cpp
CYDSP_ALWAYS_INLINE double centeredPulseAtPhase(double phase, double increment, double width) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `phase` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `increment` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `width` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `pulseAtPhase` {#symbol-pulseatphase}

```cpp
CYDSP_ALWAYS_INLINE double pulseAtPhase(double phase, double increment, double width) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `phase` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `increment` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `width` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.
