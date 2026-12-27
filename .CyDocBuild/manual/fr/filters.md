---
id: filters
title: Filtres et égaliseurs
description: Choisir biquads, cascades, FIR, TPT ou ladder.
section: Traitement audio / Filtres et niveaux
kind: guide
order: 10
sourceRevision: 5
previous: mixing
next: filter-design
---

## Coefficients et état {#biquad}

BiquadCoefficients normalise a0 à 1. Le feedback est soustrait : `-a1*y[n-1] - a2*y[n-2]`. Utilisez les fonctions de conception validées ; fréquence strictement entre zéro et Nyquist, Q positif et fini. Le gain paramétrique est en dB ; la pente shelving appartient à (0,1].

```cpp
#include <cydsp/CyDSP.h>
cydsp::Status prepareLowPass(cydsp::Biquad<float>& filter) noexcept {
    auto status = filter.prepare({48000.0, 512, 2});
    if (status != cydsp::Status::ok) return status;
    cydsp::BiquadCoefficients c;
    status = cydsp::designBiquad(cydsp::BiquadType::lowPass, 48000.0, 8000.0, 0.707, c);
    if (status != cydsp::Status::ok) return status;
    return filter.setCoefficients(c);
}
```

Biquad partage les coefficients entre canaux, avec historiques indépendants. BiquadBank donne à chaque canal/voix ses coefficients et peut vectoriser entre voix indépendantes. Une cascade applique les sections dans l’ordre ; vide, elle laisse passer le signal. Les modifications conservent les historiques sauf contrat spécifique de transition/reset.

## Un échantillon à la fois {#sample}

Une boucle de rétroaction a besoin de chaque sortie avant l’entrée suivante. `BiquadCell` effectue les mêmes calculs que `Biquad` sur un seul échantillon, sans bloc :

```cpp
#include <cydsp/CyDSP.h>
// settings est partagé par les voix ; memory appartient à celle-ci.
float filterWithFeedback(const cydsp::PreparedBiquad<float>& settings,
                         cydsp::BiquadCell<float>& memory, float input,
                         float feedback, float& previous) noexcept {
    previous = memory.next(settings, input + feedback * previous);
    return previous;
}
```

Appelez `PreparedBiquad::setCoefficients` quand le réglage change, pas à chaque échantillon. La fonction refuse les valeurs instables et garde les précédentes. La mémoire est conservée quand les coefficients changent. Dans une longue boucle, travaillez sur une copie locale de la cellule et réécrivez-la à la fin.

`saveState` et `restoreState` transfèrent la mémoire d’un filtre vers une autre cellule ou un canal de `Biquad` du même type d’échantillon. Appelez-les entre deux blocs, sur le thread de traitement. Un état refusé laisse la destination inchangée.

`PreparedBiquad`, `BiquadCell` et les conceptions de `BiquadDesign.h` sont complets dans les en-têtes. Un programme qui n’utilise que les primitives par échantillon ne lie pas la bibliothèque.

`designShelfBiquad` prend une pente d’au plus 1, sans bosse. `designResonantShelfBiquad` prend un Q : 0,707 correspond à la pente 1, et un Q plus grand relève la réponse près de la fréquence.

Évitez d’appeler `Biquad::process` avec des blocs d’une seule frame : chaque appel revalide les buffers. Votre programme compile la cellule avec ses propres options ; `fast-math` ou la contraction FMA peuvent changer ses derniers bits.

## Automation et autres filtres {#alternatives}

SmoothedBiquad et SmoothedBiquadCascade fondent des banques stables. Une nouvelle cible de durée non nulle pendant le fondu remplace la cible suivante en attente ; une modification immédiate annule les transitions. Reset efface l’état et rejoint la dernière cible.

`Fir` multiplie l’échantillon courant par `h[0]` sans ajouter de latence de bloc. AVX2 et AVX-512 traitent des groupes de 16 échantillons par canal. Le découpage du flux en blocs peut modifier les derniers bits. Utilisez une tolérance numérique pour comparer les rendus obtenus avec différentes tailles de bloc.

`TptFilter` et `LadderFilter` proposent des filtres à variables d’état et en échelle. `LinkwitzRiley` sépare les bandes en double précision même pour un signal `float`. La [conception des filtres](doc:filter-design) couvre les familles d’ordre élevé et les bandes FIR complémentaires. Le retard de groupe d’un IIR dépend de la fréquence.

## API publique {#api}

- [cydsp/core/ProcessorState.h](doc:api-core-processorstate)
- [cydsp/processors/Biquad.h](doc:api-processors-biquad)
- [cydsp/processors/BiquadBank.h](doc:api-processors-biquadbank)
- [cydsp/processors/BiquadCascade.h](doc:api-processors-biquadcascade)
- [cydsp/processors/BiquadDesign.h](doc:api-processors-biquaddesign)
- [cydsp/processors/Fir.h](doc:api-processors-fir)
- [cydsp/processors/SmoothedBiquad.h](doc:api-processors-smoothedbiquad)
- [cydsp/processors/SmoothedBiquadCascade.h](doc:api-processors-smoothedbiquadcascade)
- [cydsp/processors/TptFilter.h](doc:api-processors-tptfilter)
