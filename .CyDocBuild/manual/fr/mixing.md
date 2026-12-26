---
id: mixing
title: Gain, panoramique et routage
description: Router et mixer les canaux planaires avec des lois explicites.
section: Traitement audio / Filtres et niveaux
kind: guide
order: 9
sourceRevision: 2
previous:
next: filters
---

## Gain et panoramique {#gain}

Gain utilise l’amplitude linéaire ; `decibelsToGain` convertit les dB. Les rampes avancent une fois par frame pour tous les canaux et continuent entre blocs. Reset rejoint la cible courante. Choisissez explicitement la loi Panner/DryWetMixer : fondus à puissance constante et linéaires ont des milieux différents ; des signaux dry/wet corrélés peuvent dépasser l’unité en se sommant.

WaveShaper fournit les formes statiques élémentaires ; AdaaSaturator ajoute les choix avec antialiasing/mémoire décrits dans la [dynamique avancée](doc:advanced-dynamics). Bias ajoute un décalage continu ; il ne retire pas le DC.

## Matrices de canaux {#matrix}

Les coefficients ChannelMatrix sont indexés par sortie : `coefficients[out * inputChannels + in]`. Chaque sortie somme ses entrées pondérées. Les coefficients sont arrondis au format d’échantillon. La matrice n’applique d’elle-même aucun placement d’enceintes, aucune compensation de sonie, aucun écrêtage ni normalisation.

`setMatrix` conserve la forme et peut ramper une fois par frame. Une cible identique répétée conserve la progression. Reset rejoint la cible. Les alias exacts entre canaux autorisent permutations et mixages rectangulaires en place grâce aux copies d’entrée conservées ; recouvrements partiels et entre sorties échouent. Des entrées en lecture seule peuvent s’aliaser.

Utilisez les coefficients adaptés à l’application, ou ceux des formats nommés ci-dessous, et définissez leur réserve de niveau. Les coefficients nuls omettent leur entrée ; les grandes sommes non muettes peuvent déborder.

## Formats de canaux nommés {#layouts}

Un `ChannelLayout` est une liste ordonnée d’enceintes. Huit formats ont un nom, que `findLayout` retrouve :

| Nom | Canaux, dans l’ordre |
| --- | --- |
| `mono` | M |
| `stereo` | L R |
| `lcr` | L R C |
| `quad` | L R Ls Rs |
| `5.0` | L R C Ls Rs |
| `5.1` | L R C LFE Ls Rs |
| `7.0` | L R C Lb Rb Ls Rs |
| `7.1` | L R C LFE Lb Rb Ls Rs |

`layoutMatrix(from, to, coefficients)` écrit les gains attendus par `ChannelMatrix::setMatrix` :

```cpp
std::array<double, 12> gains; // 2 sorties, 6 entrées
auto status = cydsp::layoutMatrix(cydsp::channelLayouts::surround51,
                                  cydsp::channelLayouts::stereo, gains);
if (status == cydsp::Status::ok) status = matrix.setMatrix(gains, 480);
```

Une enceinte présente dans les deux formats est conservée. Un centre absent va à gauche et à droite à −3 dB. Une enceinte arrière absente va à l’autre enceinte arrière du même côté, sinon à l’avant du même côté à −3 dB. Le LFE est abandonné si le format d’arrivée n’en a pas. Le mono va à gauche et à droite à plein niveau ; vers le mono, le son est réduit en stéréo, puis chaque côté compte pour moitié.

`speakerDirections` donne les positions pour le VBAP et `loudnessWeights` les poids de canaux pour LoudnessMeter. Vous pouvez décrire d’autres formats, avec plus de huit canaux et des enceintes en hauteur. `defaultChannelMatrix` reste utile pour des canaux sans position : du 5.1 vers la stéréo, il ne garde que les deux premiers canaux.

## API publique {#api}

- [cydsp/processors/ChannelLayout.h](doc:api-processors-channellayout)
- [cydsp/processors/ChannelMatrix.h](doc:api-processors-channelmatrix)
- [cydsp/processors/Gain.h](doc:api-processors-gain)
- [cydsp/processors/Mixing.h](doc:api-processors-mixing)
