---
id: quickstart
title: Votre première chaîne de traitement
description: Préparer un gain stéréo et traiter des blocs empruntés.
section: Bien démarrer
kind: guide
order: 2
sourceRevision: 2
previous: installation
next: contracts
parent: overview
---

**Objectif :** appliquer un gain constant de 0,5 à deux canaux planaires, en place. **Prérequis :** [lier CyDSP](doc:installation#link), utiliser une cible C++20 et fournir le stockage audio possédé par l’application. Ce processeur n’ouvre pas de périphérique audio.

## Préparer une fois, traiter les blocs {#chain}

Cet exemple complet possède un gain stéréo. Appelez `prepare` hors callback. Les deux canaux fournis doivent contenir au moins `frames` échantillons ; `frames` ne doit pas dépasser 512.

```cpp
#include <cydsp/CyDSP.h>
struct StereoGain {
    cydsp::Gain<float> gain;
    cydsp::Status prepare() noexcept {
        auto status = gain.prepare({48000.0, 512, 2});
        if (status != cydsp::Status::ok) return status;
        return gain.setGain(0.5f);
    }
    cydsp::Status process(float* left, float* right, std::size_t frames) noexcept {
        float* channels[] = {left, right};
        cydsp::AudioBlock<float> block{channels, 2, frames};
        return gain.process(block, block);
    }
};
```

Un gain de 0,5 divise l’amplitude par deux, soit environ −6,02 dB. Aucun limiteur de sortie n’est implicite. `setGain(target, rampFrames)` change progressivement le gain ; 480 frames durent 10 ms à 48 kHz.

## Utiliser l’exemple {#run}

```steps
{"items":[{"title":"Préparer le gain","body":"Créez `StereoGain` et appelez son `prepare()` une fois hors callback audio. Continuez seulement après `Status::ok`. L’exemple fixe le taux à 48 kHz, le bloc maximal à 512 frames et la disposition à deux canaux.","result":"Le processeur est prêt avec un gain constant de 0,5.","troubleshooting":"Pour un autre flux, modifiez les valeurs de `ProcessSpec` avant préparation ; ne fournissez pas de bloc plus grand ni un autre nombre de canaux."},{"title":"Traiter un bloc connu","body":"Hors callback audio, remplissez deux tableaux modifiables de 64 frames avec 0.25f. Passez-les à `process(left, right, 64)` et vérifiez son état de retour. Gardez le processeur et les tableaux vivants.","result":"Avec `Status::ok`, chaque échantillon de sortie vaut 0.125f dans les mêmes tableaux. Cela confirme le gain et le routage en place.","troubleshooting":"Si l’état diffère de `ok`, consultez la [table des erreurs](doc:contracts#status) avant les échantillons. Si la sortie est silencieuse, vérifiez l’entrée et le routage de l’hôte."},{"title":"Raccorder le callback","body":"Conservez l’instance préparée sous un seul propriétaire audio. Fournissez deux canaux planaires valides à chaque bloc de 512 frames au maximum. Réutilisez l’état préparé entre les appels.","result":"Chaque bloc du callback reçoit le même gain sans allocation de stockage par le processeur.","troubleshooting":"Convertissez les buffers entrelacés avant cet appel planaire ; les [règles des buffers](doc:buffers) expliquent les vues et la durée de vie des tableaux de pointeurs."}]}
```

## Assembler les processeurs {#compose}

Préparez le filtre/effet suivant avec le même `ProcessSpec`, puis traitez la sortie précédente. Vérifiez chaque `Status`. Préparer plusieurs objets ne constitue pas une transaction pour toute la chaîne : ne publiez une nouvelle chaîne qu’après avoir préparé tous ses membres de façon cohérente.

Pour une sortie distincte, allouez un `AudioBuffer` avant le callback. Pour des branches parallèles, utilisez les [graphes](doc:graphs) ou alignez explicitement les [latences](doc:contracts#timing).

```diagram
{"type":"sequence","title":"Préparation et traitement répété","description":"Préparez avant le traitement. Le propriétaire audio réutilise ensuite la même instance et vérifie chaque état retourné.","actors":[{"id":"host","label":"Initialisation hôte"},{"id":"gain","label":"StereoGain"},{"id":"audio","label":"Propriétaire audio"}],"messages":[{"from":"host","to":"gain","label":"prepare()"},{"from":"gain","to":"host","label":"Status::ok","reply":true},{"from":"audio","to":"gain","label":"process(left, right, frames)"},{"from":"gain","to":"audio","label":"Status + bloc traité","reply":true}]}
```
