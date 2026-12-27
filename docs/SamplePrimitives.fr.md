# Primitives par échantillon pour les boucles de synthèse

Ces primitives servent à écrire une voix échantillon par échantillon, quand un calcul a
besoin du résultat précédent avant de recevoir l’entrée suivante. Elles ont été préparées
pour CyAPL, le futur langage audio de CyDAW, et fonctionnent dans n’importe quel programme
C++20. CyDSP n’a aucune dépendance vers CyAPL ou CyDAW.

| Besoin | API publique | En-tête |
| --- | --- | --- |
| Filtre biquad mono | `PreparedBiquad<T>`, `BiquadCell<T>` | `cydsp/processors/Biquad.h` |
| Coefficients d’un filtre | `designBiquad`, `designPeakingBiquad`, `designShelfBiquad`, `PeakingBiquadDesigner` | `cydsp/processors/BiquadDesign.h` |
| Shelf réglé par son Q | `designResonantShelfBiquad` | `cydsp/processors/BiquadDesign.h` |
| Retard et passe-tout | `DelayCell<T>`, `AllPassCell<T>` | `cydsp/processors/DelayCell.h` |
| Forme d’onde à phase externe | `sineAtPhase`, `triangleAtPhase`, `sawAtPhase`, `pulseAtPhase`, `centeredPulseAtPhase` | `cydsp/processors/PhaseWaveforms.h` |
| Enveloppe exponentielle | `PreparedExponentialAdsr`, `ExponentialAdsr` | `cydsp/processors/Generators.h` |
| Reprise d’état | `StateFormat`, `BiquadState`, `ExponentialAdsrState` | `cydsp/core/ProcessorState.h` |
| Reprise d’un retard | `DelayState` | `cydsp/processors/DelayCell.h` |

L’[exemple compilé](../examples/ReferenceVoice.h) assemble une scie, une enveloppe, un filtre
et un gain. Les [mesures](Measurements.md) et la [validation](Validation.md) portent sur cette voix.

## Règles communes

- **En-têtes seuls.** Depuis la 0.6.0, ces primitives **et leur préparation** sont complètes dans
  les en-têtes : un client qui n’utilise qu’elles n’a pas à lier la bibliothèque. La règle vaut
  pour les primitives à venir ; `tests/HeaderOnlyClient.cpp` la vérifie à chaque validation.
- **Trois sortes de données.** Les calculs sans état sont de simples fonctions. Les réglages
  préparés (`Prepared…`) se partagent entre toutes les voix. La mémoire d’une voix (`BiquadCell`,
  `ExponentialAdsr`) appartient à cette voix seule.
- **Validation.** Un réglage est validé quand il change. Un réglage refusé laisse le précédent en
  place et renvoie un `Status`. Les appels par échantillon ne valident rien et ne renvoient pas
  d’erreur.
- **Temps réel.** Aucune de ces fonctions n’alloue, ne bloque ni ne lève d’exception, y compris la
  préparation, la sauvegarde et la restauration. Les objets sont copiables et sans pointeur, sauf
  `DelayCell` et `AllPassCell`, qui désignent la mémoire de l’appelant.
- **Fils d’exécution.** Une mémoire de voix n’a qu’un propriétaire. Un réglage partagé peut être lu
  par plusieurs fils tant qu’aucun ne le modifie.
- **Latence.** Zéro frame pour toutes les primitives (`DspTiming::latencyFrames = 0`).
- **Dans une boucle, travailler sur des copies locales** des réglages et de la mémoire, puis
  réécrire la mémoire à la fin. Sinon le compilateur doit supposer que l’écriture de la sortie
  modifie la voix, et il recharge tout à chaque échantillon.

### Options de compilation du client

Le code de ces en-têtes est compilé **avec les options du programme client**. Avec les options
par défaut de MSVC, la cellule et `Biquad::process` donnent les mêmes bits. Avec
`/fp:fast /arch:AVX2`, l’écart mesuré sur un passe-bas résonant atteint 6,7e-6 en `float` et
1,7e-14 en `double` pour une crête de 2,3. Pour garder l’identité au bit près, le client évite
`fast-math` et la contraction FMA (`-ffp-contract=off` avec GCC et Clang).

`std::sin`, `std::exp` et `std::pow` viennent de la bibliothèque C du client : leurs derniers bits
peuvent changer d’une plateforme à l’autre.

## Fiche 1 : filtre biquad

```cpp
cydsp::PreparedBiquad<float> lowPass;   // partagé
cydsp::BiquadCell<float> memory;        // une par voix et par canal
status = lowPass.setCoefficients(design);
output = memory.next(lowPass, input + feedback * output);
```

| | |
| --- | --- |
| Calcul | Forme directe II transposée : `y = b0·x + z1`, `z1 = (b1·x − a1·y) + z2`, `z2 = b2·x − a2·y`, dans cet ordre et en précision `T`. |
| Entrées | Un échantillon `T`. Coefficients normalisés (`a0 = 1`, rétroaction soustraite), issus de `designBiquad`, `designShelfBiquad`, `PeakingBiquadDesigner` ou fournis par l’appelant. |
| Valeur initiale | Coefficients identité, mémoire nulle : la sortie est égale à l’entrée. |
| Validation | `setCoefficients` vérifie les valeurs finies, la représentation dans `T` et la stabilité avant puis après l’arrondi à `T`. Erreur : `invalid_argument`. |
| Entrée non finie | Non filtrée : un NaN entre dans la mémoire et y reste jusqu’à `reset()`. À contrôler en amont, comme avec `Biquad`. |
| Cadence | Audio pour `next`. Les coefficients peuvent changer à chaque échantillon ; la mémoire est conservée et rien n’est lissé. |
| État | `z1`, `z2`. `reset()` ne touche que cette cellule. |
| Équivalent par bloc | `Biquad<T>::process`, même fonction, mêmes bits. `saveState(canal, …)` et `restoreState(canal, …)` font passer un canal du bloc à la cellule et inversement. |

**Pour CyAPL : intégrable directement dans la boucle**, en neuf opérations. C’est la forme à
utiliser dès qu’il existe une rétroaction externe ou une modulation à l’échantillon. Par bloc sans
rétroaction, `Biquad` (coefficients communs aux canaux) ou `BiquadBank` (un filtre par voix) restent
de bons appels natifs. Un bloc d’une seule frame coûte environ quatorze fois la cellule : à éviter.

## Fiche 2 : formes d’onde à phase externe

```cpp
const double value = cydsp::sawAtPhase(phase, increment);
phase = cydsp::wrapPhase(phase + increment);
```

| | |
| --- | --- |
| Phase | En cycles, valeur quelconque, repliée dans `[0, 1[`. Une phase non finie, ou d’au moins 2^52 cycles, compte comme 0. |
| Incrément | Fréquence divisée par le taux d’échantillonnage, en cycles par échantillon, dans `[0, 0.5]`. Hors de ce domaine ou non fini : résultat **0**. À 0, la correction disparaît. |
| Largeur | En fraction de cycle, ramenée dans `[0, 1]`. NaN : résultat 0. |
| Sinus | `sin(2π·phase)`. |
| Triangle | −1 à la phase 0, +1 à la phase 0,5. Sans correction de repliement ; ses harmoniques décroissent en 1/k². |
| Scie | Monte de −1 à +1, saut à la phase 0 corrigé par PolyBLEP sur deux échantillons. |
| `pulseAtPhase` | +1 pendant `largeur` cycles depuis la phase 0, puis −1. Moyenne `2·largeur − 1`. |
| `centeredPulseAtPhase` | La même impulsion sans composante continue : niveaux `2 − 2·largeur` et `−2·largeur`. |
| État | Aucun. Mêmes arguments, même valeur. L’appelant gère l’avancement, le redémarrage et la modulation de phase. |

La correction PolyBLEP suppose un saut par passage à zéro de la phase. Avec une forte modulation
de phase ou de fréquence, passer l’incrément réellement parcouru, en valeur absolue et borné à 0,5.
Une synchronisation dure crée un saut supplémentaire que ces fonctions ne corrigent pas ;
`ModulatedOscillator` traite ce cas avec un suréchantillonnage.

`wrappedSaw(phase, increment)` est la même scie **sans aucune vérification**, pour une boucle qui
garde sa phase dans `[0, 1[` et a déjà validé son incrément avec `isPhaseIncrement`. Hors de ce
domaine, son résultat n’a pas de sens.

**Pour CyAPL : intégrable directement dans la boucle.** Les formes n’ont ni vue audio, ni
état. Le sinus garde un appel à la bibliothèque mathématique. Pour des oscillateurs autonomes par
bloc, `Oscillator` et `ModulatedOscillator` ne changent pas.

### Retrouver les formes de CyDAW

| CyDAW | CyDSP |
| --- | --- |
| Triangle | `-triangleAtPhase(phase)` : la polarité est inversée. |
| Scie | `sawAtPhase(phase, increment)`. |
| Impulsion sans composante continue | `centeredPulseAtPhase(phase, increment, width)`. |
| Impulsion entre −1 et +1 | `pulseAtPhase(phase, increment, width)`. |
| Fréquence en hertz | Diviser par le taux d’échantillonnage une fois, au changement de fréquence. |

Deux cas limites diffèrent. Une phase négative trop petite pour être distinguée de 1 après repli
donne 0, alors que CyDAW garde 1,0. Avec un incrément hors domaine, `pulseAtPhase` vaut 0, alors
que la fonction de CyDAW garde la composante continue `2·largeur − 1`.

## Fiche 3 : enveloppe exponentielle

```cpp
cydsp::PreparedExponentialAdsr shape;   // partagé
cydsp::ExponentialAdsr envelope;        // une par voix
status = shape.prepare(48000, 16);      // un point de contrôle toutes les 16 frames
status = shape.setParameters({.attackTimeConstant = 0.007, .sustain = 0.6});
envelope.noteOn();
level = envelope.next(shape);           // un pas entier
level = envelope.next(shape, 5. / 16);  // une partie de pas : fin de bloc ou événement
```

Chaque étape suit `niveau = cible + (niveau − cible) × conservé^fraction`, où `conservé` est la
part de l’écart qui reste après un pas : `exp(−pas / (constante × taux))`.

| | |
| --- | --- |
| Constantes de temps | En secondes, dans `[0, 86400]`. L’écart à la cible est divisé par e pendant cette durée. À 0, l’étape atteint sa cible en un pas. |
| Attaque | Vise `attackTarget` (1,3 par défaut, dans `[1.001, 1000]`) et se termine à 1. Elle dure `ln(cible / (cible − 1))` constantes de temps, soit 1,466 pour 1,3. |
| Déclin | Vise `sustain`, dans `[0, 1]`. Passe au maintien quand l’écart devient inférieur à `decayTolerance` (1e-4). |
| Maintien | Continue la même courbe. Un nouveau niveau de maintien est rejoint sans saut. |
| Relâchement | Vise 0. Revient au silence exact sous `releaseFloor` (1e-5). |
| `noteOn` | Démarre ou relance l’attaque **depuis le niveau courant**. |
| `noteOff` | Relâche depuis le niveau courant, même pendant l’attaque. Sans effet au repos. |
| Changement d’étape | L’étape se termine avec le pas qui franchit son seuil ; le reste du pas n’est pas donné à l’étape suivante. |
| Fraction | Au plus 1. Une valeur nulle, négative ou NaN ne fait rien. Tant que l’étape reste la même, les parties d’un pas s’additionnent exactement à l’arrondi près. |
| Cadence | `setParameters` peut être appelé entre deux pas, note en cours. Il coûte trois exponentielles et un partage entre les voix l’amortit. |
| État | Niveau et étape. La position à l’intérieur d’un pas appartient à l’appelant. |
| Validation | `invalid_spec` pour le taux ou le pas, `invalid_argument` pour un réglage, `not_prepared` avant `prepare`. |

Une note tenue avec un maintien nul se stabilise à 1e-30 (−600 dB) au lieu de 0. Cela évite les
nombres dénormalisés, très lents sur certains processeurs, sans test par échantillon. Le silence
exact est atteint après `noteOff`.

`Adsr` (segments droits de durée fixe) et `MultiSegmentEnvelope` gardent leurs courbes. Les
presets existants ne changent pas.

**Pour CyAPL : le pas entier est intégrable dans la boucle.** Le pas fractionnaire coûte une
puissance : l’appeler aux points de contrôle, pas à chaque
échantillon. À un pas de 16 frames, l’appelant relie les points par une droite, comme l’exemple.

### Retrouver l’enveloppe de CyDAW

| CyDAW | CyDSP |
| --- | --- |
| Pas de contrôle | `prepare(taux, 16)` |
| Attaque en secondes | `attackTimeConstant = max(1e-4, attaque / 1.466)` |
| Déclin, relâchement en secondes | `max(1e-4, durée / 4.6)` |
| Cible 1,3, seuils 1e-4 et 1e-5 | Valeurs par défaut |
| Pas partiel de `n` frames | `next(shape, n / 16.)` |

## Fiche 4 : reprise d’état en édition live

```cpp
const auto saved = oldCell.saveState();
if (newCell.restoreState(saved) != cydsp::Status::ok) { /* newCell est inchangée */ }
```

Un état contient des valeurs nommées, jamais les octets d’un objet ni un pointeur. Son
`StateFormat` indique le type de traitement (`kind`), la précision (`precision`) et la version de
ses champs (`version`). Ces nombres ne changeront pas de sens : l’hôte peut écrire les champs un
par un dans son propre format.

| Situation | Résultat, destination inchangée |
| --- | --- |
| Autre traitement ou autre précision | `unsupported_format` |
| Même traitement, champs d’une autre version | `incompatible_version` |
| Valeur non finie, hors bornes ou incohérente | `invalid_argument` |
| Canal inexistant (`Biquad`) | `channel_mismatch` |

- Sauvegarder et restaurer entre deux blocs, sur le fil propriétaire. Une lecture pendant le rendu
  donnerait un état mélangé.
- Avec les mêmes réglages, la suite est identique au bit près à celle d’une instance jamais
  interrompue. Avec d’autres coefficients, l’effet est celui d’un changement de coefficients à cet
  instant ; une transition audible reste possible.
- L’état ne contient ni les coefficients ni le taux d’échantillonnage. CyAPL compare ces réglages
  lui-même et décide de garder l’ancienne instance, de faire un fondu ou de repartir de zéro.
- Une conversion entre `float` et `double` est refusée. Elle ne serait pas une reprise exacte.
- Une phase externe n’a pas d’état CyDSP : l’hôte la garde avec ses variables. `VoiceState`, dans
  l’exemple, montre comment réunir filtre, enveloppe, phase et position dans le pas.

## Fiche 5 : retard et passe-tout

```cpp
std::vector<float> memory(cydsp::DelayCell<float>::memoryFrames(4800)); // préparation
cydsp::DelayCell<float> line;
status = line.attach(memory);
// Dans la boucle, sur une copie locale de la cellule :
line.push(input);
output = line.readCubic(age); // age 0 : le dernier échantillon écrit
```

| | |
| --- | --- |
| Mémoire | Celle de l’appelant, une puissance de deux ; `memoryFrames(âge maximal)` donne la taille. Elle doit durer plus longtemps que la cellule et ses copies. |
| Lectures | `read` (entier), `readLinear`, `readCubic` (Catmull–Rom), `readLagrange`. Mêmes valeurs que `CircularHistory` aux mêmes âges. |
| Âges | Linéaire à partir de 0, cubique à partir de 1. Rien n’est vérifié : l’appelant borne l’âge. |
| Passe-tout | `AllPassCell::next`, `nextLinear`, `nextCubic`. Le retard peut changer à chaque échantillon. Avec un retard entier, ce sont les valeurs d’un étage de `Diffuser`. |
| État | `saveState` écrit les échantillons dans un tampon de l’appelant ; `restoreState` les remet dans une mémoire aussi grande ou plus grande. |

Une réverbération avec 44 lectures cubiques, 8 lectures entières et 28 écritures par frame coûte
autant que la même boucle écrite à la main, et 2,4 à 2,6 fois moins qu’avec `CircularHistory`
([mesures](Measurements.md)).

`designResonantShelfBiquad(aigu, fréquence d’échantillonnage, fréquence, q, gain, résultat)` calcule
un shelf réglé par son Q, pour `PreparedBiquad`. Un Q de 0,707 donne la pente 1 de
`designShelfBiquad` ; au-dessus, la courbe forme une bosse près de la fréquence.

## Ce que le futur compilateur peut intégrer

| Primitive | Dans la boucle | Appel natif par bloc |
| --- | --- | --- |
| Cellule biquad | Oui, neuf opérations | `Biquad`, `BiquadCascade`, `BiquadBank` |
| Triangle, scie, impulsions | Oui | `Oscillator` |
| Sinus | Oui, avec un appel à `sin` | `Oscillator`, `SourceBatch` pour de nombreuses voix |
| Enveloppe, pas entier | Oui | Aucun pour cette courbe |
| Enveloppe, partie de pas | Appel natif aux points de contrôle | Sans objet |
| Réglages, sauvegarde, restauration | Entre deux échantillons ou deux blocs | Sans objet |

Un compilateur qui génère son propre code au lieu de passer par les en-têtes doit garder l’ordre
des opérations et la précision indiqués dans les fiches, sans contraction FMA. Il peut alors se
comparer au bit près à ces fonctions. C’est le test de conformité conseillé pour les deux modes,
compilation rapide et compilation native.

Deux enseignements utiles pour ce compilateur, observés avec MSVC 19.40 :

- Sans intégration forcée, MSVC laisse des appels dans la boucle et la voix coûte environ deux fois
  la boucle directe. Les fonctions concernées portent `CYDSP_ALWAYS_INLINE`.
- Un test de plus par échantillon dans l’enveloppe suffisait à déborder les registres. Les cas
  limites sont donc traités à la préparation.

## Compatibilité et actions pour les clients

- **Recompiler ensemble la bibliothèque et tous ses clients.** La disposition privée de
  `Biquad<T>` a changé. Ces ajouts font partie de la 0.5.0, dont les autres changements
  demandaient déjà cette recompilation. `find_package` n’accepte qu’une même version mineure :
  les clients demandent `CyDSP 0.7.0`.
- Aucune API publique n’est supprimée ni modifiée. Les sorties de `Biquad`, `BiquadBank`,
  `Oscillator`, `ModulatedOscillator` et `Adsr` sont identiques au bit près à celles du code
  précédent, et leur coût n’a pas augmenté.
- Nouveaux noms dans l’espace `cydsp` : un client qui écrit `using namespace cydsp` et possède déjà,
  par exemple, une fonction `polyBlep` peut rencontrer une ambiguïté.
- `CyDSP.h` inclut les deux nouveaux en-têtes. `Types.h` ajoute la macro `CYDSP_ALWAYS_INLINE`.
- Aucun changement n’a été fait dans CyDAW. Ses adaptateurs continuent de fonctionner après
  recompilation.

## Livré et reste à faire

**Livré et testé en C++** : les cinq fiches ci-dessus, la voix de référence, les tests de
régression, le banc de mesures et le contrôle du paquet installé.

**Non mesuré** : les performances d’un compilateur CyAPL, la fidélité d’un instrument CyDAW entier,
et l’exécution sur ARM, Linux ou Quest 3 pour ces ajouts.

**Extensions possibles, par ordre conseillé.** Aucune n’est commencée.

1. **Vectorisation entre voix.** `BiquadBank` calcule les filtres de plusieurs voix ensemble et
   `SourceBatch` groupe des sinus, tables et grains. Dans la voix de référence, séparer les passes
   pour utiliser `BiquadBank` coûte **autant ou plus** que la boucle simple à partir de 16 frames,
   avec MSVC comme avec clang : les passages en mémoire annulent le gain. Il faudrait vectoriser aussi la scie et l’enveloppe. À décider sur le
   profil d’un instrument réel.
2. **Cascades préparées.** `BiquadCascade` couvre le bloc. Par échantillon, un tableau de cellules et
   un tableau de réglages suffisent. Pas d’ajout proposé sans mesure contraire.
3. **Filtres à rétroaction non linéaire.** `LadderFilter` applique une saturation en entrée, par
   bloc. Une saturation dans la boucle peut déjà s’écrire avec la cellule et un retard d’un
   échantillon. Le reste relève du timbre, donc des bibliothèques musicales.

## Reproduire les contrôles

```powershell
cmake -S . -B build/cyapl-validation -G "Visual Studio 17 2022" -A x64 -DCYDSP_BUILD_TESTS=ON -DCYDSP_BUILD_MEASUREMENTS=ON -DCYDSP_COMPILE_CHECKS=ON
```

```powershell
cmake --build build/cyapl-validation --config Release
```

```powershell
ctest --test-dir build/cyapl-validation -C Release --output-on-failure
```

```powershell
build/cyapl-validation/Release/cydsp_sample_measurements.exe 301 7 > build/sample-primitives.json
```

Le premier argument est le nombre de tours mesurés, le second la graine de l’ordre aléatoire. Le
programme s’arrête avec une erreur si deux variantes d’un même calcul ne donnent pas la même sortie.

Pour le chemin scalaire, ajouter `-DCYDSP_ENABLE_SIMD=OFF` dans un autre dossier. Pour le paquet
installé et son client indépendant :

```powershell
python scripts/validate_primitives_package.py
```
