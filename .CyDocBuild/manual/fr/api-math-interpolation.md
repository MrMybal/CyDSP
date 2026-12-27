---
id: api-math-interpolation
title: Interpolation
description: Courbes linéaire, de Lagrange et de Catmull–Rom communes aux lecteurs de retard.
section: Référence API
kind: api
order: 1124
sourceRevision: 1
parent: api-math
symbol: cydsp::interpolateLinear
---

Courbes linéaire, de Lagrange et de Catmull–Rom communes aux lecteurs de retard.

## Inclusion {#include}

```cpp
#include <cydsp/math/Interpolation.h>
```

[Utilisation et contrats](doc:delay) · [Règles communes de traitement](doc:contracts)

## `interpolateLinear` {#symbol-interpolatelinear}

```cpp
CYDSP_ALWAYS_INLINE constexpr double interpolateLinear(double b, double c, double t) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `b` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `c` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `t` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `interpolateLagrange` {#symbol-interpolatelagrange}

```cpp
CYDSP_ALWAYS_INLINE constexpr double interpolateLagrange(double a, double b, double c, double d, double t) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `a` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `b` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `c` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `d` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `t` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `interpolateCatmullRom` {#symbol-interpolatecatmullrom}

```cpp
CYDSP_ALWAYS_INLINE constexpr double interpolateCatmullRom(double a, double b, double c, double d, double t) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `a` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `b` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `c` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `d` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `t` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.
