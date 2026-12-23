---
id: synthesis
title: Oscillateurs et enveloppes
description: Générer formes, FM/PM, morphing de tables et enveloppes.
section: Génération sonore
kind: guide
order: 22
sourceRevision: 2
previous:
next: sampling
---

## Oscillateurs et limites de bande {#oscillators}

Oscillator génère sinus, triangle, dent de scie, carré et bruit blanc avec fréquence d’échantillonnage/canaux préparés. `next` avance d’un échantillon et `process` rend un bloc ; n’appelez pas involontairement les deux sur le même intervalle. Wavetable prépare les versions par bandes harmoniques et WavetableOscillator choisit la banque adaptée une fois par bloc à fréquence fixe.

ModulatedOscillator propose FM/PM audio-rate, synchronisation, morphing de tables et unisson. Ces modes suivent leurs contrats de suréchantillonnage/limitation de bande préparés ; forte modulation, discontinuités de sync ou hauteurs élevées peuvent encore replier le spectre. Le choix d’une table à fréquence fixe ne résout pas tous les spectres modulés.

## Enveloppes et LFO {#envelopes}

`Adsr` exprime les durées d’attaque, de décroissance et de relâchement en secondes et le niveau de maintien en amplitude linéaire. Déclenchez les étapes avec `noteOn` et `noteOff`. Vous pouvez appeler `setParameters` à chaque bloc. L’étape en cours conserve sa progression. Par exemple, à mi-parcours du relâchement, si vous réglez sa durée sur 200 ms, il reste 100 ms avant le silence.

`process(span)` produit la même séquence que des appels successifs à `next`. Découpez les blocs aux événements de note et consultez `active()` et `value()` sur le thread de traitement.

MultiSegmentEnvelope fournit une séquence préparée. ModulationLfo comprend sample-and-hold et comportement à graine ; ProceduralSource génère les textures bornées configurées. Reset utilise phase/aléatoire par instance, sans générateur global. L’hôte gère allocation MIDI, notes, niveaux et limiteur final.

## API publique {#api}

- [cydsp/processors/Generators.h](doc:api-processors-generators)
- [cydsp/synthesis/AdvancedSynthesis.h](doc:api-synthesis-advancedsynthesis)
- [cydsp/synthesis/Wavetable.h](doc:api-synthesis-wavetable)
