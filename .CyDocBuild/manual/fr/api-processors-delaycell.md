---
id: api-processors-delaycell
title: DelayCell
description: Retard par échantillon et passe-tout modulé sur la mémoire de l’appelant, complets dans l’en-tête.
section: Référence API
kind: api
order: 1144
sourceRevision: 1
parent: api-processors
symbol: cydsp::DelayCell
---

Retard par échantillon et passe-tout modulé sur la mémoire de l’appelant, complets dans l’en-tête.

## Inclusion {#include}

```cpp
#include <cydsp/processors/DelayCell.h>
```

[Utilisation et contrats](doc:delay) · [Règles communes de traitement](doc:contracts)

## `DelayState` {#symbol-delaystate}

```cpp
struct DelayState;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `format` | `StateFormat` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `frames` | `std::uint64_t` | `0` | Compte ou offset de frames ; une frame contient un échantillon par canal. |

## `DelayCell` {#symbol-delaycell}

```cpp
template <Sample T> requires(!std::is_const_v<T>) class DelayCell;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `stateFormat` | `StateFormat` | `{StateKind::delay, statePrecision<T>, 1}` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

### `DelayCell::memoryFrames` {#symbol-delaycell-memoryframes}

```cpp
static constexpr std::size_t memoryFrames(std::size_t maximumAge) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `maximumAge` | `std::size_t` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `std::size_t` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `DelayCell::attach` {#symbol-delaycell-attach}

```cpp
constexpr Status attach(std::span<T> memory) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `memory` | `std::span<T>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `DelayCell::capacity` {#symbol-delaycell-capacity}

```cpp
constexpr std::size_t capacity() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `std::size_t` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `DelayCell::push` {#symbol-delaycell-push}

```cpp
CYDSP_ALWAYS_INLINE constexpr void push(T input) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `input` | `T` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

### `DelayCell::read` {#symbol-delaycell-read}

```cpp
CYDSP_ALWAYS_INLINE constexpr T read(std::size_t age) const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `age` | `std::size_t` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `T` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `DelayCell::readLinear` {#symbol-delaycell-readlinear}

```cpp
CYDSP_ALWAYS_INLINE constexpr T readLinear(double age) const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `age` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `T` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `DelayCell::readCubic` {#symbol-delaycell-readcubic}

```cpp
CYDSP_ALWAYS_INLINE constexpr T readCubic(double age) const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `age` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `T` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `DelayCell::readLagrange` {#symbol-delaycell-readlagrange}

```cpp
CYDSP_ALWAYS_INLINE constexpr T readLagrange(double age) const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `age` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `T` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `DelayCell::reset` {#symbol-delaycell-reset}

```cpp
constexpr void reset() noexcept;
```

Effacer/redémarrer l’historique en conservant le stockage préparé ; paramètres et transitions suivent le contrat du module.

### `DelayCell::saveState` {#symbol-delaycell-savestate}

```cpp
constexpr Status saveState(DelayState& state, std::span<T> samples) const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `state` | `DelayState &` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |
| `samples` | `std::span<T>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `DelayCell::restoreState` {#symbol-delaycell-restorestate}

```cpp
constexpr Status restoreState(const DelayState& state, std::span<const T> samples) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `state` | `const DelayState &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `samples` | `std::span<const T>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

## `AllPassCell` {#symbol-allpasscell}

```cpp
template <Sample T> requires(!std::is_const_v<T>) class AllPassCell;
```

### `AllPassCell::memoryFrames` {#symbol-allpasscell-memoryframes}

```cpp
static constexpr std::size_t memoryFrames(std::size_t maximumDelay) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `maximumDelay` | `std::size_t` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `std::size_t` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `AllPassCell::attach` {#symbol-allpasscell-attach}

```cpp
constexpr Status attach(std::span<T> memory) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `memory` | `std::span<T>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `AllPassCell::next` {#symbol-allpasscell-next}

```cpp
CYDSP_ALWAYS_INLINE constexpr T next(T input, std::size_t delay, double feedback) noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `input` | `T` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `delay` | `std::size_t` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `feedback` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `T` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `AllPassCell::nextLinear` {#symbol-allpasscell-nextlinear}

```cpp
CYDSP_ALWAYS_INLINE constexpr T nextLinear(T input, double delay, double feedback) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `input` | `T` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `delay` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `feedback` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `T` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `AllPassCell::nextCubic` {#symbol-allpasscell-nextcubic}

```cpp
CYDSP_ALWAYS_INLINE constexpr T nextCubic(T input, double delay, double feedback) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `input` | `T` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `delay` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `feedback` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `T` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `AllPassCell::line` {#symbol-allpasscell-line}

```cpp
constexpr DelayCell<T>& line() noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `DelayCell<T> &` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `AllPassCell::line` {#symbol-allpasscell-line-2}

```cpp
constexpr const DelayCell<T>& line() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `const DelayCell<T> &` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `AllPassCell::reset` {#symbol-allpasscell-reset}

```cpp
constexpr void reset() noexcept;
```

Effacer/redémarrer l’historique en conservant le stockage préparé ; paramètres et transitions suivent le contrat du module.
