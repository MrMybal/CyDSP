---
id: neural-networks
title: Petits réseaux de neurones
description: Charger des couches denses entraînées et les calculer en temps réel.
section: Génération sonore
kind: guide
order: 29
sourceRevision: 1
previous: sound-models
next:
parent: synthesis
---

## Charger un réseau {#load}

`DenseNetwork` contient des couches denses, chacune avec une activation : linear, relu, leakyRelu, tanh, sigmoid, softsign ou silu. `load` le lit depuis la mémoire ; votre application lit le fichier. Les couches récurrentes et de convolution ne sont pas disponibles.

Les données portent une version, leur taille et une somme de contrôle. Un fichier tronqué ou abîmé, des tailles incohérentes ou des poids qui ne sont pas des nombres sont refusés, et le réseau précédent reste en place.

```cpp
#include <cydsp/CyDSP.h>
#include <memory>
#include <span>
cydsp::Status loadEffect(std::span<const std::byte> file, cydsp::DenseNetworkRunner& runner) {
    std::shared_ptr<const cydsp::DenseNetwork> network;
    auto status = cydsp::DenseNetwork::load(file, network);
    if (status != cydsp::Status::ok) return status;
    // 32 entrées, une sortie : ce pour quoi cet effet a été entraîné.
    if (network->info().inputs != 32 || network->info().outputs != 1)
        return cydsp::Status::channel_mismatch;
    return runner.prepare(network);
}
```

`info()` annonce le coût avant tout calcul : multiplications et activations par frame, et mémoire par instance.

Pour exporter un réseau entraîné, utilisez `pack()` dans [dense_reference.py](https://github.com/MrMybal/CyDSP/blob/main/tests/data/neural/dense_reference.py). Le format est décrit dans `DenseNetwork.h`.

## Le calculer {#run}

Les poids sont partagés ; chaque voix ou thread a son propre `DenseNetworkRunner`. Après `prepare`, aucun appel n’alloue. `process` prend une frame, ou un bloc dont chaque canal est une entrée ou une sortie. Les deux donnent des valeurs identiques, sur tous les processeurs. Utilisez des blocs quand les sorties ne nourrissent pas les entrées : un long bloc coûte jusqu’à trois fois moins par frame.

Les valeurs qui ne sont pas des nombres sont refusées. Les sorties sont toujours finies.

## API publique {#api}

- [cydsp/neural/DenseNetwork.h](doc:api-neural-densenetwork)
