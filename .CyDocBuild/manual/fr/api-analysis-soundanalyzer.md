---
id: api-analysis-soundanalyzer
title: SoundAnalyzer
description: Tempo, premier temps, attaques et tonalité d’un son entier donné par morceaux.
section: Référence API
kind: api
order: 1106
sourceRevision: 1
parent: api-analysis
symbol: cydsp::SoundAnalyzer
---

Tempo, premier temps, attaques et tonalité d’un son entier donné par morceaux.

## Inclusion {#include}

```cpp
#include <cydsp/analysis/SoundAnalyzer.h>
```

[Utilisation et contrats](doc:analysis) · [Règles communes de traitement](doc:contracts)

## `SoundAnalyzerConfig` {#symbol-soundanalyzerconfig}

```cpp
struct SoundAnalyzerConfig;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `minimumBpm` | `double` | `60` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `maximumBpm` | `double` | `200` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

## `SoundAttack` {#symbol-soundattack}

```cpp
struct SoundAttack;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `frame` | `std::uint64_t` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `strength` | `float` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `bass` | `float` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

## `SoundAnalysis` {#symbol-soundanalysis}

```cpp
struct SoundAnalysis;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `bpm` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `firstBeat` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `confidence` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `halfConfidence` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `doubleConfidence` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `hasKey` | `bool` | `false` | Option ou prédicat vrai/faux explicite. |
| `keyMinor` | `bool` | `false` | Option ou prédicat vrai/faux explicite. |
| `keyPitchClass` | `unsigned int` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `keyConfidence` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `tuningCents` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `frames` | `std::uint64_t` | `0` | Compte ou offset de frames ; une frame contient un échantillon par canal. |

## `SoundAnalyzer` {#symbol-soundanalyzer}

```cpp
template <Sample T> requires(!std::is_const_v<T>) class SoundAnalyzer;
```

### `SoundAnalyzer::SoundAnalyzer<T>` {#symbol-soundanalyzer-soundanalyzer-t}

```cpp
SoundAnalyzer();
```

Construire une instance ; la préparer avant traitement lorsque son API exige une préparation.

### `SoundAnalyzer::~SoundAnalyzer<T>` {#symbol-soundanalyzer-soundanalyzer-t-2}

```cpp
~SoundAnalyzer();
```

Détruire seulement après arrêt des traitements/utilisateurs empruntés ; la destruction peut libérer du stockage.

### `SoundAnalyzer::SoundAnalyzer<T>` {#symbol-soundanalyzer-soundanalyzer-t-3}

```cpp
SoundAnalyzer(SoundAnalyzer&&) noexcept;
```

Construire une instance ; la préparer avant traitement lorsque son API exige une préparation.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `SoundAnalyzer<T> &&` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

### `SoundAnalyzer::operator=` {#symbol-soundanalyzer-operator}

```cpp
SoundAnalyzer& operator=(SoundAnalyzer&&) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `SoundAnalyzer<T> &&` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

Retour : `SoundAnalyzer<T> &` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `SoundAnalyzer::prepare` {#symbol-soundanalyzer-prepare}

```cpp
Status prepare(const ProcessSpec&, std::uint64_t maximumFrames, const SoundAnalyzerConfig& = {}, CpuBackend = CpuBackend::automatic) noexcept;
```

Préparer hors callback audio ; vérifier Status avant d’utiliser la nouvelle configuration.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `const ProcessSpec &` | — | Taux, bloc maximal et nombre de canaux préparés. |
| `maximumFrames` | `std::uint64_t` | — | Compte ou offset de frames ; une frame contient un échantillon par canal. |
| `argument 3` | `const SoundAnalyzerConfig &` | `{}` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `argument 4` | `CpuBackend` | `CpuBackend::automatic` | Choix de noyaux compilés disponibles pour CPU/OS ; sélection automatique à la préparation. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `SoundAnalyzer::process` {#symbol-soundanalyzer-process}

```cpp
Status process(AudioBlock<const T>) noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `AudioBlock<const T>` | — | Audio planaire emprunté en lecture seule ; conserver échantillons et tableau de pointeurs. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `SoundAnalyzer::analyze` {#symbol-soundanalyzer-analyze}

```cpp
Status analyze(SoundAnalysis& result, const std::atomic<bool>* cancel = nullptr) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `result` | `SoundAnalysis &` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |
| `cancel` | `const std::atomic<bool> *` | `nullptr` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `SoundAnalyzer::attacks` {#symbol-soundanalyzer-attacks}

```cpp
std::span<const SoundAttack> attacks() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `std::span<const SoundAttack>` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `SoundAnalyzer::reset` {#symbol-soundanalyzer-reset}

```cpp
void reset() noexcept;
```

Effacer/redémarrer l’historique en conservant le stockage préparé ; paramètres et transitions suivent le contrat du module.

### `SoundAnalyzer::backend` {#symbol-soundanalyzer-backend}

```cpp
CpuBackend backend() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `CpuBackend` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.
