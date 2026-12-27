---
id: api-processors-variablespeedplayer
title: VariableSpeedPlayer
description: Lit un son à toute vitesse, marche arrière comprise, avec ou sans maintien de la hauteur.
section: Référence API
kind: api
order: 1179
sourceRevision: 1
parent: api-processors
symbol: cydsp::VariableSpeedPlayer
---

Lit un son à toute vitesse, marche arrière comprise, avec ou sans maintien de la hauteur.

## Inclusion {#include}

```cpp
#include <cydsp/processors/VariableSpeedPlayer.h>
```

[Utilisation et contrats](doc:playback) · [Règles communes de traitement](doc:contracts)

## `WindowReader` {#symbol-windowreader}

```cpp
template <Sample T> struct WindowReader;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `context` | `void *` | `nullptr` | Contexte de callback emprunté ; l’application possède durée de vie et synchronisation. |
| `read` | `Status (*)(void *, std::int64_t, AudioBlock<T>) noexcept` | `nullptr` | Vue audio planaire empruntée ; la constance des échantillons détermine l’accès en écriture. |

## `VariableSpeedConfig` {#symbol-variablespeedconfig}

```cpp
struct VariableSpeedConfig;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `maximumSourceRate` | `double` | `192000` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `maximumSpeed` | `double` | `8` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `transitionFrames` | `std::size_t` | `0` | Compte ou offset de frames ; une frame contient un échantillon par canal. |

## `VariableSpeedPlayer` {#symbol-variablespeedplayer}

```cpp
template <Sample T> requires(!std::is_const_v<T>) class VariableSpeedPlayer;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `slowestKept` | `double` | `0.3` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `fastestKept` | `double` | `3` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

### `VariableSpeedPlayer::VariableSpeedPlayer<T>` {#symbol-variablespeedplayer-variablespeedplayer-t}

```cpp
VariableSpeedPlayer();
```

Construire une instance ; la préparer avant traitement lorsque son API exige une préparation.

### `VariableSpeedPlayer::~VariableSpeedPlayer<T>` {#symbol-variablespeedplayer-variablespeedplayer-t-2}

```cpp
~VariableSpeedPlayer();
```

Détruire seulement après arrêt des traitements/utilisateurs empruntés ; la destruction peut libérer du stockage.

### `VariableSpeedPlayer::VariableSpeedPlayer<T>` {#symbol-variablespeedplayer-variablespeedplayer-t-3}

```cpp
VariableSpeedPlayer(VariableSpeedPlayer&&) noexcept;
```

Construire une instance ; la préparer avant traitement lorsque son API exige une préparation.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `VariableSpeedPlayer<T> &&` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

### `VariableSpeedPlayer::operator=` {#symbol-variablespeedplayer-operator}

```cpp
VariableSpeedPlayer& operator=(VariableSpeedPlayer&&) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `VariableSpeedPlayer<T> &&` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

Retour : `VariableSpeedPlayer<T> &` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `VariableSpeedPlayer::prepare` {#symbol-variablespeedplayer-prepare}

```cpp
Status prepare(const ProcessSpec& output, const VariableSpeedConfig& = {}, CpuBackend = CpuBackend::automatic) noexcept;
```

Préparer hors callback audio ; vérifier Status avant d’utiliser la nouvelle configuration.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `output` | `const ProcessSpec &` | — | Taux, bloc maximal et nombre de canaux préparés. |
| `argument 2` | `const VariableSpeedConfig &` | `{}` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `argument 3` | `CpuBackend` | `CpuBackend::automatic` | Choix de noyaux compilés disponibles pour CPU/OS ; sélection automatique à la préparation. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `VariableSpeedPlayer::setSource` {#symbol-variablespeedplayer-setsource}

```cpp
Status setSource(const WindowReader<T>&, double sourceRate) noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `const WindowReader<T> &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `sourceRate` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `VariableSpeedPlayer::jump` {#symbol-variablespeedplayer-jump}

```cpp
Status jump(double frame) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `frame` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `VariableSpeedPlayer::start` {#symbol-variablespeedplayer-start}

```cpp
Status start(double frame, double speed) noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `frame` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `speed` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `VariableSpeedPlayer::stop` {#symbol-variablespeedplayer-stop}

```cpp
Status stop(double frame) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `frame` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `VariableSpeedPlayer::setLoop` {#symbol-variablespeedplayer-setloop}

```cpp
Status setLoop(double first, double end) noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `first` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `end` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `VariableSpeedPlayer::clearLoop` {#symbol-variablespeedplayer-clearloop}

```cpp
void clearLoop() noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

### `VariableSpeedPlayer::process` {#symbol-variablespeedplayer-process}

```cpp
Status process(double speed, bool keepPitch, AudioBlock<T> output) noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `speed` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `keepPitch` | `bool` | — | Option ou prédicat vrai/faux explicite. |
| `output` | `AudioBlock<T>` | — | Vue audio planaire empruntée ; la constance des échantillons détermine l’accès en écriture. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `VariableSpeedPlayer::position` {#symbol-variablespeedplayer-position}

```cpp
double position() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `VariableSpeedPlayer::speed` {#symbol-variablespeedplayer-speed}

```cpp
double speed() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `VariableSpeedPlayer::reset` {#symbol-variablespeedplayer-reset}

```cpp
void reset() noexcept;
```

Effacer/redémarrer l’historique en conservant le stockage préparé ; paramètres et transitions suivent le contrat du module.

### `VariableSpeedPlayer::backend` {#symbol-variablespeedplayer-backend}

```cpp
CpuBackend backend() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `CpuBackend` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.
