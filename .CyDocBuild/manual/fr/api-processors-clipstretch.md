---
id: api-processors-clipstretch
title: ClipStretch
description: Étirement en flux de batteries et de textures suivant une courbe de vitesse et de hauteur.
section: Référence API
kind: api
order: 1141
sourceRevision: 1
parent: api-processors
symbol: cydsp::ClipStretch
---

Étirement en flux de batteries et de textures suivant une courbe de vitesse et de hauteur.

## Inclusion {#include}

```cpp
#include <cydsp/processors/ClipStretch.h>
```

[Utilisation et contrats](doc:playback) · [Règles communes de traitement](doc:contracts)

## `ClipStretchMode` {#symbol-clipstretchmode}

```cpp
enum class ClipStretchMode { beats, texture };
```

## `StretchPoint` {#symbol-stretchpoint}

```cpp
struct StretchPoint;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `sourceFrame` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `pitchSemitones` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

## `StretchTimeline` {#symbol-stretchtimeline}

```cpp
struct StretchTimeline;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `context` | `const void *` | `nullptr` | Contexte de callback emprunté ; l’application possède durée de vie et synchronisation. |
| `at` | `StretchPoint (*)(const void *, double) noexcept` | `nullptr` | Contexte de callback emprunté ; l’application possède durée de vie et synchronisation. |

## `StretchAnchor` {#symbol-stretchanchor}

```cpp
struct StretchAnchor;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `outputFrame` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `sourceFrame` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `pitchSemitones` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

## `StretchAnchors` {#symbol-stretchanchors}

```cpp
class StretchAnchors;
```

### `StretchAnchors::prepare` {#symbol-stretchanchors-prepare}

```cpp
Status prepare(std::span<const StretchAnchor>) noexcept;
```

Préparer hors callback audio ; vérifier Status avant d’utiliser la nouvelle configuration.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `std::span<const StretchAnchor>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `StretchAnchors::at` {#symbol-stretchanchors-at}

```cpp
StretchPoint at(double outputFrame) const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `outputFrame` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `StretchPoint` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `StretchAnchors::timeline` {#symbol-stretchanchors-timeline}

```cpp
StretchTimeline timeline() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `StretchTimeline` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `ClipStretchConfig` {#symbol-clipstretchconfig}

```cpp
struct ClipStretchConfig;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `mode` | `ClipStretchMode` | `ClipStretchMode::beats` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `minimumSpeed` | `double` | `0.25` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `maximumSpeed` | `double` | `4` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `maximumPitchSemitones` | `double` | `12` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `transitionFrames` | `std::size_t` | `64` | Compte ou offset de frames ; une frame contient un échantillon par canal. |

## `ClipStretch` {#symbol-clipstretch}

```cpp
template <Sample T> requires(!std::is_const_v<T>) class ClipStretch;
```

### `ClipStretch::ClipStretch<T>` {#symbol-clipstretch-clipstretch-t}

```cpp
ClipStretch();
```

Construire une instance ; la préparer avant traitement lorsque son API exige une préparation.

### `ClipStretch::~ClipStretch<T>` {#symbol-clipstretch-clipstretch-t-2}

```cpp
~ClipStretch();
```

Détruire seulement après arrêt des traitements/utilisateurs empruntés ; la destruction peut libérer du stockage.

### `ClipStretch::ClipStretch<T>` {#symbol-clipstretch-clipstretch-t-3}

```cpp
ClipStretch(ClipStretch&&) noexcept;
```

Construire une instance ; la préparer avant traitement lorsque son API exige une préparation.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `ClipStretch<T> &&` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

### `ClipStretch::operator=` {#symbol-clipstretch-operator}

```cpp
ClipStretch& operator=(ClipStretch&&) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `ClipStretch<T> &&` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

Retour : `ClipStretch<T> &` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `ClipStretch::prepare` {#symbol-clipstretch-prepare}

```cpp
Status prepare(const ProcessSpec& input, std::size_t maximumOutputFrames, const ClipStretchConfig& = {}, CpuBackend = CpuBackend::automatic) noexcept;
```

Préparer hors callback audio ; vérifier Status avant d’utiliser la nouvelle configuration.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `input` | `const ProcessSpec &` | — | Taux, bloc maximal et nombre de canaux préparés. |
| `maximumOutputFrames` | `std::size_t` | — | Compte ou offset de frames ; une frame contient un échantillon par canal. |
| `argument 3` | `const ClipStretchConfig &` | `{}` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `argument 4` | `CpuBackend` | `CpuBackend::automatic` | Choix de noyaux compilés disponibles pour CPU/OS ; sélection automatique à la préparation. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `ClipStretch::prime` {#symbol-clipstretch-prime}

```cpp
Status prime(AudioBlock<const T> history, const StretchTimeline&, std::uint64_t outputFirst) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `history` | `AudioBlock<const T>` | — | Audio planaire emprunté en lecture seule ; conserver échantillons et tableau de pointeurs. |
| `argument 2` | `const StretchTimeline &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `outputFirst` | `std::uint64_t` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `ClipStretch::process` {#symbol-clipstretch-process}

```cpp
Status process(AudioBlock<const T> input, AudioBlock<T> output, const StretchTimeline&) noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `input` | `AudioBlock<const T>` | — | Audio planaire emprunté en lecture seule ; conserver échantillons et tableau de pointeurs. |
| `output` | `AudioBlock<T>` | — | Vue audio planaire empruntée ; la constance des échantillons détermine l’accès en écriture. |
| `argument 3` | `const StretchTimeline &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `ClipStretch::inputNeeded` {#symbol-clipstretch-inputneeded}

```cpp
double inputNeeded(const StretchTimeline&, std::uint64_t outputEnd) const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `const StretchTimeline &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `outputEnd` | `std::uint64_t` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `ClipStretch::inputLatency` {#symbol-clipstretch-inputlatency}

```cpp
std::size_t inputLatency() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `std::size_t` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `ClipStretch::outputLatency` {#symbol-clipstretch-outputlatency}

```cpp
std::size_t outputLatency() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `std::size_t` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `ClipStretch::nextInputFrame` {#symbol-clipstretch-nextinputframe}

```cpp
std::int64_t nextInputFrame() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `std::int64_t` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `ClipStretch::nextOutputFrame` {#symbol-clipstretch-nextoutputframe}

```cpp
std::uint64_t nextOutputFrame() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `std::uint64_t` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `ClipStretch::reset` {#symbol-clipstretch-reset}

```cpp
void reset() noexcept;
```

Effacer/redémarrer l’historique en conservant le stockage préparé ; paramètres et transitions suivent le contrat du module.

### `ClipStretch::backend` {#symbol-clipstretch-backend}

```cpp
CpuBackend backend() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `CpuBackend` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.
