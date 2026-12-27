---
id: threading
title: Propriété temps réel
description: Sérialiser les accès et publier des contrôles bornés.
section: Intégration temps réel
kind: guide
order: 5
sourceRevision: 2
previous: buffers
next: parameters
parent: contracts
---

## Un propriétaire par processeur mutable {#owner}

CyDSP ne crée pas de fil de traitement. Par défaut, confiez chaque instance mutable à un seul propriétaire et sérialisez les appels. Copiez les mesures à afficher dans des instantanés que l’application conserve. Confiez l’[analyse d’un son entier](doc:analysis#whole-sound) à un fil de travail, même si elle n’alloue aucune mémoire après la préparation.

Gardez les échantillons, les tableaux de pointeurs et les contextes de rappel à des adresses stables pendant leur utilisation. Une [SoundModelVoice](doc:sound-models#voice) emprunte son modèle jusqu’à la fin de la note, relâchement compris. Un [DenseNetworkRunner](doc:neural-networks#run) préparé conserve une référence partagée au réseau. Partagez les modèles et les poids immuables entre les voix et utilisez une voix ou un exécuteur distinct pour chaque appel simultané. Voir aussi la [préparation HRTF](doc:hrtf).

## Communication bornée {#queues}

`SpscQueue` exige exactement un producteur et un consommateur. Préparez sa capacité hors traitement ; vérifiez push/pop et définissez une politique de saturation. N’introduisez pas de valeurs exigeant une destruction temps réel sans protocole de propriété.

`AsyncConvolver` accepte explicitement un producteur préparant une IR en parallèle d’un consommateur audio. Trois emplacements conservés évitent attente et destruction de plans retirés dans le callback. Préparation, reset et destruction exigent l’arrêt des deux côtés. Traitez la pression de file comme un résultat normal.

Pour [LiveGraph](doc:graphs#live), un seul fil de contrôle appelle `publish`, `publishedRevision`, `settledRevision` et `timing`. Le fil audio gère `process`, `setGain`, `setBypassed` et `reset`. Arrêtez les deux avant de préparer, déplacer ou détruire le graphe.

Sans allocation ne signifie pas peu coûteux : grandes requêtes de sonie, interpolation HRTF, rotations HOA et conception de coefficients se planifient. `noexcept` ne constitue pas une borne de temps CPU.

## API publique {#api}

- [cydsp/core/SpscQueue.h](doc:api-core-spscqueue)
- [cydsp/processors/AsyncConvolver.h](doc:api-processors-asyncconvolver)
