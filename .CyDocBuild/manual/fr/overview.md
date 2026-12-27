---
id: overview
title: CyDSP 0.7.0
description: Choisir et assembler les traitements audio numériques.
section: Bien démarrer
kind: guide
order: 0
sourceRevision: 7
previous:
next: installation
---

## Ce que vous pouvez construire {#purpose}

CyDSP est une bibliothèque C++20 de traitement numérique du signal audio. Ses processeurs float/double s’utilisent dans un effet, un synthétiseur, un DAW, un jeu vidéo ou un moteur audio. Elle fournit filtres, dynamique, convolution, traitements spectraux, synthèse, sampling, analyse, restauration et son 3D avec un stockage préparé et une API planaire commune.

Commencez par l’[installation](doc:installation), puis une [première chaîne de traitement](doc:quickstart). Lisez les [contrats de traitement](doc:contracts) avant de raccorder un callback temps réel. La [référence de l’API](doc:api) couvre tous les en-têtes publics, avec champs de configuration, signatures exactes et arguments par défaut.

## Choisir votre point de départ {#getting-started}

Vous découvrez la bibliothèque ? Suivez **[compiler et lier](doc:installation) → [premier gain stéréo](doc:quickstart) → [contrats de traitement](doc:contracts) → [intégration dans l’hôte](doc:integration)**. Les liens précédent/suivant suivent ce parcours ; l’arbre regroupe les sujets par domaine.

Vous intégrez déjà de l’audio ? Consultez les [buffers et dispositions](doc:buffers), l’[automatisation](doc:parameters) ou les [graphes et sidechains](doc:graphs). En cas d’erreur retournée ou de son inattendu, ouvrez la [résolution de problèmes](doc:troubleshooting). Pour un type ou une signature exacte, utilisez la [référence C++ publique](doc:api).

## Trouver le bon domaine {#domains}

| Objectif | Guide |
| --- | --- |
| Filtrer, égaliser et contrôler les niveaux | [Filtres](doc:filters), [dynamique](doc:dynamics), [traitements non linéaires](doc:advanced-dynamics) |
| Réverbérer ou traiter des impulsions | [Convolution](doc:convolution), [choix des partitions](doc:convolution-options), [réverbération](doc:reverb) |
| Générer ou transformer un son | [Synthèse](doc:synthesis), [samples](doc:sampling), [granulation](doc:granular), [hauteur/durée](doc:pitch) |
| Adapter un clip à une session | [Tempo et tonalité](doc:analysis#whole-sound), [étirement de clips](doc:playback#stretch), [vitesse variable](doc:playback#speed) |
| Créer un instrument | [Cellules de filtrage](doc:filters#sample), [cellules de retard](doc:delay#cells), [modèles sonores](doc:sound-models), [réseaux denses](doc:neural-networks) |
| Modifier le routage pendant la lecture | [Formats de canaux](doc:mixing#layouts), [graphes modifiables](doc:graphs#live), [fils de l’hôte](doc:graphs#threads) |
| Examiner ou réparer l’audio | [Mesureurs](doc:metering), [analyse](doc:analysis), [diagnostic](doc:diagnostics), [restauration](doc:restoration) |
| Rendre l’audio d’un jeu dans l’espace | [Coordonnées](doc:spatial), [acoustique](doc:acoustics), [binaural](doc:binaural), [Ambisonics](doc:ambisonics) |

## Intégrer la bibliothèque {#integration}

CyDSP traite l’audio en mémoire. L’application fournit le callback audio, possède les flux et gère les services qui les entourent. CyAudioCore est un projet utilisant son API publique. CyDSP peut être lié directement à une autre application.

La version 0.7.0 est en développement. Les [limites des plateformes et modèles](doc:limits) distinguent les algorithmes disponibles des cibles restant à valider en exécution. Conservez les [notices MIT et tierces](doc:licensing) avec les logiciels redistribués.

## API publique {#api}

- [cydsp/CyDSP.h](doc:api-cydsp)
