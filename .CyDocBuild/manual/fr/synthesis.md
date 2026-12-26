---
id: synthesis
title: Oscillateurs et enveloppes
description: Générer formes, FM/PM, morphing de tables et enveloppes.
section: Génération sonore
kind: guide
order: 22
sourceRevision: 3
previous:
next: sampling
---

## Oscillateurs et limites de bande {#oscillators}

Oscillator génère sinus, triangle, dent de scie, carré et bruit blanc avec fréquence d’échantillonnage/canaux préparés. `next` avance d’un échantillon et `process` rend un bloc ; n’appelez pas involontairement les deux sur le même intervalle. Wavetable prépare les versions par bandes harmoniques et WavetableOscillator choisit la banque adaptée une fois par bloc à fréquence fixe.

ModulatedOscillator propose FM/PM audio-rate, synchronisation, morphing de tables et unisson. Ces modes suivent leurs contrats de suréchantillonnage/limitation de bande préparés ; forte modulation, discontinuités de sync ou hauteurs élevées peuvent encore replier le spectre. Le choix d’une table à fréquence fixe ne résout pas tous les spectres modulés.

## Formes d’onde pilotées par votre phase {#phase}

`PhaseWaveforms.h` fournit des fonctions sans état pour une voix qui gère déjà sa phase. La phase est en cycles et accepte toute valeur finie. L’incrément est la fréquence divisée par la fréquence d’échantillonnage, de 0 à 0,5.

```cpp
#include <cydsp/CyDSP.h>
double nextSaw(double& phase, double frequency, double sampleRate) noexcept {
    const double increment = frequency / sampleRate;
    const double value = cydsp::sawAtPhase(phase, increment);
    phase = cydsp::wrapPhase(phase + increment);
    return value;
}
```

`sineAtPhase` et `triangleAtPhase` ne demandent que la phase. Le triangle vaut -1 à la phase 0. `sawAtPhase`, `pulseAtPhase` et `centeredPulseAtPhase` adoucissent leurs sauts par PolyBLEP et renvoient 0 pour un incrément hors domaine. L’impulsion centrée n’a pas de composante continue. `wrappedSaw` ne vérifie rien : réservez-la à une boucle qui garde déjà la phase dans [0, 1[ et a validé l’incrément.

## Enveloppes et LFO {#envelopes}

`Adsr` exprime les durées d’attaque, de décroissance et de relâchement en secondes et le niveau de maintien en amplitude linéaire. Déclenchez les étapes avec `noteOn` et `noteOff`. Vous pouvez appeler `setParameters` à chaque bloc. L’étape en cours conserve sa progression. Par exemple, à mi-parcours du relâchement, si vous réglez sa durée sur 200 ms, il reste 100 ms avant le silence.

`process(span)` produit la même séquence que des appels successifs à `next`. Découpez les blocs aux événements de note et consultez `active()` et `value()` sur le thread de traitement.

`ExponentialAdsr` suit des courbes exponentielles et se règle par constantes de temps en secondes, pas par durées d’étape. Un `PreparedExponentialAdsr` contient les réglages et se partage entre les voix. `next(réglages)` avance d’un pas, dont vous choisissez la longueur avec `prepare`. `next(réglages, fraction)` avance d’une partie de pas, à la fin d’un bloc ou quand un événement de note tombe entre deux pas. Un nouveau `noteOn` repart du niveau courant.

MultiSegmentEnvelope fournit une séquence préparée. ModulationLfo comprend sample-and-hold et comportement à graine ; ProceduralSource génère les textures bornées configurées. Reset utilise phase/aléatoire par instance, sans générateur global. L’hôte gère allocation MIDI, notes, niveaux et limiteur final.

## API publique {#api}

- [cydsp/processors/Generators.h](doc:api-processors-generators)
- [cydsp/processors/PhaseWaveforms.h](doc:api-processors-phasewaveforms)
- [cydsp/synthesis/AdvancedSynthesis.h](doc:api-synthesis-advancedsynthesis)
- [cydsp/synthesis/Wavetable.h](doc:api-synthesis-wavetable)
