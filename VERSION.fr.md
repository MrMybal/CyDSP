# CyDSP 0.7.0


**EN DÉVELOPPEMENT.** Distribution sous forme de sources ; aucune release binaire publiée.

## Changements

### 0.7.0

Ajouts :

- `DelayCell` et `AllPassCell` : un retard mono sur la mémoire de l’appelant, pour les boucles qui calculent un échantillon à la fois. Lecture entière, linéaire ou cubique, passe-tout dont le retard bouge à chaque échantillon, état sauvegardé et restauré. Les valeurs sont celles de `CircularHistory`. En-têtes seuls. `designResonantShelfBiquad` règle un shelf par son Q.
- `ClipStretch` : étirement en flux, avec des courbes de vitesse et de hauteur. `beats` garde les attaques nettes, `texture` étire les nappes et les bruits. Tous les canaux restent alignés.
- `VariableSpeedPlayer` : lecture à toute vitesse, avant, arrière ou à l’arrêt, avec ou sans maintien de la hauteur. Les sauts, les boucles et les changements passent par un fondu. L’hôte fournit les échantillons par une fonction de lecture.
- `SoundAnalyzer` : tempo, premier temps, attaques et tonalité d’un son entier, donné par morceaux. Répond « pas de tempo » quand il n’y en a pas. L’analyse peut être interrompue.
- `SoundModel` et `SoundModelVoice` : un modèle sonore partagé (partiels, bruit, attaque, boucles, corde) et la voix qui le joue. C’est le calcul temps réel de CyASM.
- `DenseNetwork` et `DenseNetworkRunner` : un réseau de couches denses chargé depuis la mémoire, contrôlé, partagé entre les voix, calculé par échantillon ou par bloc. C’est le calcul temps réel de CyNAM.

Correction :

- Avec MSVC et Ninja, des fonctions standard compilées pour AVX2 ou AVX-512 pouvaient être utilisées par le code générique, qui risquait alors de s’arrêter sur un processeur sans ces instructions. Les projets Visual Studio n’étaient pas touchés.

Aucune fonction publique n’est retirée ni modifiée. `find_package` n’accepte qu’une même version mineure : les consommateurs demandent `CyDSP 0.7.0` et se recompilent. [État des dix besoins de CYNAPHOR](docs/CynaphorDelivery.fr.md).

### 0.6.0

Ajouts :

- `LiveGraph` : un graphe dont les nœuds, les connexions et les bus externes changent pendant la lecture. Un fil de contrôle prépare une nouvelle version, puis la publie. Les nœuds de même identifiant et de même contexte continuent sans remise à zéro et sont traités une fois par bloc ; seules les connexions passent par un fondu. Les retards d’alignement qui changent aussi. Un câblage qui formerait une boucle avec le précédent attend que celui-ci soit fermé.
- `GraphExecutor` : l’hôte peut prêter ses fils à `MultiBusGraph` et à `LiveGraph`. Un nœud démarre dès que ses entrées sont prêtes. Les échantillons et le statut renvoyé sont les mêmes quel que soit le nombre de fils. CyDSP ne crée aucun fil.
- `setGain`, sur les deux graphes, change le gain d’une connexion avec une rampe, sans nouvelle préparation.
- `GraphLimits` : la taille maximale d’un graphe se choisit à la préparation. Les valeurs par défaut gardent les anciennes limites.
- `ChannelLayout.h` : huit formats nommés de mono à 7.1, leurs 64 conversions pour `ChannelMatrix`, les directions des enceintes pour le VBAP et les poids de canaux pour la sonie. D’autres formats peuvent être décrits, sans limite à huit canaux. `defaultChannelMatrix` ne change pas.
- `DspNode::bypassed` : un nœud peut démarrer en bypass.

Changements :

- `designBiquad`, `designPeakingBiquad`, `designShelfBiquad`, `PeakingBiquadDesigner`, `PreparedExponentialAdsr` et le pas fractionnaire d’`ExponentialAdsr` sont complets dans les en-têtes. Les primitives par échantillon et leur préparation n’ont besoin que des en-têtes installés, sans la bibliothèque. Les coefficients et les enveloppes gardent les mêmes bits.
- `src/processors/BiquadDesign.cpp` n’existe plus. Un projet qui compilait ce fichier privé le retire et inclut `cydsp/processors/BiquadDesign.h`.
- `MultiBusGraph` utilise un nouveau moteur, commun avec `LiveGraph`. Ses sorties, son ordre d’appel et ses erreurs sont les mêmes qu’avant.

[Ce que CyAL, CyAudioCore, CyRTC et CyDAW doivent changer, et la preuve de chaque besoin](docs/CynaphorDelivery.fr.md). `find_package` n’accepte qu’une même version mineure : les consommateurs demandent `CyDSP 0.6.0` et se recompilent.

### 0.5.0

Corrections :

- `Adsr::setParameters` conserve la progression de l’étape en cours. Envoyer les réglages à chaque bloc ne relance plus l’enveloppe et n’empêche plus la fin du relâchement.
- Les bandes de `DynamicEqualizer` retirées puis remises, les modes de `ModalResonator`, les processeurs de `MultibandDynamics` et les voix de `PitchEffects` réactivés repartent d’un historique vide au lieu de rejouer une énergie ancienne.
- `LinkwitzRiley` et `Dehum` calculent en double précision pour les deux types d’échantillons. En `float`, les croisements graves et les réjections 50/60 Hz perdaient plusieurs décibels de précision aux taux élevés. Des réglages refusés à cause de l’arrondi `float` sont désormais acceptés. `TptFilter` refuse les modes inconnus.
- Les cordes et tubes de `Waveguide` compensent le retard de leur filtre de pertes : ils sonnaient jusqu’à 77 cents trop bas à 880 Hz. La synchronisation dure de `ModulatedOscillator` redémarre à l’instant exact entre deux échantillons.
- `SpectralPitchShifter` ne perd plus de niveau par annulation de phase entre bandes voisines, soit environ 3 dB près de la hauteur d’origine et davantage pour les grandes transpositions.
- Les grains en boucle reprennent après le fondu de boucle (`Granulator`) et suivent la boucle de l’échantillon (`SourceBatch`) ; `SampleData` ne mélange plus le début de la boucle aux positions situées après elle.
- `MultiBusGraph::setBypassed` termine son fondu quand la même demande est répétée à chaque bloc. `Resampler::setRates` rétablit le rapport nominal après `setRatio`. `EchoCanceller` accepte un résidu écrit exactement à la place du micro. Les durées d’atténuation de `DelayEffect` ne dépendent plus du taux d’échantillonnage.
- `LevelMeter` et `LoudnessMeter` se rétablissent après une crête extrême. Une phase de `Wavetable` arrondie à 1 ne lit plus au-delà de la table.
- Le lecteur SOFA compact borne la récursion, la taille des objets et les index de blocs : les fichiers malformés qui le faisaient planter, corrompaient la mémoire ou bouclaient sont refusés.
- Les fonctions auxiliaires compilées dans les fichiers AVX2/AVX-512/SVE restent locales : l’éditeur de liens ne peut plus les retenir pour un processeur dépourvu de ces instructions. `scripts/verify_simd.py` le contrôle.

Ajouts pour les boucles qui calculent un échantillon à la fois, préparés pour CyAPL ([guide](docs/SamplePrimitives.fr.md)) :

- `BiquadCell` et `PreparedBiquad` : les calculs de `Biquad` sans bloc, pour les boucles de rétroaction. Les réglages sont partagés et chaque voix garde sa mémoire.
- `PhaseWaveforms.h` : sinus, triangle, scie PolyBLEP et impulsion à largeur variable pour une phase gérée par l’appelant.
- `ExponentialAdsr` : enveloppe à étapes exponentielles et pas fractionnaires. `Adsr` garde ses courbes.
- `saveState` et `restoreState` reprennent un filtre ou une enveloppe dans une autre instance. Un état incompatible est refusé et la destination reste inchangée.

Une voix construite avec ces éléments coûte à peu près autant qu’une boucle écrite à la main. Les sorties des processeurs existants restent identiques au bit près.

Performances : suréchantillonnage polyphasé, fenêtres contiguës pour les FIR et les retards multiples, fenêtres triées du déclicker, routes de graphe groupées, tables de synthèse mises en cache et chemins inactifs. Les [mesures](docs/Measurements.md) donnent les gains par processeur. `Fir` évalue des groupes de 16 échantillons avec AVX2/AVX-512 : découper un flux en blocs différents peut changer les derniers bits.

La disposition privée de classes a changé : recompiler ensemble la bibliothèque et ses consommateurs. `find_package` n’accepte qu’une même version mineure : les consommateurs demandent `CyDSP 0.5.0`.

### 0.4.7 et versions antérieures

- **0.4.7** ajoute le traçage optionnel des implémentations avec le runtime publié CyInsightLib 0.1.1. L’application possède la session ; `Gain`, `Biquad`, `RealFft` et `TimeStretch` publient leurs portées de temps. `CYDSP_ENABLE_INSIGHT` reste désactivé par défaut, sans dépendance de traçage dans les builds ordinaires. Les packages instrumentés déclarent leur dépendance au runtime commun.
- Le script de validation explicite couvre les sources GitHub épinglées et les copies figées de dossiers locaux, les runtimes statique/partagé, l’identité audio ON/OFF, les consommateurs installés, les audits d’allocation et les tracks de coroutines. L’intégration 0.4.7 est exécutée sous Windows x64 ; les autres cibles de traçage restent à valider. Voir [intégration et résultats](docs/CyInsightIntegration.md).

- **0.4.6** corrige la lecture inversée des grains, la reprise de l’oscillateur après un chevauchement des sorties, les bornes de l’automation logarithmique, les blocs dry/wet vides et le bypass des graphes. Une loi de mixage ou de panoramique invalide, ou des coefficients de filtre antironflement non représentables, préservent désormais le réglage précédent. En spatialisation, le panoramique VBAP 3D retrouve sa continuité entre enceintes coplanaires, les retards inférieurs à un échantillon conservent le niveau d’un signal constant et le routage pondéré des portails tient compte de l’absorption du milieu. Les presets prennent en charge CMake 3.24.
- `MusicalAnalyzer` prépare une seule fois les poids Mel non nuls et les cosinus de la DCT. Sur le banc mono à 48 kHz, le temps par pas de 256 échantillons a baissé de 42,2 % sur Ryzen 9 7900X et de 31,5 % sur Quest 3. Les MFCC mesurés sont identiques à ceux de l’implémentation précédente sur chaque cible. [Mesures et conditions de test](docs/Measurements.md)

- 0.4.5 : retrait optionnel du délai acoustique commun minimal pendant la préparation HRTF. Un même décalage pour toute la banque conserve les écarts entre oreilles et directions ; `removedCommonDelayFrames()` expose l’avance réelle en frames au taux cible. Le timing de mesure reste conservé par défaut.

- 0.4.4 : Cascades neuronales spécialisées en double précision sur les noyaux SIMD CyDSP existants ; rendu explicite par groupes de quatre voix et mises à jour de designs groupées. Les cibles en fondu rejouent par défaut 512 échantillons d’entrée conservés (réglage 0–65536) ; poids et réponse statique inchangés. Recompiler ensemble bibliothèque statique et consommateurs.

- 0.4.3 : Interpolation HRTF sans allocation ; rendu HRIR direct/FFT/automatique avec historique d’entrée partagé, fondus entre filtres et sans latence de bloc ajoutée. Les deux préparations HOA fournissent les énergies de référence/décodage en champ diffus et un gain commun de compensation. Les moindres carrés causaux conservent leur faible latence ; le MagLS spectral conserve sa demi-FFT de retard déclarée.

- 0.4.2 : API HRTF neuronale native expérimentale : modèle partagé immuable, banques bornées en mémoire, prédiction SIMD, ITD compensé, cascades binaurales en double précision et fondus complets. Outils optionnels d’entraînement/export/validation à 48/96 kHz ; poids expérimentaux séparés.

- 0.4.1 : Sélection SOFA SADIE II originale optionnelle : KU100, KEMAR et un auditeur humain à 48 kHz, 81,38 Mo de mesures. Données/notices Apache-2.0 distinctes du code MIT. Installation explicite, contrôles d’intégrité et téléchargement séparé d’un corpus 96 kHz ignoré pour l’entraînement ; aucun renderer neuronal distribué ni changement de l’API de rendu.

- 0.4.0: Import SOFA optionnel depuis la mémoire, cache HRTF, égalisation en champ diffus, normalisation commune, index des directions voisines et profils de qualité HRTF explicites. Cœur MIT ; notices des lecteurs optionnels fournies.
- 0.4.0: Conception HOA MagLS/pondérée originale, max-rE optionnel, génération de banques HRIR analytiques et grille procédurale de Fibonacci ; latence et diagnostics numériques explicites.

- 0.3.2 : fusion SIMD du drive, du wavefolder direct et du mixage sur x64/ARM64. Compensation DC mise en cache lorsque la forme ou le biais change.
- 0.3.2 : quotients et calcul en dB du transient précis vectorisés, en conservant chaque appel scalaire à `std::pow(10, exposant)` et son exposant d’origine. Le mode précis NEON à deux voies conserve la boucle scalaire d’origine, plus rapide sur le Quest 3. EQ dynamique par paires de canaux indépendants, avec les mêmes récurrences doubles et le cache des coefficients/constantes inchangés.
- 0.3.2 : convolution sans copie d’entrée lorsque les buffers sont disjoints, sans double effacement des sorties réécrites et sans revalidation des vues internes déjà vérifiées. Publication SIMD des recouvrements des partitions ordinaires. Latence nulle, routage, alias et budgets de travail conservés.
- Signatures de traitement et qualité par défaut inchangées. Recompiler ensemble l’archive et ses consommateurs : la disposition privée de `MatrixConvolver` change. La tentative de fusion supplémentaire de la tanh a été écartée après un ralentissement sur les deux CPU mesurés ; le chemin par tuiles est conservé.

- 0.3.1 : partage des courbes de saturation et de dynamique entre AVX2, AVX-512, NEON ARM64 et SVE à longueur vectorielle variable. Ajout du cubic SIMD (direct et ADAA) et de l’évaluation vectorielle de tanh pour l’hystérésis, en conservant sa mémoire séquentielle. API publiques et politiques de qualité par défaut inchangées. NEON conserve la primitive scalaire mise en cache pour le cubic ADAA, plus rapide sur Quest ; son chemin direct utilise une passe SIMD fusionnée.
- 0.3.1 : fusion des travaux FFT progressifs avec une borne de 64 papillons, simplification du remplissage des partitions réelles partielles et publication vectorielle du recouvrement. Latence et budgets de travail conservés.

- Version 0.3.1. Le numéro de paquet était resté à 0.2.0 malgré plusieurs ajouts d’API ; il couvre désormais tout ce qui est listé ci-dessous. `find_package` n’accepte qu’une même version mineure : les consommateurs demandent `CyDSP 0.3.1` et recompilent leurs archives avec ces en-têtes. `cydsp/core/Version.h` donne la version à la compilation.
- Ajout de formes par bloc qui renvoient les mêmes échantillons que leurs appels unitaires : `Adsr::process` et `SampleData::render` (un seul choix de niveau mip par bloc, bouclage et fondu de boucle compris). `SpscQueue` avance ses index sans division entière.

- Saturation et dynamique évaluées par tuiles de 64 frames avec des noyaux x64 génériques en largeur (quatre doubles en AVX2, huit en AVX-512). Les ADAA tanh et atan renvoient la moyenne exacte entre échantillons consécutifs (erreur absolue proche de 1e-15, sans repli scalaire) ; les dynamiques non liées, avec sidechain, lookahead, expandeur et gate, l’égaliseur dynamique et le gain transitoire `fast` utilisent des courbes de transfert vectorielles ; la validation des entrées est sans branche. Résultats : [rapport des noyaux par tuiles](docs/TileKernelOptimization.fr.md).
- Ajout de l’option `ConvolutionConfig::spectralHead` pour MatrixConvolver : les partitions précoces entières convoluent leurs premiers taps avec les transformées du niveau précoce au lieu de la FIR directe, sans latence.
- Permutation de la FFT fusionnée avec ses deux premiers étages, fusion et mise à l’échelle vectorielles de l’inverse réelle, noyaux par plage dans les niveaux de convolution progressifs. Résultats identiques bit à bit à la transformée de référence.

- Ajout des sources groupées SIMD et banques partagées, préparation HRTF (onsets, alignement, conversion et interpolation), Ambisonics ordre 7 et rendu binaural HOA, diffraction, analyse détaillée d’IR, séparation harmonique/percussive, pitch spectral/formants, contacts physiques, annulation d’écho avec double parole et profils de qualité avec transitions préparées. Voir le [guide des API avancées](docs/AdvancedExpansionGuide.fr.md).

- Extension des dix lots DSP/3D : fondations, graphes multibus/PDC, propagation, pièces/réverbérations, binaural/VBAP/HOA, dynamique avancée, effets/synthèse, analyse musicale/physique et restauration/diagnostic. API originales MIT ; voir les [contrats et limites](docs/ExpansionGuide.fr.md).

- Ajout des API originales de synthèse granulaire et d’analyse audio : niveaux/corrélation, true peak, spectres/caractéristiques, bandes Mel/log, constant-Q et LUFS/LRA. Réutilisation des noyaux numériques CyDSP et du stockage préparé borné ; voir les [contrats et limites](docs/GranulationAndAnalysis.md).

- Bibliothèque de calcul DSP autonome, accessible par le namespace `cydsp`, les en-têtes publics `cydsp/` et les cibles CMake exportées.
- Sélection des bandes harmoniques des tables d’ondes une fois par bloc, calcul direct des gains du gate et réduction des calculs répétés de dynamique.
- Optimisation des copies, mises à l’échelle, accumulations pondérées et remplissages AVX-512, avec masquage des échantillons restants.
- Ajout de mesures répétées avant/après et de régressions indépendantes pour les résultats numériques, le cycle de vie et le temps réel. Les résultats et limites des cas mesurés figurent dans [Measurements.md](docs/Measurements.md).

## Plateformes et limites connues

Les régressions ont été exécutées sous Windows x64 MSVC/clang-cl et Android ARM64 sur Quest 3. Linux x64 dispose d’une couverture GCC 13 et Clang 18/libc++ dans une VM Ubuntu 24.04 sous VirtualBox, y compris avec les détecteurs d’erreurs mémoire et de comportements indéfinis. Les exécutables Linux ARM64 passent sous émulation QEMU en mode utilisateur, avec NEON et SVE à 128, 384 et 2048 bits. Windows ARM64 dispose d’une couverture de compilation statique. Le matériel Linux ARM64/SVE natif, macOS et l’exécution Windows ARM64 restent à vérifier. Pour les changements non publiés, seuls Windows x64 et x86 ont été exécutés ; Quest 3 et Linux restent à rejouer. ARM32 n’a pas été retesté. Voir [Validation.md](docs/Validation.md).

CyDSP fournit le traitement audio numérique au moyen de son API C++ publique. Les performances dépendent du CPU, du backend, des dimensions des blocs et des réglages ; les gains mesurés ne s’appliquent pas à l’ensemble de la bibliothèque.


Une sélection SADIE II optionnelle est fournie sous Apache-2.0, séparément du code MIT ; son installation est désactivée par défaut. Les autres jeux HRTF sont apportés par l’hôte. La diffraction utilise une approximation d’écran mince, l’annulation d’écho suppose un chemin linéaire et une référence alignée ; les formants, transitoires et analyses musicales demandent une évaluation selon les sources. Les [contrats avancés](docs/AdvancedExpansionGuide.fr.md) détaillent ces limites.

Aucune liste de release détaillée bug par bug n’est publiée. Signaler les problèmes reproductibles dans le [suivi des problèmes](https://github.com/MrMybal/CyDSP/issues).
