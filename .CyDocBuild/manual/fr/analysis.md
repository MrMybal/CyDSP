---
id: analysis
title: Analyse spectrale et musicale
description: Interpréter bandes FFT/PSD, constant-Q, hauteur et estimations musicales.
section: Analyse et restauration
kind: guide
order: 32
sourceRevision: 3
previous: metering
next: diagnostics
parent: metering
---

## Spectre et unités des bandes {#spectrum}

SpectrumAnalyzer prépare une fenêtre périodique et une FFT réelle double même pour une entrée float. N est une puissance de deux 16–65536 ; le hop vaut 1–N. Le premier résultat suit une fenêtre complète, puis chaque hop. Les getters gardent la dernière frame complète ; un grand appel peut remplacer les frames intermédiaires. Les spans empruntés changent à l’analyse/reset et sont invalidés par nouvelle préparation réussie/destruction.

complexSpectrum contient les bins fenêtrés bruts. Les amplitudes intérieures valent `2*abs(X)/sum(window)` ; DC/Nyquist utilisent le facteur 1. La PSD unilatérale vaut `abs(X)^2/(Fs*sum(window^2))`, doublée pour les bins intérieurs. Sommez la PSD puis multipliez par Fs/N pour obtenir la moyenne quadratique pondérée par fenêtre. Carré d’amplitude et PSD moyenne sont des unités différentes.

SpectralBands construit des moyennes triangulaires Mel/log normalisées. Fournir une PSD donne une PSD moyenne, pas l’énergie intégrée de bande. Les bandes vides non représentables échouent à la préparation : augmentez la FFT ou réduisez les bandes. Les caractéristiques comprennent centroïde, rolloff, flatness, bin dominant et flux normalisé positif. Le bin dominant n’est pas une estimation affinée de fondamentale.

## Constant-Q et musique {#music}

ConstantQAnalyzer utilise des projections complexes directes à fenêtres Hann de longueurs variables. Les graves exigent des noyaux plus longs ; budgétez longueur totale, canaux et hop. Les résultats partagent une date de fin mais des retards centraux différents. Les défauts sont 55 Hz, 12 bins/octave, 96 bins et un hop de 512 frames.

MusicalAnalyzer utilise YIN accéléré par FFT pour hauteur/confiance monophoniques, puis attaques, tempo/battements, chroma, MFCC et tonalité. Choisissez N assez grand pour la hauteur minimale ; l’analyse commence après N échantillons. Les classes tonales vont de 0=do à 11=si. Tempo, attaques et tonalité sont heuristiques et exigent un contrôle de confiance. Un callback noexcept reçoit les caractéristiques complètes ; il suit le même contrat de propriétaire et d’absence d’allocation que le traitement.

Appelez `MusicalAnalyzer::setCallback` après chaque `prepare` réussi. Un analyseur non préparé ignore cet appel et une nouvelle préparation efface le callback précédent.

## Tempo et tonalité d’un son entier {#whole-sound}

`SoundAnalyzer` reçoit un son par morceaux de toute taille, sur un thread de travail, puis répond pour l’ensemble. MusicalAnalyzer, ci-dessus, suit au contraire un signal en direct.

```cpp
#include <algorithm>
#include <atomic>
#include <cydsp/CyDSP.h>
cydsp::Status analyzeSound(cydsp::AudioBlock<const float> sound, double sampleRate,
                           const std::atomic<bool>& cancel, cydsp::SoundAnalysis& result) {
    cydsp::SoundAnalyzer<float> analyzer;
    auto status = analyzer.prepare({sampleRate, 4096, sound.channels()}, sound.frames());
    for (std::size_t at = 0; status == cydsp::Status::ok && at < sound.frames(); at += 4096) {
        if (cancel) return cydsp::Status::would_block;
        const auto count = std::min<std::size_t>(4096, sound.frames() - at);
        status = analyzer.process(sound.subBlock(at, count));
    }
    return status == cydsp::Status::ok ? analyzer.analyze(result, &cancel) : status;
}
```

`bpm` vaut 0 quand le son n’a pas de tempo régulier : bruit, accord tenu, coups irréguliers. `firstBeat` est en frames. `halfConfidence` et `doubleConfidence` indiquent si la moitié ou le double du tempo conviendrait aussi, pour pouvoir les proposer. `attacks()` donne les attaques dans l’ordre, avec leur force. La tonalité est accompagnée de l’accord en cents. Le tempo est cherché entre 60 et 200 BPM, sauf si vous choisissez une autre plage d’au moins une octave et demie.

## API publique {#api}

- [cydsp/analysis/ConstantQAnalyzer.h](doc:api-analysis-constantqanalyzer)
- [cydsp/analysis/MusicalAnalyzer.h](doc:api-analysis-musicalanalyzer)
- [cydsp/analysis/SoundAnalyzer.h](doc:api-analysis-soundanalyzer)
- [cydsp/analysis/SpectrumAnalyzer.h](doc:api-analysis-spectrumanalyzer)
