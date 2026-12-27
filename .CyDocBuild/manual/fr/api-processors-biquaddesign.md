---
id: api-processors-biquaddesign
title: BiquadDesign
description: Conceptions biquad, paramétrique et shelving complètes dans l’en-tête, utilisables sans la bibliothèque.
section: Référence API
kind: api
order: 1138
sourceRevision: 1
parent: api-processors
symbol: cydsp::BiquadType
---

Conceptions biquad, paramétrique et shelving complètes dans l’en-tête, utilisables sans la bibliothèque.

## Inclusion {#include}

```cpp
#include <cydsp/processors/BiquadDesign.h>
```

[Utilisation et contrats](doc:filters) · [Règles communes de traitement](doc:contracts)

## `BiquadType` {#symbol-biquadtype}

```cpp
enum class BiquadType { lowPass, highPass, bandPass, notch, allPass };
```

## `BiquadCoefficients` {#symbol-biquadcoefficients}

```cpp
struct BiquadCoefficients;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `b0` | `double` | `1` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `b1` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `b2` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `a1` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `a2` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

### `BiquadCoefficients::isStable` {#symbol-biquadcoefficients-isstable}

```cpp
constexpr bool isStable() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `bool` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `designBiquad` {#symbol-designbiquad}

```cpp
CYDSP_ALWAYS_INLINE Status designBiquad(BiquadType type, double sampleRate, double frequency, double q, BiquadCoefficients& result) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `type` | `BiquadType` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `sampleRate` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `frequency` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `q` | `double` | — | Facteur de qualité du filtre positif et fini. |
| `result` | `BiquadCoefficients &` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

## `designPeakingBiquad` {#symbol-designpeakingbiquad}

```cpp
CYDSP_ALWAYS_INLINE Status designPeakingBiquad(double sampleRate, double frequency, double q, double gain, BiquadCoefficients& result) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `sampleRate` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `frequency` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `q` | `double` | — | Facteur de qualité du filtre positif et fini. |
| `gain` | `double` | — | Multiplicateur d’amplitude linéaire ; respecter bornes et loi de mixage du processeur. |
| `result` | `BiquadCoefficients &` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

## `designShelfBiquad` {#symbol-designshelfbiquad}

```cpp
CYDSP_ALWAYS_INLINE Status designShelfBiquad(bool high, double sampleRate, double frequency, double slope, double gain, BiquadCoefficients& result) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `high` | `bool` | — | Option ou prédicat vrai/faux explicite. |
| `sampleRate` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `frequency` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `slope` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `gain` | `double` | — | Multiplicateur d’amplitude linéaire ; respecter bornes et loi de mixage du processeur. |
| `result` | `BiquadCoefficients &` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

## `designResonantShelfBiquad` {#symbol-designresonantshelfbiquad}

```cpp
CYDSP_ALWAYS_INLINE Status designResonantShelfBiquad(bool high, double sampleRate, double frequency, double q, double gain, BiquadCoefficients& result) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `high` | `bool` | — | Option ou prédicat vrai/faux explicite. |
| `sampleRate` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `frequency` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `q` | `double` | — | Facteur de qualité du filtre positif et fini. |
| `gain` | `double` | — | Multiplicateur d’amplitude linéaire ; respecter bornes et loi de mixage du processeur. |
| `result` | `BiquadCoefficients &` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

## `PeakingBiquadDesigner` {#symbol-peakingbiquaddesigner}

```cpp
class PeakingBiquadDesigner;
```

### `PeakingBiquadDesigner::prepare` {#symbol-peakingbiquaddesigner-prepare}

```cpp
CYDSP_ALWAYS_INLINE Status prepare(double sampleRate, double frequencyHz, double q) noexcept;
```

Préparer hors callback audio ; vérifier Status avant d’utiliser la nouvelle configuration.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `sampleRate` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `frequencyHz` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `q` | `double` | — | Facteur de qualité du filtre positif et fini. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `PeakingBiquadDesigner::design` {#symbol-peakingbiquaddesigner-design}

```cpp
CYDSP_ALWAYS_INLINE Status design(double gainDb, BiquadCoefficients&) const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `gainDb` | `double` | — | Niveau logarithmique selon la référence dB indiquée. |
| `argument 2` | `BiquadCoefficients &` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `PeakingBiquadDesigner::designFor` {#symbol-peakingbiquaddesigner-designfor}

```cpp
template <Sample T> [[nodiscard]] Status designFor(double gainDb, BiquadCoefficients& output) const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `gainDb` | `double` | — | Niveau logarithmique selon la référence dB indiquée. |
| `output` | `BiquadCoefficients &` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

## `prepare` {#symbol-prepare}

```cpp
CYDSP_ALWAYS_INLINE Status PeakingBiquadDesigner::prepare(double sampleRate, double frequency, double q) noexcept;
```

Préparer hors callback audio ; vérifier Status avant d’utiliser la nouvelle configuration.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `sampleRate` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `frequency` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `q` | `double` | — | Facteur de qualité du filtre positif et fini. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

## `design` {#symbol-design}

```cpp
CYDSP_ALWAYS_INLINE Status PeakingBiquadDesigner::design(double gain, BiquadCoefficients& result) const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `gain` | `double` | — | Multiplicateur d’amplitude linéaire ; respecter bornes et loi de mixage du processeur. |
| `result` | `BiquadCoefficients &` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

Retour : `Status` — Vérifier Status ; ok indique le succès.
