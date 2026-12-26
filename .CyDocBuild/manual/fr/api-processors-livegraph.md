---
id: api-processors-livegraph
title: LiveGraph
description: Un graphe dont les nœuds, les connexions et les bus externes changent pendant la lecture.
section: Référence API
kind: api
order: 1152
sourceRevision: 1
parent: api-processors
symbol: cydsp::LiveGraph
---

Un graphe dont les nœuds, les connexions et les bus externes changent pendant la lecture.

## Inclusion {#include}

```cpp
#include <cydsp/processors/LiveGraph.h>
```

[Utilisation et contrats](doc:graphs) · [Règles communes de traitement](doc:contracts)

## `LiveGraphConfig` {#symbol-livegraphconfig}

```cpp
struct LiveGraphConfig;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `graph` | `GraphOptions` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `fadeSeconds` | `double` | `0.020` | Durée ou position en secondes. |
| `closeSeconds` | `double` | `0.008` | Durée ou position en secondes. |
| `settleSeconds` | `double` | `0.010` | Durée ou position en secondes. |
| `openSeconds` | `double` | `0.003` | Durée ou position en secondes. |

## `LiveGraphInput` {#symbol-livegraphinput}

```cpp
template <Sample T> struct LiveGraphInput;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `bus` | `std::uint32_t` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `audio` | `AudioBlock<const T>` | — | Audio planaire emprunté en lecture seule ; conserver échantillons et tableau de pointeurs. |

## `LiveGraphOutput` {#symbol-livegraphoutput}

```cpp
template <Sample T> struct LiveGraphOutput;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `bus` | `std::uint32_t` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `audio` | `AudioBlock<T>` | — | Vue audio planaire empruntée ; la constance des échantillons détermine l’accès en écriture. |

## `LiveGraph` {#symbol-livegraph}

```cpp
template <Sample T> class LiveGraph;
```

### `LiveGraph::LiveGraph<T>` {#symbol-livegraph-livegraph-t}

```cpp
LiveGraph();
```

Construire une instance ; la préparer avant traitement lorsque son API exige une préparation.

### `LiveGraph::~LiveGraph<T>` {#symbol-livegraph-livegraph-t-2}

```cpp
~LiveGraph();
```

Détruire seulement après arrêt des traitements/utilisateurs empruntés ; la destruction peut libérer du stockage.

### `LiveGraph::LiveGraph<T>` {#symbol-livegraph-livegraph-t-3}

```cpp
LiveGraph(LiveGraph&&) noexcept;
```

Construire une instance ; la préparer avant traitement lorsque son API exige une préparation.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `LiveGraph<T> &&` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

### `LiveGraph::operator=` {#symbol-livegraph-operator}

```cpp
LiveGraph& operator=(LiveGraph&&) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `LiveGraph<T> &&` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

Retour : `LiveGraph<T> &` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `LiveGraph::prepare` {#symbol-livegraph-prepare}

```cpp
Status prepare(const ProcessSpec&, const LiveGraphConfig& = {}) noexcept;
```

Préparer hors callback audio ; vérifier Status avant d’utiliser la nouvelle configuration.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `const ProcessSpec &` | — | Taux, bloc maximal et nombre de canaux préparés. |
| `argument 2` | `const LiveGraphConfig &` | `{}` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `LiveGraph::publish` {#symbol-livegraph-publish}

```cpp
Status publish(std::span<const DspBus> inputs, std::span<const DspBus> outputs, std::span<const DspNode<T>>, std::span<const DspConnection>) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `inputs` | `std::span<const DspBus>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |
| `outputs` | `std::span<const DspBus>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |
| `argument 3` | `std::span<const DspNode<T>>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |
| `argument 4` | `std::span<const DspConnection>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `LiveGraph::publishedRevision` {#symbol-livegraph-publishedrevision}

```cpp
std::uint64_t publishedRevision() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `std::uint64_t` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `LiveGraph::settledRevision` {#symbol-livegraph-settledrevision}

```cpp
std::uint64_t settledRevision() const noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

Retour : `std::uint64_t` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `LiveGraph::timing` {#symbol-livegraph-timing}

```cpp
DspTiming timing() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `DspTiming` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `LiveGraph::process` {#symbol-livegraph-process}

```cpp
Status process(std::span<const LiveGraphInput<T>> inputs, std::span<const LiveGraphOutput<T>> outputs) noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `inputs` | `std::span<const LiveGraphInput<T>>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |
| `outputs` | `std::span<const LiveGraphOutput<T>>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `LiveGraph::setGain` {#symbol-livegraph-setgain}

```cpp
Status setGain(const DspConnection& connection, std::size_t rampFrames = 64) noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `connection` | `const DspConnection &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `rampFrames` | `std::size_t` | `64` | Compte ou offset de frames ; une frame contient un échantillon par canal. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `LiveGraph::setBypassed` {#symbol-livegraph-setbypassed}

```cpp
Status setBypassed(std::uint32_t node, bool bypassed, std::size_t fadeFrames = 64) noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `node` | `std::uint32_t` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `bypassed` | `bool` | — | Option ou prédicat vrai/faux explicite. |
| `fadeFrames` | `std::size_t` | `64` | Compte ou offset de frames ; une frame contient un échantillon par canal. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `LiveGraph::reset` {#symbol-livegraph-reset}

```cpp
void reset() noexcept;
```

Effacer/redémarrer l’historique en conservant le stockage préparé ; paramètres et transitions suivent le contrat du module.
