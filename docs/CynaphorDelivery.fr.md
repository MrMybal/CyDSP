# Livraison pour CYNAPHOR : besoins 1 à 4

CyDSP 0.6.0, 27 décembre 2026. Réponse à la fiche `CyDSPForCynaphor.fr.md`, écrite pour la
0.5.0 (commit `c82cb40`).

**Les besoins 1 à 4 sont faits et testés.** Les besoins 5 à 10 ne sont pas commencés.

## Les dix besoins

| N° | Besoin | État | Test qui le prouve |
|---|---|---|---|
| 1 | Formats de canaux nommés et conversions | Fait | `tests/ChannelLayoutRegression.cpp` |
| 2 | Modifier un graphe pendant qu’il joue | Fait | `tests/LiveGraphRegression.cpp` |
| 3 | Répartir un graphe sur plusieurs cœurs | Fait | `tests/LiveGraphRegression.cpp`, `tests/GraphMeasurements.cpp` |
| 4 | Préparations utilisables depuis les en-têtes | Fait | `tests/HeaderOnlyClient.cpp`, `scripts/validate_primitives_package.py` |
| 5 | Retard par échantillon | Absent | |
| 6 | Étirement Beats et Texture | Absent | |
| 7 | Lecture à vitesse libre | Absent | |
| 8 | Tempo, attaques et tonalité d’un son entier | Absent | |
| 9 | Modèle sonore synthétique (CyASM) | Absent | |
| 10 | Petit réseau de neurones (CyNAM) | Absent | |

### Vérifications demandées

| Vérification de la fiche | Test |
|---|---|
| Les 64 conversions donnent les gains de CyDaw | Table de référence des 64 conversions, comparée à `layoutMatrix` |
| Un centre en 5.1 s’entend en stéréo | `centreIsHeard` |
| Un nœud reçoit un appel par bloc | `continuity`, et `sameAsDirect` sur des retouches au hasard |
| Un oscillateur conservé ne saute pas | `continuity` |
| Après la transition, même sortie qu’un graphe préparé directement | `sameAsDirect`, au bit près |
| `process` n’alloue rien | `realtime`, sur le fil audio et sur les fils de l’hôte |
| Mêmes échantillons sans exécuteur et avec 1 à 8 fils | `sameWithThreads`, au bit près |
| Un nœud lent ne retarde pas les autres | `slowNode` |
| Mesure d’un graphe de 300 pistes | [Section ci-dessous](#mesures-du-besoin-3) |
| Un client sans la bibliothèque | `cydsp_header_only`, et le programme `header_only` du script de paquet |

## Ce qui a été ajouté

- **Besoin 1** : `cydsp/processors/ChannelLayout.h`. `findLayout("5.1")`, `layoutMatrix`,
  `speakerDirections`, `loudnessWeights`.
- **Besoin 2** : `cydsp/processors/LiveGraph.h`. `publish` pour le fil de contrôle, `process` et
  `setGain` pour le fil audio.
- **Besoin 3** : `GraphExecutor`, `GraphLimits` et `GraphOptions`, dans
  `cydsp/processors/MultiBusGraph.h`. Valables pour `MultiBusGraph` et `LiveGraph`.
- **Besoin 4** : `cydsp/processors/BiquadDesign.h`, et la préparation de `PreparedExponentialAdsr`
  dans `cydsp/processors/Generators.h`.

Le [guide des graphes](ExpansionGuide.fr.md#3-graphe-multibus-et-compensation-de-latence) et
[l’architecture](Architecture.md) expliquent le fonctionnement.

### Choix à connaître

- **Poids de loudness** : 1,41 pour une enceinte placée entre 60° et 120° sur le côté, selon la
  règle de position de l’UIT-R BS.1770. En 7.1, Ls et Rs (90°) comptent donc pour 1,41 et
  Lb et Rb (135°) pour 1.
- **Alignement pendant un fondu** : quand une latence change, l’ancien et le nouveau retard
  s’entendent ensemble pendant 20 ms. Le son ne claque pas, mais un léger filtrage est possible.
- **Un contexte qui change d’identifiant ou de bus** : l’ancien câblage se ferme d’abord, car un
  processeur ne peut pas être appelé deux fois dans un bloc.
- **Connexions jumelles** : `LiveGraph` refuse deux connexions de mêmes extrémités, qu’il ne
  pourrait pas suivre d’une version à l’autre. `MultiBusGraph` les accepte toujours.

## API cassées

CyDSP garde ses appels existants : aucune fonction publique n’a été retirée. Trois points peuvent
arrêter une compilation.

1. **Le numéro de version.** `find_package` n’accepte qu’une même version mineure.
2. **`src/processors/BiquadDesign.cpp` n’existe plus.** Son contenu est dans l’en-tête
   `cydsp/processors/BiquadDesign.h`.
3. **`MultiBusGraph::prepare` a une seconde forme.** Un dernier argument écrit `{}` devient
   ambigu : l’enlever, ou écrire `CpuBackend::automatic`.

`DspNode` gagne un dernier champ, `bypassed`. Les initialisations existantes restent valables.
**Tous les projets doivent être recompilés avec la bibliothèque et les en-têtes 0.6.0.**

| Projet | À changer |
|---|---|
| **CyAL** | `cmake/Native.cmake` : `CYAL_CYDSP_VERSION` devient `0.6.0`, et le second `-isystem` (`src`) devient inutile. `support/Support.cpp` : retirer les deux `#include` de fichiers `.cpp` (`BiquadDesign.cpp` et `Generators.cpp`) et inclure `cydsp/processors/BiquadDesign.h` et `cydsp/processors/Generators.h`. `tests/CMakeLists.txt` : retirer `BiquadDesign.cpp` de `CyDSPWitness`. `tests/NativeTests.cpp:321` : attendre `CyDSP 0.6.0`. |
| **CyAudioCore** | `CMakeLists.txt` : ajouter `0.6` à `CYAUDIOCORE_CYDSP_SERIES`, sinon le paquet est refusé, et reporter à 0.7 le message sur les versions plus récentes. Pour les sons avec un format connu, remplacer `defaultChannelMatrix` par `layoutMatrix` : `AudioAssets.cpp`, `SourceEngine.cpp`, `Synthesizer.cpp`. Trouver le format avec `cydsp::findLayout` et le nom de `channelFormatInfo` : les numéros des deux énumérations `Speaker` diffèrent et ne se convertissent pas. |
| **CyRTC** | Aucun changement de code. `cydsp::AudioBlock` est identique. Recompiler avec le CyAudioCore correspondant. |
| **CyDaw** | Aucun changement de code. `cydsp::designBiquad` garde sa signature. Recompiler. |

**Brancher les fils de CyAudioCore** : `RenderCrew::execute`, en cours d’écriture dans
CyAudioCore, a exactement la forme attendue.

```cpp
cydsp::GraphOptions options;
options.executor = {&crew, &cyaudio::RenderCrew::execute, crew.helpers() + 1};
```

**Vérifié le 27 décembre 2026**, sans rien modifier dans ces projets :

- CyAudioCore et la partie audio de CyRTC se compilent avec les sources de CyDSP 0.6.0. Leurs
  tests n’ont pas été lancés.
- La partie de CyAL qui utilise CyDSP se compile avec les seuls en-têtes, sous clang 18.1.8 et
  avec les options de CyAL. Il ne lui manque que `cyal_sin`, `cyal_cos` et `cyal_exp`, que CyAL
  fournit déjà. L’enveloppe à pas fractionnaire demande en plus `pow`. CyAL entier n’a pas pu être
  compilé : son code était en cours de modification.
- CyDaw n’a pas été recompilé.

## Mesures du besoin 3

Temps d’un bloc en microsecondes, médiane de trois passages alternés. Ryzen 9 7900X (12 cœurs),
Windows, MSVC, 48 kHz. 938 nœuds : 300 pistes de 3 traitements, 16 groupes, 4 effets, un master.

| Projet | Échantillons | Sans exécuteur | 4 fils | 8 fils | 12 fils | 8 fils, par niveaux |
|---|---:|---:|---:|---:|---:|---:|
| 300 pistes | 64 | 1344 | 381 (×3,5) | 252 (×5,3) | 207 (×6,5) | 272 |
| 300 pistes | 128 | 2689 | 872 (×3,1) | 474 (×5,7) | 365 (×7,4) | 456 |
| 300 pistes | 512 | 11529 | 2785 (×4,1) | 1640 (×7,0) | 1247 (×9,2) | 1595 |
| 300 pistes, un nœud lent | 64 | 1602 | 453 (×3,5) | 417 (×3,8) | 394 (×4,1) | 530 |
| 300 pistes, un nœud lent | 128 | 3618 | 1032 (×3,5) | 838 (×4,3) | 794 (×4,6) | 928 |
| 300 pistes, un nœud lent | 512 | 13810 | 3857 (×3,6) | 3254 (×4,2) | 3065 (×4,5) | 3556 |

- **Un bloc de 64 échantillons dure 1333 µs.** Ce projet ne tient pas en temps réel sur un seul
  fil. Avec 8 fils, il en occupe un cinquième.
- **Choix retenu : les compteurs de dépendances.** Quand un nœud est lent, un bloc prend 7 à 37 %
  de temps en moins qu’avec des niveaux, à partir de 4 fils. Sans nœud lent, les deux méthodes se
  valent. Un seul cas favorisait les niveaux, à 4 fils et 128 échantillons ; l’écart disparaît
  quand les fils restent sur la même puce du processeur.
- **Sans exécuteur, rien ne change** : 37,1 µs contre 38,2 µs pour la 0.5.0 sur des graphes tirés au hasard,
  avec les mêmes échantillons.

Tous les cas sont dans les [mesures](Measurements.md).

## Fichiers repris de CyDaw

| Fichier de CyDaw | Dans CyDSP | Reprise |
|---|---|---|
| `include/cydaw/engine/ChannelLayout.h` | `ChannelLayout.h`, `ChannelLayout.cpp` | Ordres des canaux et règles de conversion, réécrits pour des formats de toute taille |
| `include/cydaw/engine/AudioRenderPlan.h`, `src/engine/AudioRenderPlan.cpp` | `src/detail/GraphPlan.h`, `src/processors/GraphPlan.cpp` | Principe des versions qui se suivent (`follow`, `takeOver`, `closeFor`), réécrit |

`docs/GRAPH_SYSTEM.md`, `src/native_plugin/NativeRuntime.cpp` et `tests/GraphLiveEditTests.cpp`
ont servi de description, sans copie. Dans Git, ces fichiers n’ont qu’un auteur, le propriétaire,
qui a accepté leur passage sous licence MIT le 26 décembre 2026.

## Ce qui reste à vérifier

- **ARM en exécution** : la bibliothèque se compile pour Windows ARM64 et Android ARM64, mais les
  tests n’y ont pas été lancés. Rien n’a été vérifié sous macOS.
- **Conditions réelles** : ni VST, ni carte son, ni les fils de CyAudioCore n’ont encore servi avec
  `LiveGraph`.
- **Mode flottant des fils** : l’identité au bit près suppose que tous les fils de l’hôte utilisent
  le mode du fil audio. `RenderCrew` annonce le faire.

Le détail des configurations est dans la [validation](Validation.md).
