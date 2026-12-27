---
id: sound-models
title: Notes enregistrées en modèles sonores
description: Jouer un instrument depuis des tables de partiels et de bruit.
section: Génération sonore
kind: guide
order: 28
sourceRevision: 1
previous: physical
next: neural-networks
parent: synthesis
---

## Ce que contient un modèle {#model}

Un `SoundModel` décrit des notes enregistrées par leurs éléments et non par leurs échantillons : le niveau de chaque partiel au cours du temps, le bruit par bandes, la courbe de hauteur et les premiers instants de l’enregistrement. Chaque note est une `SoundModelZone`. On peut alors changer séparément la hauteur, la brillance, la durée ou le bruit.

CyDSP joue les modèles. Il ne les crée pas à partir d’enregistrements et ne lit pas leurs fichiers : c’est le rôle de votre application ou d’une bibliothèque au-dessus de CyDSP.

`SoundModel::create` vérifie chaque table une fois. Des données fausses renvoient `invalid_argument`. Le modèle ne change plus ensuite, et toutes les voix, sur tous les threads, peuvent le partager.

```cpp
#include <cmath>
#include <cydsp/CyDSP.h>
#include <memory>
#include <vector>
// Une simple note qui décroît : dix partiels, deux secondes, une ligne toutes les 10 ms.
cydsp::Status makeModel(std::shared_ptr<const cydsp::SoundModel>& model) {
    cydsp::SoundModelZone zone;
    zone.rootNote = 57;
    zone.f0 = 220;
    zone.frames = 200;
    zone.harmonicCount = 10;
    for (int row = 0; row < zone.frames; ++row)
        for (int k = 1; k <= zone.harmonicCount; ++k)
            zone.harmonics.push_back(float(0.2 / k * std::exp(-0.02 * k * row)));
    return cydsp::SoundModel::create({zone}, model);
}
```

## Le jouer {#voice}

Un `SoundModelVoice` joue une note. Préparez autant de voix que votre polyphonie, chacune avec sa propre `seed` pour que leurs bruits diffèrent. La voix emprunte le modèle : gardez-le en vie jusqu’à la fin de la note.

- `start(modèle, réglages, note, vélocité)` mélange les zones autour de cette note et de cette vélocité.
- `release()` termine une note tenue ou en boucle, en `releaseSeconds` ou comme à l’enregistrement.
- `setSettings` et `setPitchRatio` agissent pendant la note, sans clic. Ils sont lus toutes les 32 frames, quels que soient les blocs.
- `setPartialLimit` allège le calcul à tout moment : les partiels en sont la plus grande part.
- `render` écrit un ou deux canaux. `active()` indique quand la note est finie.

Une zone peut décrire une corde pincée au lieu de partiels : une boucle avec ses pertes, sa raideur et son corps. L’[exemple compilé](https://github.com/MrMybal/CyDSP/blob/main/examples/InstrumentModels.cpp) est un instrument complet à 16 voix.

## API publique {#api}

- [cydsp/synthesis/SoundModel.h](doc:api-synthesis-soundmodel)
