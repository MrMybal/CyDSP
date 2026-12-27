---
id: delay
title: Délai, historique et interpolation
description: Lire l’historique fractionnaire et choisir les transitions de délai.
section: Traitement audio / Temps et fréquence
kind: guide
order: 14
sourceRevision: 2
previous:
next: effects
---

## Historique partagé {#history}

CircularHistory écrit chaque échantillon source une fois et accepte des lectures indépendantes. L’âge zéro désigne le dernier échantillon écrit ; passé indisponible/futur donnent zéro. Les fenêtres entières sont rassemblées en double. Les choix comprennent nearest, linéaire, Lagrange cubique et Catmull–Rom ; les lecteurs sinc offrent une alternative filtrée préparée.

Qualité d’interpolation et plage de lecture autorisée sont distinctes. Gardez les positions dans l’historique préparé et respectez l’ordre causal. ThiranDelay est un passe-tout séquentiel du premier ordre pour un retard fractionnaire dans (0,1], pas un historique à accès aléatoire.

## Taps et modulation {#taps}

MultiTapDelay route jusqu’à 4096 taps entrée/sortie dans les capacités de canaux/retards préparées. Le retard est en frames. setTaps fond des configurations complètes ; une édition pendant la transition retourne transition_in_progress. Le fondu entre lecteurs évite le glissement de hauteur d’une tête déplacée en continu.

DelayEffect module volontairement la position pour flanger, vibrato et wow/flutter ; réglez délai/profondeur/vitesse/mix sans considérer le mode comme un preset caché. Consultez les [effets](doc:effects). Un retard de propagation physique variable produit déjà du Doppler : évitez d’appliquer deux fois la même variation de hauteur.

## Retards dans votre boucle {#cells}

`DelayCell` est un canal de retard sur une mémoire qui vous appartient, pour une boucle qui a besoin de chaque sortie avant l’entrée suivante, comme un réseau à rétroaction. Il donne les valeurs de CircularHistory aux mêmes âges. L’âge 0 est le dernier échantillon écrit.

```cpp
#include <cydsp/CyDSP.h>
#include <vector>
struct ModulatedEcho {
    std::vector<float> memory;
    cydsp::DelayCell<float> line;
    cydsp::Status prepare(std::size_t longest) { // Alloue.
        memory.resize(cydsp::DelayCell<float>::memoryFrames(longest));
        return line.attach(memory);
    }
    // age : de 2 au plus long.
    float next(float input, double age, float feedback) noexcept {
        const auto delayed = line.readCubic(age - 1);
        line.push(input + feedback * delayed);
        return delayed;
    }
};
```

`readLinear` accepte les âges à partir de 0, les lectures cubiques à partir de 1. Ici, la lecture précède l’écriture, d’où `age - 1`, et 2 comme âge le plus court. Rien n’est vérifié à chaque échantillon. `AllPassCell` est un passe-tout de Schroeder dont le retard peut bouger à chaque échantillon. Dans une longue boucle, travaillez sur une copie locale de la cellule : elle utilise la même mémoire. Les deux sont complets dans les en-têtes.

## API publique {#api}

- [cydsp/core/CircularHistory.h](doc:api-core-circularhistory)
- [cydsp/math/Interpolation.h](doc:api-math-interpolation)
- [cydsp/processors/DelayCell.h](doc:api-processors-delaycell)
- [cydsp/processors/DelayLine.h](doc:api-processors-delayline)
- [cydsp/processors/MultiTapDelay.h](doc:api-processors-multitapdelay)
- [cydsp/processors/PolynomialInterpolator.h](doc:api-processors-polynomialinterpolator)
- [cydsp/processors/SincInterpolator.h](doc:api-processors-sincinterpolator)
