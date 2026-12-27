---
id: api-synthesis-soundmodel
title: SoundModel
description: Modèles partagés de notes enregistrées, et la voix qui les joue.
section: Référence API
kind: api
order: 1200
sourceRevision: 1
parent: api-synthesis
symbol: cydsp::SoundModel
---

Modèles partagés de notes enregistrées, et la voix qui les joue.

## Inclusion {#include}

```cpp
#include <cydsp/synthesis/SoundModel.h>
```

[Utilisation et contrats](doc:sound-models) · [Règles communes de traitement](doc:contracts)

## `SoundModelString` {#symbol-soundmodelstring}

```cpp
struct SoundModelString;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `gain` | `float` | `0.999f` | Multiplicateur d’amplitude linéaire ; respecter bornes et loi de mixage du processeur. |
| `pole` | `float` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `zero` | `float` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `order` | `int` | `1` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `dispersion` | `float` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `stages` | `int` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `dips` | `std::vector<Dip>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `start` | `int` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `excitationDb` | `std::vector<float>` | — | Niveau logarithmique selon la référence dB indiquée. |
| `bodyEdges` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `bodyDb` | `std::vector<float>` | — | Niveau logarithmique selon la référence dB indiquée. |

### `SoundModelString::Dip` {#symbol-soundmodelstring-dip}

```cpp
struct Dip;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `hz` | `float` | `0` | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `q` | `float` | `1` | Facteur de qualité du filtre positif et fini. |
| `db` | `float` | `0` | Niveau logarithmique selon la référence dB indiquée. |

## `SoundModelZone` {#symbol-soundmodelzone}

```cpp
struct SoundModelZone;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `rootNote` | `int` | `60` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `f0` | `float` | `261.63f` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `velocity` | `float` | `0.8f` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `gain` | `float` | `1` | Multiplicateur d’amplitude linéaire ; respecter bornes et loi de mixage du processeur. |
| `frameSeconds` | `float` | `0.01f` | Durée ou position en secondes. |
| `frames` | `int` | `0` | Compte ou offset de frames ; une frame contient un échantillon par canal. |
| `keyFrames` | `std::vector<int>` | — | Compte ou offset de frames ; une frame contient un échantillon par canal. |
| `inharmonicity` | `float` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `ratios` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `onset` | `float` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `string` | `SoundModelString` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `harmonicCount` | `int` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `harmonics` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `bandCount` | `int` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `noiseEdges` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `noise` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `pitchCents` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `stereoFrames` | `std::vector<int>` | — | Compte ou offset de frames ; une frame contient un échantillon par canal. |
| `partialLeft` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `partialRight` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `phaseCos` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `phaseSin` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `noiseLeft` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `noiseRight` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `noiseCoherence` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `headLeft` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `headRight` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `headPhase` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `headRate` | `float` | `48000` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `headFade` | `int` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `attack` | `std::vector<float>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `attackRate` | `float` | `48000` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `attackGain` | `float` | `1` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `loopStart` | `int` | `-1` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `loopEnd` | `int` | `-1` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `release` | `int` | `-1` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

## `SoundModel` {#symbol-soundmodel}

```cpp
class SoundModel;
```

### `SoundModel::create` {#symbol-soundmodel-create}

```cpp
static Status create(std::vector<SoundModelZone> zones, std::shared_ptr<const SoundModel>& result) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `zones` | `std::vector<SoundModelZone>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `result` | `std::shared_ptr<const SoundModel> &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `SoundModel::zones` {#symbol-soundmodel-zones}

```cpp
std::span<const SoundModelZone> zones() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `std::span<const SoundModelZone>` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `SoundModel::partials` {#symbol-soundmodel-partials}

```cpp
std::size_t partials() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `std::size_t` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `SoundModelSettings` {#symbol-soundmodelsettings}

```cpp
struct SoundModelSettings;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `harmonics` | `float` | `1` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `noise` | `float` | `1` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `attack` | `float` | `1` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `brightness` | `float` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `formant` | `float` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `inharmonicity` | `float` | `1` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `pitchCurve` | `float` | `1` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `speed` | `float` | `1` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `releaseSeconds` | `float` | `-1` | Durée ou position en secondes. |
| `noisePitch` | `float` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `attackPitch` | `float` | `1` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `velocityDb` | `float` | `24` | Niveau logarithmique selon la référence dB indiquée. |
| `velocityBrightness` | `float` | `3` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

## `SoundModelVoiceConfig` {#symbol-soundmodelvoiceconfig}

```cpp
struct SoundModelVoiceConfig;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `maximumPartials` | `std::size_t` | `96` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `seed` | `std::uint32_t` | `0` | Graine aléatoire déterministe par instance. |

## `SoundModelVoice` {#symbol-soundmodelvoice}

```cpp
class SoundModelVoice;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `controlFrames` | `std::size_t` | `32` | Compte ou offset de frames ; une frame contient un échantillon par canal. |

### `SoundModelVoice::SoundModelVoice` {#symbol-soundmodelvoice-soundmodelvoice}

```cpp
SoundModelVoice();
```

Construire une instance ; la préparer avant traitement lorsque son API exige une préparation.

### `SoundModelVoice::~SoundModelVoice` {#symbol-soundmodelvoice-soundmodelvoice-2}

```cpp
~SoundModelVoice();
```

Détruire seulement après arrêt des traitements/utilisateurs empruntés ; la destruction peut libérer du stockage.

### `SoundModelVoice::SoundModelVoice` {#symbol-soundmodelvoice-soundmodelvoice-3}

```cpp
SoundModelVoice(SoundModelVoice&&) noexcept;
```

Construire une instance ; la préparer avant traitement lorsque son API exige une préparation.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `SoundModelVoice &&` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

### `SoundModelVoice::operator=` {#symbol-soundmodelvoice-operator}

```cpp
SoundModelVoice& operator=(SoundModelVoice&&) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `SoundModelVoice &&` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

Retour : `SoundModelVoice &` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `SoundModelVoice::prepare` {#symbol-soundmodelvoice-prepare}

```cpp
Status prepare(double sampleRate, const SoundModelVoiceConfig& = {}, CpuBackend = CpuBackend::automatic) noexcept;
```

Préparer hors callback audio ; vérifier Status avant d’utiliser la nouvelle configuration.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `sampleRate` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `argument 2` | `const SoundModelVoiceConfig &` | `{}` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `argument 3` | `CpuBackend` | `CpuBackend::automatic` | Choix de noyaux compilés disponibles pour CPU/OS ; sélection automatique à la préparation. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `SoundModelVoice::start` {#symbol-soundmodelvoice-start}

```cpp
Status start(const SoundModel&, const SoundModelSettings&, double note, double velocity) noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `const SoundModel &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `argument 2` | `const SoundModelSettings &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `note` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `velocity` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `SoundModelVoice::release` {#symbol-soundmodelvoice-release}

```cpp
void release() noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

### `SoundModelVoice::setSettings` {#symbol-soundmodelvoice-setsettings}

```cpp
Status setSettings(const SoundModelSettings&) noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `const SoundModelSettings &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `SoundModelVoice::setModel` {#symbol-soundmodelvoice-setmodel}

```cpp
void setModel(const SoundModel&) noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `const SoundModel &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

### `SoundModelVoice::setPitchRatio` {#symbol-soundmodelvoice-setpitchratio}

```cpp
Status setPitchRatio(double) noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `SoundModelVoice::setPartialLimit` {#symbol-soundmodelvoice-setpartiallimit}

```cpp
void setPartialLimit(std::size_t) noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `std::size_t` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

### `SoundModelVoice::render` {#symbol-soundmodelvoice-render}

```cpp
template <Sample T> requires(!std::is_const_v<T>) [[nodiscard]] Status render(AudioBlock<T> output) noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `output` | `AudioBlock<T>` | — | Vue audio planaire empruntée ; la constance des échantillons détermine l’accès en écriture. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `SoundModelVoice::active` {#symbol-soundmodelvoice-active}

```cpp
bool active() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `bool` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `SoundModelVoice::reset` {#symbol-soundmodelvoice-reset}

```cpp
void reset() noexcept;
```

Effacer/redémarrer l’historique en conservant le stockage préparé ; paramètres et transitions suivent le contrat du module.
