---
id: playback
title: Étirement de clips et vitesse variable
description: Étirer batteries et textures, ou lire un son à toute vitesse.
section: Génération sonore
kind: guide
order: 24
sourceRevision: 1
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

Pour démarrer ou sauter, appelez `prime` avec les frames de la source qui commencent `inputLatency()` avant la cible. Donnez ensuite à `process`, pour chaque bloc, les frames de la source jusqu’à `inputNeeded`. Si elles manquent, il renvoie `would_block` et rien ne change. Après la fin de la source, donnez du silence.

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

Donnez-la avec `setSource`, puis appelez `process(vitesse, hauteurGardée, sortie)` à chaque bloc. La vitesse passe de la valeur d’un bloc à celle du suivant au cours du bloc. À la vitesse 1 et au taux de la source, la sortie est la source, échantillon pour échantillon. `jump`, `setLoop` et tout changement de lecture passent par un fondu, de 3 ms par défaut.

Avec `keepPitch`, la hauteur est gardée en avant entre 0,3 et 3 fois la vitesse ; ailleurs, elle suit la vitesse, comme sur une platine. Une attaque peut alors bouger de 10 ms au plus près de la vitesse 1, et de 25 ms à la vitesse 1,5. Lire à une autre vitesse coûte plus qu’une interpolation à quatre points, car le lecteur filtre ce qui se replierait : voir les [mesures](https://github.com/MrMybal/CyDSP/blob/main/docs/Measurements.md).

## API publique {#api}

- [cydsp/processors/ClipStretch.h](doc:api-processors-clipstretch)
- [cydsp/processors/VariableSpeedPlayer.h](doc:api-processors-variablespeedplayer)
