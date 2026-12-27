# Livraison pour CYNAPHOR : les dix besoins

CyDSP 0.7.0, 27 décembre 2026. Réponse à la fiche `CyDSPForCynaphor.fr.md`, écrite pour la
0.5.0 (commit `c82cb40`). Les besoins 1 à 4 datent de la 0.6.0, les besoins 5 à 10 de la 0.7.0.

**Les dix besoins sont faits et testés**, dans les limites que la fiche pose elle-même. Deux
points attendent une décision du propriétaire :

- **Besoin 6** : le « mode reconstruction » n’est pas défini. Il n’est pas développé.
- **Besoin 10** : le premier lot s’arrête aux couches denses. Les couches récurrentes et de
  convolution attendent le choix de l’architecture de CyNAM.

## Les dix besoins

| N° | Besoin | État | Test qui le prouve |
|---|---|---|---|
| 1 | Formats de canaux nommés et conversions | Fait | `tests/ChannelLayoutRegression.cpp` |
| 2 | Modifier un graphe pendant qu’il joue | Fait | `tests/LiveGraphRegression.cpp` |
| 3 | Répartir un graphe sur plusieurs cœurs | Fait | `tests/LiveGraphRegression.cpp`, `tests/GraphMeasurements.cpp` |
| 4 | Préparations utilisables depuis les en-têtes | Fait | `tests/HeaderOnlyClient.cpp`, `scripts/validate_primitives_package.py` |
| 5 | Retard par échantillon | Fait | `tests/DelayCellRegression.cpp`, `tests/HeaderOnlyClient.cpp` |
| 6 | Étirement Beats et Texture | Fait, sans le mode reconstruction | `tests/ClipStretchRegression.cpp` |
| 7 | Lecture à vitesse libre | Fait | `tests/VariableSpeedRegression.cpp` |
| 8 | Tempo, attaques et tonalité d’un son entier | Fait | `tests/SoundAnalyzerRegression.cpp` |
| 9 | Modèle sonore synthétique (CyASM) | Fait | `tests/SoundModelRegression.cpp` |
| 10 | Petit réseau de neurones (CyNAM) | Fait : premier lot, couches denses | `tests/DenseNetworkRegression.cpp` |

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
| Retard : mêmes valeurs que `CircularHistory` | `DelayCellRegression`, à tous les âges, au bit près |
| Retard : coût de 44 lectures cubiques, 8 entières, 28 écritures | [Section ci-dessous](#mesures-du-besoin-5) |
| Beats : attaques d’une boucle de clics étirée | `ClipStretchRegression`, écart de position mesuré |
| Texture : niveau d’un bruit étiré | `ClipStretchRegression` |
| Vitesse 1 : les échantillons de la source | `VariableSpeedRegression`, au bit près |
| Arrêt, marche arrière et sauts sans clic | `VariableSpeedRegression` |
| Clics de 60 à 200 BPM, avec et sans bruit, et un son sans pulsation | `SoundAnalyzerRegression` |
| Modèle sonore : même son que CyDaw | `SoundModelRegression`, contre des valeurs produites par CyDaw, et [comparaison sur 80 instruments](#comparaison-avec-cydaw) |
| Réseau : sorties égales à des valeurs de référence | `DenseNetworkRegression`, contre NumPy ; script `tests/data/neural/dense_reference.py` |

## Ce qui a été ajouté

- **Besoin 1** : `cydsp/processors/ChannelLayout.h`. `findLayout("5.1")`, `layoutMatrix`,
  `speakerDirections`, `loudnessWeights`.
- **Besoin 2** : `cydsp/processors/LiveGraph.h`. `publish` pour le fil de contrôle, `process` et
  `setGain` pour le fil audio.
- **Besoin 3** : `GraphExecutor`, `GraphLimits` et `GraphOptions`, dans
  `cydsp/processors/MultiBusGraph.h`. Valables pour `MultiBusGraph` et `LiveGraph`.
- **Besoin 4** : `cydsp/processors/BiquadDesign.h`, et la préparation de `PreparedExponentialAdsr`
  dans `cydsp/processors/Generators.h`.
- **Besoin 5** : `cydsp/processors/DelayCell.h`, `cydsp/math/Interpolation.h`, et
  `designResonantShelfBiquad` dans `BiquadDesign.h`. [Fiche](SamplePrimitives.fr.md#fiche-5--retard-et-passe-tout).
- **Besoin 6** : `cydsp/processors/ClipStretch.h`. Le temps est décrit par une fonction de l’hôte ou
  par des ancres (`StretchAnchors`). `prime` reprend après un saut ; `inputLatency` et
  `outputLatency` annoncent l’amorçage.
- **Besoin 7** : `cydsp/processors/VariableSpeedPlayer.h`. L’hôte donne une fonction `WindowReader`
  qui lit n’importe quelle fenêtre du son.
- **Besoin 8** : `cydsp/analysis/SoundAnalyzer.h`.
- **Besoin 9** : `cydsp/synthesis/SoundModel.h`.
- **Besoin 10** : `cydsp/neural/DenseNetwork.h`.

L’[exemple compilé](../examples/InstrumentModels.cpp) montre un instrument à 16 voix sur un modèle
sonore et un effet calculé par un réseau.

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
- **Corde de CyASM** : `Waveguide` ne peut pas remplacer la corde de CyDaw. Il lui manque la perte en
  shelf, les creux du corps et le niveau de départ de chaque harmonique. La corde de CyDaw a donc
  été reprise, à l’intérieur de `SoundModelVoice`.
- **Hauteur maintenue** : `VariableSpeedPlayer` la garde entre 0,3 et 3 fois la vitesse. En dehors,
  la hauteur suit la vitesse.
- **Moins de tempos inventés** : `SoundAnalyzer` répond « pas de tempo » plus souvent que CyDaw.
  `halfConfidence` et `doubleConfidence` disent si la moitié ou le double sont plausibles.

## Pour créer CyASM et CyNAM

Ces deux bibliothèques n’existent pas encore. CyDSP contient maintenant leur calcul temps réel ; le
reste est à écrire dans chacune.

| | CyASM (modèle synthétique) | CyNAM (modèle neuronal) |
|---|---|---|
| **Fourni par CyDSP** | `SoundModel`, `SoundModelVoice` | `DenseNetwork`, `DenseNetworkRunner` |
| **À écrire : créer le modèle** | Analyse d’un enregistrement vers des `SoundModelZone`. Dans CyDaw, c’est l’outil Python `tools/companion`. | Entraînement, en Python. `pack()` dans `dense_reference.py` écrit le format attendu. |
| **À écrire : le fichier** | Lecture et écriture du modèle. Le format `.cysound` de CyDaw est lu par `src/app/SoundModelFile.cpp`. | L’enveloppe du modèle : nom, fréquence d’échantillonnage, sens des entrées. Le bloc de poids a déjà sa version, sa taille et son contrôle. |
| **À écrire : l’instrument** | Polyphonie, réglages exposés, choix de la qualité | Entrées du réseau (échantillons passés, réglages), niveau, suréchantillonnage si besoin |
| **Contrôle des données** | `SoundModel::create` refuse toute table fausse | `DenseNetwork::load` refuse tout fichier faux |
| **Qualité réglable** | `setPartialLimit`, pendant le son | Un réseau plus petit ; `info()` annonce le coût |

- Un modèle se partage entre toutes les voix, et les voix ne le modifient pas.
- Un `SoundModelVoice` emprunte son modèle : la bibliothèque garde le `shared_ptr` tant qu’une note joue.
- Un effet neuronal qui a besoin d’une mémoire longue, comme un ampli, demandera sans doute des
  couches récurrentes ou de convolution. **C’est le choix à faire avant d’écrire CyNAM.**

## API cassées

CyDSP garde ses appels existants : aucune fonction publique n’a été retirée. Trois points peuvent
arrêter une compilation ; le deuxième et le troisième datent de la 0.6.0.

1. **Le numéro de version.** `find_package` n’accepte qu’une même version mineure.
2. **`src/processors/BiquadDesign.cpp` n’existe plus.** Son contenu est dans l’en-tête
   `cydsp/processors/BiquadDesign.h`.
3. **`MultiBusGraph::prepare` a une seconde forme.** Un dernier argument écrit `{}` devient
   ambigu : l’enlever, ou écrire `CpuBackend::automatic`.

`DspNode` gagne un dernier champ, `bypassed`. Les initialisations existantes restent valables.
**Tous les projets doivent être recompilés avec la bibliothèque et les en-têtes 0.7.0.**

| Projet | À changer |
|---|---|
| **CyAL** | `cmake/Native.cmake`, ligne 4 : `CYAL_CYDSP_VERSION` devient `0.7.0`. `tests/NativeTests.cpp`, ligne 330 : attendre `CyDSP 0.7.0`. Les retards par échantillon s’ajoutent avec `cydsp/processors/DelayCell.h`, sans rien lier. |
| **CyAudioCore** | `CMakeLists.txt` : ajouter `0.7` à `CYAUDIOCORE_CYDSP_SERIES`, sinon le paquet est refusé, et reporter à 0.8 le message sur les versions plus récentes. Pour Beats et Texture, écrire un `SourceStretchProcessor` autour de `ClipStretch`. Reste de la 0.6.0 : pour les sons avec un format connu, remplacer `defaultChannelMatrix` par `layoutMatrix` (`AudioAssets.cpp`, `SourceEngine.cpp`, `Synthesizer.cpp`). Trouver le format avec `cydsp::findLayout` et le nom de `channelFormatInfo` : les numéros des deux énumérations `Speaker` diffèrent. |
| **CyRTC** | Aucun changement de code. Recompiler avec le CyAudioCore correspondant. |
| **CyDaw** | Aucun changement obligatoire. Recompiler. Ses classes peuvent être remplacées une à une, voir ci-dessous. |

| Dans CyDaw | Dans CyDSP | À savoir |
|---|---|---|
| `TimeStretcher`, modes Beats et Texture | `ClipStretch` | Le mode tonal reste `TimeStretch` |
| `DeckPlayer` | `VariableSpeedPlayer` | Un saut attend la fin du fondu en cours |
| `analyse`, `detectTempo`, `detectKey` | `SoundAnalyzer` | Accepte de répondre « pas de tempo » ; la grille de temps et les couleurs restent à CyDaw |
| `SoundModelVoice` | `SoundModelVoice` | Mêmes champs de zone ; valeurs refusées si une table est fausse |

**Brancher les fils de CyAudioCore** : `RenderCrew::execute`, en cours d’écriture dans
CyAudioCore, a exactement la forme attendue.

```cpp
cydsp::GraphOptions options;
options.executor = {&crew, &cyaudio::RenderCrew::execute, crew.helpers() + 1};
```

**Vérifié le 27 décembre 2026**, sans rien modifier dans ces projets :

- **CyAL** : une copie, avec les deux lignes ci-dessus changées, se compile en entier. 95 de ses 97 tests
  réussissent. Les deux autres (`Builder.aCompilerThatHangsIsStopped` et
  `Cache.refusesDamagedFiles`) échouent aussi sur cette copie avec la 0.6.0.
- **CyAudioCore** et la partie audio de **CyRTC** se compilent avec les sources de CyDSP 0.7.0. Leurs
  tests n’ont pas été lancés.
- **CyDaw** n’a pas été recompilé.

**Tant que sa ligne 4 n’est pas changée, CyAL refuse de se configurer** : il lit les sources du dossier
`../CyDSP`, qui sont maintenant en 0.7.0.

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

## Mesures du besoin 5

Charge de la réverbération citée dans la fiche : 44 lectures cubiques, 8 lectures entières et
28 écritures par échantillon. Nanosecondes par échantillon, blocs de 64, médiane de 101 tours.
Ryzen 9 7900X, MSVC `/O2 /fp:strict`. Les trois versions donnent exactement les mêmes sorties.

| Type | Boucle écrite à la main | `DelayCell` | `CircularHistory` |
|---|---:|---:|---:|
| `float` | 207 | 209 | 500 (×2,4) |
| `double` | 190 | 189 | 487 (×2,6) |

À 48 kHz, cette charge occupe donc 1 % du temps d’un cœur.

## Comparaison avec CyDaw

Les deux programmes ont traité les mêmes sons, sur la même machine. CyDaw n’a pas été modifié.
Ces programmes de comparaison ne font pas partie du dépôt, car ils demandent les sources de CyDaw.

| Besoin | Mesure | CyDaw | CyDSP |
|---|---|---:|---:|
| 6, Beats | Plus grand décalage d’une attaque | 1,29 ms | 0,083 ms |
| 6, Beats | Niveau d’une note tenue | jusqu’à +0,75 dB | −0,22 à +0,10 dB |
| 6, Texture | Temps de calcul | 1,4 à 1,6 % | 0,17 à 0,23 % |
| 7, hauteur libre | Résidu ajouté à un son de 8 kHz | −33 dB | −99 dB ou mieux |
| 7, hauteur libre | Temps de calcul | **0,06 à 0,11 %** | 0,57 à 1,43 % |
| 7, hauteur gardée, vitesse 0,92 à 1,08 | Plus grand décalage d’une attaque | 10,6 à 25 ms | 9 à 10 ms |
| 7, hauteur gardée, vitesse 1,5 | Plus grand décalage d’une attaque | 25 ms | 24 à 25 ms |
| 7, hauteur gardée | Temps de calcul | 1,7 à 2,7 % | 0,1 à 1,5 % |
| 9, modèle sonore | Temps de calcul d’une voix, en moyenne | 1,18 % | 0,72 % |

- **Texture** a le même niveau dans les deux programmes, à 0,07 dB près.
- **La lecture à hauteur libre coûte 6 à 23 fois plus que dans CyDaw.** Elle lit la source avec 33
  points au lieu de 4. C’est ce qui supprime le repliement dans l’aigu.
- **Hauteur gardée** : à vitesse 1,5, une attaque peut bouger autant que dans CyDaw. L’écart moyen est de
  7 ms, contre 14 à 16 ms.
- **Tempo** : sur des clics de 60 à 200 BPM, `SoundAnalyzer` trouve le tempo exact jusqu’à un bruit de 0,2,
  pour des clics de 0,8. Avec un bruit de 0,3, il se trompe sur deux tempos sur dix. CyDaw
  ne donne aucun tempo sans bruit ni avec un bruit de 0,2. Avec un bruit de 0,05, il donne la moitié à
  120, 186 et 200 BPM. Il invente un tempo pour du bruit, un accord tenu ou des coups irréguliers.
- **Modèle sonore** : 218 notes ont été jouées dans les deux programmes, dont 200 avec les 80 modèles
  livrés avec CyDaw et 18 avec une corde fabriquée pour l’essai. L’écart reste sous
  **−132 dB** : c’est l’arrondi des calculs. Les 80 modèles sont acceptés par `SoundModel::create`.
  Aucun d’eux n’utilise la corde : seule la corde d’essai l’a vérifiée.

## Fichiers repris de CyDaw

| Fichier de CyDaw | Dans CyDSP | Reprise |
|---|---|---|
| `include/cydaw/engine/ChannelLayout.h` | `ChannelLayout.h`, `ChannelLayout.cpp` | Ordres des canaux et règles de conversion, réécrits pour des formats de toute taille |
| `include/cydaw/engine/AudioRenderPlan.h`, `src/engine/AudioRenderPlan.cpp` | `src/detail/GraphPlan.h`, `src/processors/GraphPlan.cpp` | Principe des versions qui se suivent (`follow`, `takeOver`, `closeFor`), réécrit |
| `include/cydaw/engine/TimeStretch.h`, `src/engine/TimeStretch.cpp` | `src/processors/ClipStretch.cpp` | Les deux algorithmes, Beats et Texture, réécrits en flux |
| `include/cydaw/engine/DjMix.h`, `src/engine/DjMix.cpp` | `src/processors/VariableSpeedPlayer.cpp`, `src/analysis/SoundAnalyzer.cpp` | Principe du lecteur et méthode d’analyse, réécrits |
| `include/cydaw/engine/SoundModel.h`, `src/engine/SoundModel.cpp` | `SoundModel.h`, `SoundModel.cpp` | Champs des zones, algorithme de la voix et corde, réécrits avec les mêmes valeurs |

`tests/data/soundmodel/CyDawReference.inc` contient des valeurs calculées par CyDaw. Le réseau de
neurones et ses noyaux sont nouveaux.

`docs/GRAPH_SYSTEM.md`, `src/native_plugin/NativeRuntime.cpp` et `tests/GraphLiveEditTests.cpp`
ont servi de description, sans copie. Dans Git, tous ces fichiers n’ont qu’un auteur, le propriétaire,
qui a accepté leur passage sous licence MIT le 26 décembre 2026.

## Ce qui reste à vérifier

- **ARM en exécution** : la bibliothèque se compile pour Windows ARM64 et Android ARM64, mais les
  tests n’y ont pas été lancés. Les nouveaux calculs NEON et SVE n’ont donc jamais tourné. Rien n’a
  été vérifié sous macOS.
- **Conditions réelles** : ni VST, ni carte son, ni les fils de CyAudioCore n’ont encore servi avec
  `LiveGraph`.
- **Écoute** : les nouveaux traitements ont été vérifiés par des mesures. Personne ne les a encore
  écoutés dans un projet réel.
- **Mode flottant des fils** : l’identité au bit près suppose que tous les fils de l’hôte utilisent
  le mode du fil audio. `RenderCrew` annonce le faire.

Le détail des configurations est dans la [validation](Validation.md).
