# Optimisations des régressions d’intégration — 13 novembre 2026

Les régressions observées dans CyMetaSound ont conduit à optimiser le traitement
lié du compresseur, les primitives ADAA, les petites banques de filtres, le
mélangeur sans délai et l’historique direct du convolueur matriciel. Les
algorithmes restent préparés et sans allocation/libération, verrou ni I/O dans
les appels de traitement. Aucun changement global d’ISA ou de précision flottante.

## Mesures des composants CyDSP

AMD Ryzen 9 7900X, Windows x64, MSVC 14.38, Release, précision flottante stricte.
Le témoin est le code de production du commit `fda6bd3`, compilé avant modification.
Le banc utilise les mêmes paramètres et données pour les deux exécutables.
Trois paires de processus indépendants alternent avant/après, sur le processeur
logique 4. Chaque processus chauffe 256 blocs puis mesure neuf moyennes de 128
appels par cas. La valeur retenue est la médiane des médianes de ces moyennes.
78 cas, types float/double, blocs de 256 échantillons à 48 kHz.

Les durées sont en **microsecondes par bloc** ; plus petit est mieux.
Le facteur est **temps avant / temps après** : 3× signifie trois fois moins de
temps pour ce traitement et ces conditions. Il ne mesure pas le CPU global du jeu.

| Composant | Avant (µs) | Après (µs) | Facteur avant/après |
| --- | ---: | ---: | ---: |
| Compresseur stéréo lié, peak | 14.334 | 4.651 | 3.08× |
| ADAA tanh stéréo | 15.812 | 8.649 | 1.83× |
| ADAA wavefolder stéréo | 7.802 | 2.084 | 3.74× |
| EQ lissé 4 bandes | 10.076 | 4.488 | 2.24× |
| EQ lissé 8 bandes | 20.180 | 8.950 | 2.25× |
| Convolution stéréo 8192, scheduled 128/1024 | 16.359 | 15.092 | 1.08× |

[Données des 78 cas, empreintes des exécutables et contrôles](IntegrationHotspotOptimization.json).
Les opérations indépendantes du compresseur conservent leur chemin général ;
les gains annoncés pour les canaux liés ne leur sont pas transférables.

## Changements et attribution des coûts

- **Dynamique** : un seul détecteur et une seule courbe par échantillon lorsque
  les canaux sont liés et leurs enveloppes retenues égales. Les historiques
  différents après un passage indépendant restent sur le chemin général. La
  courbe hors du coude est évaluée dans le domaine linéaire ; les rapports 2:1 et
  4:1 emploient des racines carrées. Le vu-mètre en dB est calculé en fin de bloc.
- **Vu-mètre** : `minimumAppliedGain()` expose le minimum du gain détecteur avec
  makeup, avant le plafond du limiteur. L’adaptation peut supprimer ses divisions
  sortie/entrée par échantillon. Cette mesure conserve le dernier bloc non vide
  réussi ; les accès restent sérialisés par le propriétaire.
- **ADAA** : la primitive précédente est mémorisée et invalidée selon la forme,
  le mode direct et le passage par la limite du point milieu. Les changements de
  drive/biais conservent l’échantillon déjà transformé. La primitive n’est pas
  évaluée inutilement sur les segments constants.
- **Wavefolder** : réduction de phase bornée par une puissance de deux ; noyau
  temporel original en double précision dans les fichiers privés AVX2/AVX-512.
  Le traitement garde l’entrée précédente entre tuiles, traite les fins de blocs
  et conserve le chemin scalaire pour les autres backends.
- **EQ** : les banques mono/stéréo parcourent directement les plans audio.
  Elles évitent les conversions et les petits groupes SIMD insuffisamment remplis.
  La cascade lissée traite le bloc préparé et coupe aux frontières de transition.
- **Convolution** : historique direct contigu par tuile et parcours par route.
  Les produits, leur ordre, les partitions tardives et la latence restent inchangés.
- **Mélange parallèle** : le délai de capacité nulle copie les plans secs ; il
  évite les modulos d’un anneau de taille 1.

Le balayage des partitions précoces 32/64/128/256 a été conservé dans les mesures.
Changer uniquement cette taille ne résout pas le surcoût des IR courtes ; aucune
latence ou qualité supplémentaire n’a été substituée pour améliorer les chiffres.

## Fidélité et validation

Le rendu de contrôle comporte **1 003 520 valeurs**
float/double. L’écart absolu maximal avant/après vaut
**1.67e-16**. Les réorganisations de courbe du
compresseur changent l’arrondi double ; elles ne changent pas sa loi de transfert.
Ce contrôle ne remplace pas des écoutes sur des programmes musicaux variés.

Les tests indépendants couvrent les intégrales ADAA sans cache, les changements de
forme/drive/biais/antialiasing, les états liés/indépendants, sidechains, blocs vides,
paramètres de dynamique, limites et fins SIMD, erreurs transactionnelles, reset,
convolution directe et routage. Les régressions générales auditent aussi les
allocations/libérations des chemins temps réel.

Validation exécutée : MSVC, clang-cl, scalaire, AddressSanitizer, Quest 3 ARM64/NEON
et consommation du paquet statique installé. Le désassemblage contrôle l’isolation
ISA et l’absence de FMA implicite. Les mesures de gain ci-dessus concernent x64 ;
aucun nouveau gain de performances ARM n’en est déduit. Linux/macOS et exécution
SVE restent à valider séparément.

## Évaluation ISPC

ISPC 1.24.0, cible `avx2-i32x8`, FMA désactivée, sans tâches ni GPU.
Le prototype original de wavefolder est disponible dans
[tests/ispc](../tests/ispc/README.md), séparé de la production et du paquet installé.
Sur 204800 valeurs de contrôle, l’erreur mesurée est nulle.
Après optimisation du noyau C++ : **1.986 µs** contre
**1.924 µs** pour le prototype ISPC, dans ce microbanc.
L’écart d’environ 3.2 % provient d’une exécution ;
il ne constitue pas un gain généralisable ou statistiquement établi.

Le noyau C++ original reste utilisé en production, avec ses chemins de repli et
ses conventions communes. Le compilateur ISPC est un outil externe fourni
explicitement pour l’expérience. Les cinq adaptations MIT et leurs notices restent
inchangées ; aucune dépendance de production n’a été ajoutée.

## Reproduction

Activer explicitement `CYDSP_BUILD_MEASUREMENTS=ON` dans une construction de
validation, puis construire `cydsp_hotspot_measurements`. Lancer l’exécutable avec
un chemin de fichier binaire pour sauvegarder son rendu déterministe.

`scripts/compare_hotspots.py` compare deux exécutables créés avant/après, avec
`--before`, `--after`, `--output`, éventuellement `--logical-cpu 4`,
`--before-render` et `--after-render`. Les exécutables et rendus locaux restent
dans `build/hotspots-2026-11-13` et ne sont pas distribués avec la bibliothèque.

## Vérification dans les graphes Unreal

Même banc de 66 scénarios que le rapport CyMetaSound initial, six processus
indépendants alternés. UE 5.5.4 Editor Development Win64, même compilateur,
quantum MetaSound 480 frames, callbacks de 256 frames à 48 kHz. La valeur est
la médiane de trois processus, chacun retenant la médiane de sept moyennes de
512 callbacks. Les 13 tests d’intégration passent sans échec ni avertissement.

Les durées sont des microsecondes par callback amorti. La variation est
`(CyDSP / V2 - 1) × 100` ; négative = moins de temps CPU pour CyDSP.
V2 reste compilée en `/fp:fast`, CyDSP en `/fp:precise` ; les modèles peuvent
aussi différer. Il s’agit d’une comparaison des intégrations livrées.

| Graphe | V2 (µs) | CyDSP optimisé (µs) | Variation de temps / V2 |
| --- | ---: | ---: | ---: |
| EQ4 | 12.553 | 8.203 | -34.7 % |
| EQ8 | 20.598 | 12.286 | -40.4 % |
| Compressor | 6.331 | 12.071 | +90.7 % |
| Saturation | 16.303 | 13.739 | -15.7 % |
| Waveshaper | 4.914 | 12.430 | +153.0 % |
| Wavefolder | 7.171 | 5.644 | -21.3 % |
| Convolution.Stereo.8192 | 8.949 | 18.500 | +106.7 % |
| Convolution.Stereo.65536 | 41.300 | 26.742 | -35.3 % |
| Chain.ChannelStrip | 31.765 | 33.626 | +5.9 % |
| Chain.Master | 70.298 | 40.604 | -42.2 % |

La chaîne EQ4 → compresseur → saturation passe de +76 % dans le rapport initial
à +5.9 % dans la campagne finale. Les EQ, la saturation et le wavefolder passent
devant V2 ; le compresseur à 6:1, le Waveshaper et les IR courtes restent plus
coûteux. Aucun gain général ou identité sonore avec V2 n’est déduit.

Le rapport détaillé, son CSV et les six exécutions sont conservés dans le plugin :
`Tests/PerformanceComparison-V2-CyDSP-Optimized.fr.md` et
`Tests/Performance/CyDSPOptimization-2026-11-13`. Le rapport initial est conservé.
Les résultats consolidés et l’empreinte du manifeste figurent également dans le
JSON joint à ce document. Les phases de préparation, l’écoute, Shipping, le
périphérique réel, FPS et consommation mémoire ne sont pas mesurés ici.
