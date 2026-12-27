---
id: api-neural-densenetwork
title: DenseNetwork
description: Réseau de neurones dense chargé depuis une mémoire contrôlée, calculé par échantillon ou par bloc.
section: Référence API
kind: api
order: 1127
sourceRevision: 1
parent: api-neural
symbol: cydsp::DenseNetwork
---

Réseau de neurones dense chargé depuis une mémoire contrôlée, calculé par échantillon ou par bloc.

## Inclusion {#include}

```cpp
#include <cydsp/neural/DenseNetwork.h>
```

[Utilisation et contrats](doc:neural-networks) · [Règles communes de traitement](doc:contracts)

## `NeuralActivation` {#symbol-neuralactivation}

```cpp
enum class NeuralActivation { linear, relu, leakyRelu, tanh, sigmoid, softsign, silu };
```

## `NeuralNetworkInfo` {#symbol-neuralnetworkinfo}

```cpp
struct NeuralNetworkInfo;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `inputs` | `std::size_t` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `outputs` | `std::size_t` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `layers` | `std::size_t` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `parameters` | `std::size_t` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `multiplications` | `std::size_t` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `activations` | `std::size_t` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `runnerBytes` | `std::size_t` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

## `DenseNetwork` {#symbol-densenetwork}

```cpp
class DenseNetwork;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `formatVersion` | `std::uint32_t` | `1` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `maximumWidth` | `std::size_t` | `4096` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `maximumLayers` | `std::size_t` | `256` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `maximumParameters` | `std::size_t` | `std::size_t{1} << 26` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `maximumValue` | `float` | `1e15f` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

### `DenseNetwork::load` {#symbol-densenetwork-load}

```cpp
static Status load(std::span<const std::byte>, std::shared_ptr<const DenseNetwork>& result) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `std::span<const std::byte>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |
| `result` | `std::shared_ptr<const DenseNetwork> &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `DenseNetwork::info` {#symbol-densenetwork-info}

```cpp
const NeuralNetworkInfo& info() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `const NeuralNetworkInfo &` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `DenseNetworkRunner` {#symbol-densenetworkrunner}

```cpp
class DenseNetworkRunner;
```

### `DenseNetworkRunner::DenseNetworkRunner` {#symbol-densenetworkrunner-densenetworkrunner}

```cpp
DenseNetworkRunner();
```

Construire une instance ; la préparer avant traitement lorsque son API exige une préparation.

### `DenseNetworkRunner::~DenseNetworkRunner` {#symbol-densenetworkrunner-densenetworkrunner-2}

```cpp
~DenseNetworkRunner();
```

Détruire seulement après arrêt des traitements/utilisateurs empruntés ; la destruction peut libérer du stockage.

### `DenseNetworkRunner::DenseNetworkRunner` {#symbol-densenetworkrunner-densenetworkrunner-3}

```cpp
DenseNetworkRunner(DenseNetworkRunner&&) noexcept;
```

Construire une instance ; la préparer avant traitement lorsque son API exige une préparation.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `DenseNetworkRunner &&` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

### `DenseNetworkRunner::operator=` {#symbol-densenetworkrunner-operator}

```cpp
DenseNetworkRunner& operator=(DenseNetworkRunner&&) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `DenseNetworkRunner &&` | — | Référence mutable ; la déclaration et le guide précisent la propriété de sortie/état. |

Retour : `DenseNetworkRunner &` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `DenseNetworkRunner::prepare` {#symbol-densenetworkrunner-prepare}

```cpp
Status prepare(std::shared_ptr<const DenseNetwork>, CpuBackend = CpuBackend::automatic) noexcept;
```

Préparer hors callback audio ; vérifier Status avant d’utiliser la nouvelle configuration.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `std::shared_ptr<const DenseNetwork>` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `argument 2` | `CpuBackend` | `CpuBackend::automatic` | Choix de noyaux compilés disponibles pour CPU/OS ; sélection automatique à la préparation. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `DenseNetworkRunner::process` {#symbol-densenetworkrunner-process}

```cpp
Status process(std::span<const float> inputs, std::span<float> outputs) noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `inputs` | `std::span<const float>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |
| `outputs` | `std::span<float>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `DenseNetworkRunner::process` {#symbol-densenetworkrunner-process-2}

```cpp
Status process(AudioBlock<const float> inputs, AudioBlock<float> outputs) noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `inputs` | `AudioBlock<const float>` | — | Audio planaire emprunté en lecture seule ; conserver échantillons et tableau de pointeurs. |
| `outputs` | `AudioBlock<float>` | — | Vue audio planaire empruntée ; la constance des échantillons détermine l’accès en écriture. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `DenseNetworkRunner::info` {#symbol-densenetworkrunner-info}

```cpp
NeuralNetworkInfo info() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `NeuralNetworkInfo` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `DenseNetworkRunner::backend` {#symbol-densenetworkrunner-backend}

```cpp
CpuBackend backend() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `CpuBackend` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.
