---
id: playback
title: Étirement de clips et vitesse variable
description: Étirer batteries et textures, ou lire un son à toute vitesse.
section: Génération sonore
kind: guide
order: 24
sourceRevision: 2
previous: sampling
next: granular
parent: sampling
---

## Lequel choisir {#which}

| Besoin | Utilisez |
| --- | --- |
| Une boucle de batterie à un autre tempo, attaques nettes | `ClipStretch`, `beats` |
| Une nappe ou un bruit, jusqu’à de très longs étirements | `ClipStretch`, `texture` |
| Une mélodie, une voix, un mix complet | `TimeStretch`, dans `CyDSP::Stretch`, optionnel |
| Une platine : la vitesse change, s’arrête, repart en arrière | `VariableSpeedPlayer` |
| Une note d’échantillonneur | [SampleData](doc:sampling) |

## Étirer un clip {#stretch}

Vous décrivez le chemin dans la source : quelle frame de la source chaque frame de sortie joue, et sa transposition. `StretchAnchors` le construit à partir de points ; une fonction de votre programme convient aussi. La source ne revient jamais en arrière.

```cpp
#include <array>
#include <cydsp/CyDSP.h>
struct DrumClip {
    cydsp::StretchAnchors anchors;
    cydsp::ClipStretch<float> stretch;
    cydsp::Status prepare(const cydsp::ProcessSpec& input, std::size_t maximumOutput) {
        // Deux mesures à 100 BPM jouées à 120 BPM, à 48 kHz.
        const std::array<cydsp::StretchAnchor, 2> points{{{0, 0, 0}, {192000, 230400, 0}}};
        auto status = anchors.prepare(points);
        if (status != cydsp::Status::ok) return status;
        cydsp::ClipStretchConfig config;
        config.mode = cydsp::ClipStretchMode::beats;
        config.minimumSpeed = 0.5;
        config.maximumSpeed = 2;
        return stretch.prepare(input, maximumOutput, config);
    }
};
```

À 100 BPM, huit temps durent 4,8 secondes. À 120 BPM, ils durent 4 secondes. À 48 kHz, le second point associe donc la frame de sortie 192000 à la frame source 230400. Une transposition de zéro demi-ton conserve la hauteur d’origine.

1. Pour démarrer ou changer de position, appelez `prime(history, anchors.timeline(), outputFirst)`. Faites commencer l’historique à `floor(anchors.at(outputFirst).sourceFrame) - inputLatency()`. Fournissez au moins `inputLatency()` frames et complétez les positions négatives par du silence. Prévoyez un `input.maxBlockFrames` suffisant pour cet historique.
2. Pour chaque bloc de sortie, calculez `end = stretch.nextOutputFrame() + output.frames()`. La limite exclusive dans la source est `stretch.inputNeeded(anchors.timeline(), end)`. Fournissez les frames manquantes de `stretch.nextInputFrame()` jusqu’à cette limite exclue. Complétez par du silence au-delà du clip.
3. Appelez `stretch.process(input, output, anchors.timeline())` avec des buffers distincts. Si le résultat est `would_block`, les deux curseurs restent en place. Conservez l’entrée non consommée, ajoutez les frames manquantes et réessayez le même bloc de sortie.

Tous les canaux sont coupés ou tournés ensemble : une image surround reste en place. La sortie ne dépend pas de la taille des blocs. `texture` n’est pas transparent, même à vitesse normale.

## Lire à toute vitesse {#speed}

`VariableSpeedPlayer` demande à votre `WindowReader` les frames nécessaires, en avant ou en arrière, dans n’importe quel ordre. Cette fonction s’exécute sur le thread audio : elle ne doit ni bloquer ni allouer, et elle écrit du silence en dehors du son.

```cpp
#include <cydsp/CyDSP.h>
// Un son décodé, que l’hôte garde en vie.
cydsp::Status readWindow(void* context, std::int64_t first,
                         cydsp::AudioBlock<float> into) noexcept {
    const auto& sound = *static_cast<const cydsp::AudioBlock<const float>*>(context);
    for (std::size_t ch = 0; ch < into.channels(); ++ch)
        for (std::size_t i = 0; i < into.frames(); ++i) {
            const auto at = first + std::int64_t(i);
            const bool inside = at >= 0 && at < std::int64_t(sound.frames());
            into.channel(ch)[i] = inside ? sound.channel(ch)[std::size_t(at)] : 0.f;
        }
    return cydsp::Status::ok;
}
```

Passez le lecteur et la fréquence d’échantillonnage de la source à `setSource`, puis appelez `process(speed, keepPitch, output)` à chaque bloc. La vitesse évolue progressivement sur le bloc. À vitesse 1, en partant d’une frame entière avec des fréquences d’échantillonnage identiques, la sortie reproduit exactement la source. À vitesse nulle, la sortie est silencieuse. Les sauts et les passages en boucle utilisent un fondu de 3 ms par défaut. Une boucle doit couvrir au moins 16 frames de la source.

Si la lecture échoue, le lecteur remplace les échantillons manquants par du silence et renvoie l’erreur après avoir terminé le bloc. Reprenez à partir de `position()` et vérifiez le cache de l’hôte hors du callback.

Avec `keepPitch`, les vitesses de début et de fin de rampe doivent être strictement comprises entre 0,3× et 3×. Si l’une des deux atteint ou franchit une borne, y compris en marche arrière, le lecteur choisit la lecture directe pour le bloc et la hauteur suit la vitesse. Le maintien de hauteur peut décaler une attaque de 10 ms près de 1× et de 25 ms à 1,5×. Voir les [mesures](https://github.com/MrMybal/CyDSP/blob/main/docs/Measurements.md).

## API publique {#api}

- [cydsp/processors/ClipStretch.h](doc:api-processors-clipstretch)
- [cydsp/processors/VariableSpeedPlayer.h](doc:api-processors-variablespeedplayer)
