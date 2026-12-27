---
id: limits
title: Plateformes, capacités et limites des modèles
description: Distinguer algorithmes disponibles, cibles et hypothèses des modèles.
section: Référence / Aide et limites
kind: guide
order: 44
sourceRevision: 7
previous:
next: licensing
---

## Cibles {#platforms}

| Cible | Périmètre actuel |
| --- | --- |
| Windows x64 | Couverture en exécution MSVC/clang-cl ; chemins SSE2/AVX2/AVX-512 compilés selon CPU/OS. |
| Android ARM64 | Compilation et édition de liens vérifiées. Les essais sur Quest 3 avec NEON concernent une révision antérieure. Le Quest 3 ne dispose pas de SVE. |
| Windows ARM64 | Couverture de compilation statique ; exécution sur appareil à valider. |
| Linux x64 | Exécution Ubuntu 24.04 sous VirtualBox avec GCC 13 et Clang 18/libc++ ; SSE2/AVX2 et scalaire, y compris les détecteurs mémoire et de comportements indéfinis. |
| Linux ARM64 / SVE | Exécution QEMU en mode utilisateur dans la VM x64, NEON et SVE à 128, 384 et 2048 bits. Matériel Linux ARM64/SVE natif à valider. |
| macOS | Cible de sources ; exécution à valider pour cette version. |
| Windows x86 | Exécution sous MSVC avec SSE2 comme minimum requis. |
| ARM32 | Mode de compatibilité. Les noyaux en double précision peuvent utiliser le calcul scalaire. L’exécution reste à vérifier pour cette révision. |

Les résultats Linux ci-dessus sont antérieurs à la version 0.6.0, sauf pour les tests des graphes, des formats de canaux et des processeurs ajoutés dans la 0.7.0, exécutés aussi sous Linux x64. Compilez pour l’ABI cible et mesurez les performances avec vos contenus, votre backend, vos réglages de qualité et vos tailles de bloc.

## Capacités préparées {#capacities}

| Domaine | Limite importante |
| --- | --- |
| Processeurs étendus usuels | Généralement 8–768 kHz, 1–64 canaux, bloc maximal jusqu’à 65536 frames ; certaines API sont plus petites. |
| SourceBatch | 1024 sources, 64 sorties et budgets explicites de stockage/banques. |
| Granulator | Jusqu’à 4096 emplacements ; aucun vol de voix implicite. |
| Chemins / pièces | 64 chemins et 10 s de retard préparé ; jusqu’à 32 réponses de pièces. |
| Ambisonics | Ordres 0–7, 1–64 canaux ACN/SN3D. |
| HRTF | Défaut 2048 directions/32768 frames d’entrée/2048 taps ; bornes de référence explicites 100000/65536/65536. Voir [SOFA](doc:sofa). |
| [Graphes](doc:graphs#topology) | Par défaut, `MultiBusGraph` et `LiveGraph` acceptent 256 nœuds, 4096 connexions et 32 bus par disposition. Réglez `GraphLimits` à la préparation. Chaque bus accepte jusqu’à 64 canaux. |

## Interpréter les modèles {#models}

La [sélection SADIE II optionnelle](doc:sofa#bundled) possède sa propre licence de données Apache-2.0. L’adaptation à l’auditeur et les droits des autres banques relèvent de l’application. Binaural analytique, diffraction sur écran mince, transferts de pièces, physique des contacts et estimations musicales sont des modèles réduits/heuristiques. True peak et sonie ne sont pas présentés comme des produits broadcast certifiés. L’annulation d’écho est linéaire et exige horloges/référence alignées. Choisissez les limites de chaque configuration et évaluez des contenus réalistes sans extrapoler depuis un signal synthétique unique.
