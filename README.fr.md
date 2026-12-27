<table width="100%">
  <tr>
    <td width="300" align="left" valign="top">
      <a href="https://mrmybal.github.io/CyDSP/Documentation.html#/fr/overview">Manuel</a><br>
      <a href="https://github.com/MrMybal/CyDSP">GitHub</a><br><br>
      <sub>README</sub><br>
      <a href="README.md">English</a> · <a href="README.fr.md">Français</a>
    </td>
    <td width="400" align="center" valign="middle"><strong>CyDSP</strong><br><sub>C++20 DSP · x64 / ARM64</sub></td>
    <td width="300" align="right" valign="top">
      <p><sub>Licence</sub><br><a href="LICENSE"><strong>MIT</strong></a></p>
      <p><sub>Version</sub><br><a href="VERSION.fr.md"><strong>0.7.0</strong></a><br><strong><sub>En dévelop&shy;pement</sub></strong></p>
    </td>
  </tr>
</table>

<h1 align="center">CyDSP</h1>

**CyDSP est une bibliothèque C++20 de traitement numérique du signal audio.** Elle fournit des algorithmes réutilisables pour les effets, l’égalisation, la synthèse, l’analyse audio et le son 3D, avec une API float/double commune et des implémentations SIMD pour x64 et ARM64.

> **EN DÉVELOPPEMENT · 0.7.0**
>
> **Vous utilisez la 0.4.x, la 0.5 ou la 0.6 ?** Demandez `CyDSP 0.7.0` dans `find_package`, réinstallez la bibliothèque statique et recompilez chaque application et plugin avec les en-têtes correspondants. Le paquet CMake exige la même version mineure. [Guide de mise à jour](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/installation/upgrade) · [Notes de version](VERSION.fr.md)
>
> Avec la 0.7.0, vous pouvez [étirer une boucle de batterie ou lire un clip à l’envers](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/playback), [estimer le tempo et la tonalité](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/analysis/whole-sound), [jouer un instrument modélisé](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/sound-models) ou [exécuter un réseau dense](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/neural-networks).
>
> Vous écrivez une boucle de rétroaction ? Les [cellules de filtrage](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/filters/sample) et les [cellules de retard](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/delay/cells) fonctionnent avec les seuls en-têtes installés. Consultez la [voix de référence](examples/ReferenceVoice.h) et le [guide des primitives par échantillon](docs/SamplePrimitives.fr.md).

## À propos de CyDSP

CyDSP permet de filtrer, transformer, générer, analyser et spatialiser l’audio dans un DAW, un jeu vidéo, un plugin audio ou un moteur personnalisé. Ses processeurs partagent les mêmes vues audio planaires, conventions de préparation et briques numériques : FFT, filtres, convolution, rééchantillonnage, interpolation et opérations vectorielles.

Les processeurs et leur stockage se préparent avant le callback audio, puis traitent les blocs au moyen de `AudioBlock<float>` ou `AudioBlock<double>`. `ProcessSpec` décrit la fréquence d’échantillonnage, la taille maximale des blocs et le nombre de canaux ; `AudioBuffer` fournit un stockage propriétaire aligné. Le traitement et la remise à zéro réutilisent la mémoire préparée, sans allocation, verrou ni entrée/sortie. Le [guide des contrats de traitement](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/contracts) précise les durées de vie, les changements de paramètres et la propriété entre threads.

Les processeurs peuvent être assemblés directement ou dans des graphes DSP multibus avec sidechains explicites et compensation de latence. [`LiveGraph`](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/graphs/live) permet de modifier le routage pendant la lecture en préservant l’état des nœuds conservés. Un [`GraphExecutor`](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/graphs/threads) facultatif répartit les nœuds indépendants sur les fils de l’hôte. Les sources peuvent partager les samples, tables d’ondes et HRTF préparés. Chaque processeur conserve son propre état de traitement mutable.

## Fonctionnalités

| Domaine | Traitements disponibles |
| --- | --- |
| **Filtres et égalisation** | Biquads/cascades, conceptions Butterworth, Chebyshev, elliptique et Bessel, FIR et EQ à phase linéaire, conversion FIR en phase minimale, filtres TPT/ladder, EQ dynamique, séparation en bandes complémentaires et filtres adaptatifs LMS/NLMS. |
| **Dynamique** | Compresseur, expandeur, gate avec maintien/hystérésis/anticipation, sidechain externe, compression multibande, de-esser, travail des transitoires et limiteur true peak suréchantillonné. |
| **FFT et traitement spectral** | FFT complexe/réelle, STFT publique analyse/synthèse, freeze spectral, vocodeur, morphing, filtrage spectral, décalage de fréquence et séparation harmonique/percussive à reconstruction complémentaire. |
| **Convolution et IR** | Convolution directe, partitionnée, non uniforme et MIMO partagé ; transitions d’IR préparées ; diagnostic des onsets, premières réflexions, clarté et décroissances/RT60 par bandes, avec correspondance nominale FDN. |
| **Fréquences d’échantillonnage** | Rééchantillonnage fixe/variable, interpolation sinc et polynomiale, primitives de délai fractionnaire/passe-tout, retards par échantillon sur la mémoire de l’appelant, suréchantillonnage FIR/FIR demi-bande/IIR et génération de fenêtres. |
| **Délais et modulation** | Délais fractionnaires et multitap, échos ping-pong/filtrés, chorus, phaser, flanger, vibrato, trémolo, autopan et wow/flutter. |
| **Effets non linéaires** | Mise en forme d’onde, écrêtage, rectification, saturation ADAA, wavefolding, asymétrie, saturation multibande et modèle d’hystérésis borné. |
| **Réverbération** | Schroeder, réseaux FDN, plaque de type Dattorro, ressort et réverbérations hybrides IR/FDN, avec diffusion, amortissement, freeze et shimmer selon le moteur. |
| **Synthèse** | Oscillateurs/tables à bandes limitées, FM/PM à fréquence audio, synchronisation avec suréchantillonnage, morphing de tables, unisson, enveloppes ADSR/multisegments, bruit et LFO reproductibles. |
| **Sampling et granulation** | Banques de samples préparées, lecture avec réduction du repliement spectral, fondus de boucles, lecture à vitesse libre avant/arrière avec ou sans maintien de la hauteur, grains manuels et nuages reproductibles, historique d’entrée live, freeze, grains avant/arrière et routage multicanal. |
| **Modèles de sons et réseaux** | Notes enregistrées décrites par leurs partiels, leur bruit et leur attaque, puis jouées à toute hauteur, vélocité et durée ; réseaux de neurones denses chargés depuis la mémoire, calculés par échantillon ou par bloc. |
| **Synthèse physique** | Karplus–Strong, guides d’ondes de cordes/tubes, résonateurs modaux et banques de modes de membranes/plaques ; excitateurs d’impact, glissement, roulement et archet avec unités physiques explicites. |
| **Hauteur et durée** | Harmonisation/doubleur et correction monophonique de hauteur ; transposition spectrale avec conservation des formants, phases de canaux liées et protection des transitoires ; étirement en flux des batteries et des textures avec courbes de vitesse et de hauteur ; traitement durée/hauteur/formants optionnel via `CyDSP::Stretch`. |
| **Analyse audio et musicale** | Peak/RMS/DC, corrélation stéréo, facteur de crête, true peak, LUFS/LRA, spectre/caractéristiques, bandes Mel/log, constant-Q, fondamentale/confiance YIN, attaques, tempo/battements, chroma, MFCC et estimation de tonalité ; tempo, premier temps, attaques et tonalité d’un son entier, analyse interruptible. |
| **Restauration et diagnostic** | Réduction de bruit spectrale, traitement du ronflement/clics et atténuation de résonances persistantes ; réponse fréquence/phase/retard de groupe, transfert/cohérence, THD/THD+N, signaux de mesure et déconvolution de sweeps. |
| **Annulation d’écho acoustique** | Référence distante mono, chemins NLMS indépendants par microphone, gel lié en double parole, contrôles d’adaptation et métriques de diagnostic. |
| **Son 3D et spatialisation** | Distance/directivité, atmosphère/milieux, Doppler, chemins acoustiques, pièces/portails, binaural analytique, HRTF partagées avec alignement des onsets/conversion/interpolation, VBAP, Ambisonics ACN/SN3D jusqu’à l’ordre 7, binaural HOA avec MagLS/max-rE optionnels, génération de HRIR analytiques/grilles de Fibonacci, import/cache SOFA optionnel, EQ en champ diffus, profils HRTF et approximation de diffraction sur écran mince ; prédiction/rendu HRTF neuronal natif expérimental, avec poids séparés. |
| **Infrastructure temps réel** | Lots de sources avec récurrences sinus SIMD et données partagées, mixage vectoriel, buffers/rampes, événements de paramètres à l’échantillon, graphes multibus, modification pendant la lecture, répartition facultative sur les fils de l’hôte, formats de canaux nommés et leurs conversions, alignement sidechain/PDC, fondus de graphes et profils de qualité communs. |

## Traitement temps réel et architectures CPU

CyDSP se compile en bibliothèque statique pour l’architecture cible. Les noyaux scalaires, SSE2, AVX2 et AVX-512 servent les cibles x64 ; NEON et SVE optionnel servent les cibles ARM64. La sélection se fait à la préparation selon le code compilé et les capacités CPU/OS. Un backend disponible peut aussi être demandé explicitement.

Le SIMD s’applique aux opérations adaptées, tandis que les filtres récursifs et les enveloppes conservent l’ordre de leurs états de traitement. Les réglages de qualité et de précision appartiennent aux processeurs concernés ; la bibliothèque portable conserve une compilation flottante précise, sans fast-math ni option globale propre au CPU local.

La suite DSP complète a réussi sous Windows x64 et x86. Sous Linux x64 avec WSL, les essais ont couvert les graphes et formats de canaux de la 0.6.0 ainsi que les six nouveaux tests de processeurs de la 0.7.0. La vérification se limite à la compilation pour Windows ARM64 et à la compilation et à l’édition de liens pour Android ARM64. Les nouveaux noyaux NEON et SVE des réseaux restent à valider en exécution. Voir la [validation par plateforme](docs/Validation.md).

## Projets utilisant CyDSP

**CyAudioCore** utilise CyDSP pour ses traitements audio numériques. Les applications et plugins peuvent également utiliser CyDSP directement au moyen de son API C++ publique.

Le [manuel CyDoc](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/overview) décrit les contrats des processeurs, les configurations prises en charge et les latences, avec une [référence des API C++ publiques](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/api) et des [guides de son spatial](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/spatial). Une [sélection HRTF SADIE II](data/hrtf/sadie-ii-v2-2/README.fr.md) optionnelle de 81,38 Mo est incluse sous Apache-2.0, séparément du code MIT ; les applications peuvent aussi apporter leurs propres mesures ; les modèles physiques et musicaux ont les limites précisées dans ces guides.

---

## Installation

Utilisez CMake 3.24 ou plus récent et un compilateur C++20 pour produire les bibliothèques statiques de l’ABI cible. `CyDSP::CyDSP` inclut `ClipStretch`, `VariableSpeedPlayer`, `SoundAnalyzer`, les modèles sonores et les réseaux denses. Ajoutez `CyDSP::Stretch` uniquement si vous utilisez `TimeStretch` pour régler la durée, la hauteur et les formants.

Après installation du package CMake, le lier à l’application :

```cmake
find_package(CyDSP 0.7.0 CONFIG REQUIRED)

target_link_libraries(MyApplication PRIVATE CyDSP::CyDSP)
# TimeStretch en option
# target_link_libraries(MyApplication PRIVATE CyDSP::Stretch)
```

SOFA optionnel : CYDSP_BUILD_SOFA construit CyDSP::Sofa ; CYDSP_BUILD_HRTF_ASSETS fournit seulement le cache/préparation. CYDSP_SOFA_COMPLETE ajoute un SDK HDF5/zlib externe pour les imports éditeur en double précision. Voir le [guide SOFA](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/sofa).

La banque mesurée optionnelle contient trois profils originaux à 48 kHz (KU100, KEMAR et H10), avec un dossier strictement inférieur à 100 Mo. Activez `CYDSP_INSTALL_HRTF_DATA=ON` pour installer les fichiers séparément des bibliothèques statiques ; `CyDSP_HRTF_DATA_DIR` désigne le dossier installé. L’hôte lit le fichier choisi hors callback audio. Un corpus d’entraînement plus large se télécharge explicitement dans build ignoré ; voir le [guide de la banque](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/sofa/bundled).

Les en-têtes publics se trouvent sous `cydsp/` ; `cydsp/CyDSP.h` les regroupe. Commencer avec l’[exemple de traitement](examples/Processing.cpp), l’[exemple granulation/analyse](examples/GranulationAndAnalysis.cpp), l’[exemple spatial/DAW](examples/SpatialAndDaw.cpp), l’[exemple modèle sonore/réseau](examples/InstrumentModels.cpp) ou l’[exemple HRTF partagées/sources groupées](examples/AdvancedAudio.cpp).

## Sources, compilation et bibliothèques nécessaires

Le dépôt inclut cinq adaptations numériques MIT figées, des lecteurs SOFA optionnels BSD-3-Clause/MIT et leurs notices complètes. La configuration ne télécharge aucune dépendance. C++20 et CMake sont nécessaires à l’utilisation de la bibliothèque ; Python sert uniquement aux scripts de compilation/validation du dépôt.

Depuis une copie du dépôt source, compiler et installer les bibliothèques statiques Windows x64 :

```sh
git clone https://github.com/MrMybal/CyDSP.git
cd CyDSP
cmake -S . -B build/release -G "Visual Studio 17 2022" -A x64
cmake --build build/release --config Release
cmake --install build/release --config Release --prefix build/install
```

Définir `CMAKE_PREFIX_PATH` dans l’application vers le préfixe d’installation choisi. Définir `CYDSP_BUILD_STRETCH=OFF` si seul le socle est nécessaire. Les tests, mesures et vérifications de compilation sont activés explicitement ; les builds de production créent des bibliothèques statiques. La bibliothèque portable ne requiert pas d’option d’architecture globale pour le CPU local.

L’essai [CyInsightLib : traçage et validation](docs/CyInsightIntegration.md) s’active avec `CYDSP_ENABLE_INSIGHT=ON` et un runtime commun installé. Il est désactivé par défaut ; les builds ordinaires ne requièrent pas CyInsightLib.

---

## Licence

CyDSP utilise la [licence MIT](LICENSE), copyright © 2026 MrMybal CyberAlien. Ses conditions permettent un usage commercial dans des produits à code fermé. Conserver les [notices tierces complètes](docs/Licensing.md) ; le tableau ci-dessous sert d’index. L’adaptation Stretch est utilisée uniquement par la cible optionnelle `CyDSP::Stretch`.

| Bibliothèque · sources | Licence · texte | Utilisation / périmètre |
| --- | --- | --- |
| [DSPFilters](https://github.com/vinniefalco/DSPFilters) | [MIT](third_party/licenses/DSPFilters.txt) | Équations de coefficients/prototypes adaptées à la préparation CyDSP ; traitement par ses filtres et cascades. |
| [FFTConvolver](https://github.com/HiFi-LoFi/FFTConvolver) | [MIT](third_party/licenses/FFTConvolver.txt) | Partitionnement et addition avec recouvrement adaptés à la convolution continue et MIMO, avec FFT et noyaux vectoriels CyDSP. |
| [r8brain-free-src](https://github.com/avaneev/r8brain-free-src) | [MIT](third_party/licenses/r8brain-free-src.txt) | Équations sinc fenêtré et fenêtres adaptées au rééchantillonnage CyDSP ; ce n’est pas l’algorithme SRC amont complet. |
| [signalsmith-linear](https://github.com/Signalsmith-Audio/linear) | [MIT](third_party/licenses/signalsmith-linear.txt) | Reconstruction FFT et normalisation STFT/fenêtres adaptées au socle numérique CyDSP. |
| [signalsmith-stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch) | [MIT](third_party/licenses/signalsmith-stretch.txt) | Algorithme durée/hauteur/formants adapté dans la cible optionnelle `CyDSP::Stretch` ; fichiers amont conservés comme provenance. |
| [Lecteur libmysofa](https://github.com/hoene/libmysofa) | [BSD-3-Clause](third_party/licenses/libmysofa.txt) | Importeur SOFA compact optionnel uniquement. |
| [miniz](https://github.com/richgel999/miniz) | [MIT](third_party/licenses/miniz.txt) | Décompression privée du lecteur compact. |
| [Sélection HRTF SADIE II](https://zenodo.org/records/12092466) | [Apache-2.0](third_party/licenses/SADIE-II-Apache-2.0.txt) + [notice](third_party/licenses/SADIE-II-NOTICE.txt) | Mesures optionnelles uniquement, hors archive C++. |
| SDK externe HDF5 / zlib | [BSD-3-Clause](third_party/licenses/HDF5.txt) / [Zlib](third_party/licenses/zlib.txt) | Importeur éditeur complet optionnel ; SDK non inclus. |

## Références et liens

Consulter le [manuel CyDoc en ligne](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/overview), ou ouvrir le [manuel hors ligne](Documentation/Documentation.html#/fr/overview) depuis une copie locale du dépôt. Conserver tout le dossier `Documentation/` ; la lecture ne demande ni serveur ni outils de génération installés. Le lecteur CyDoc 0.2.0 propose une recherche par section, des parcours guidés, des schémas agrandissables et un graphe de routage DSP explorable en anglais et en français.

- [Compiler et lier](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/installation) → [Premier gain stéréo](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/quickstart) → [Intégration dans l’hôte](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/integration).
- [Résolution de problèmes](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/troubleshooting) — symptômes, corrections et résultats attendus.
- [Manuel CyDoc complet](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/overview) — guides et API C++ publique.
- [Contrats de traitement](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/contracts) · [API C++ publique](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/api).
- [Granulation](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/granular) · [Analyse audio](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/analysis) · [Son spatial](https://mrmybal.github.io/CyDSP/Documentation.html#/fr/spatial).
- [Notes de version](VERSION.fr.md).
- [Dépôt des sources](https://github.com/MrMybal/CyDSP) · [Suivi des problèmes](https://github.com/MrMybal/CyDSP/issues).

<details>
<summary>Instructions IA</summary>

- [Guide séparé pour les assistants](Documentation/DocAI.md).
- [Rédaction et génération de la documentation](.CyDocBuild/README.md).

</details>
