---
id: integration
title: Intégrer un DAW, plugin ou jeu
description: Raccorder callbacks, contrôles et scènes possédés par l’application.
section: Bien démarrer
kind: guide
order: 42
sourceRevision: 3
previous: contracts
next: graphs
parent: overview
---

## Frontière du callback audio {#callback}

Faites correspondre ProcessSpec au taux réel du flux, au nombre de canaux et au plus grand bloc de traitement. Si un callback peut dépasser ce maximum, découpez-le en sous-blocs bornés et conservez les offsets d’événements. Gardez les tableaux de pointeurs planaires vivants pendant chaque appel. Convertissez les entrées/sorties entrelacées via des buffers préparés de l’application si nécessaire.

Les services périphériques/MIDI/fichiers/formats de plugins appartiennent au moteur consommateur. Un processeur CyDSP n’enregistre pas de plugin, n’ouvre pas de périphérique et ne crée pas de fenêtre. CyAudioCore est un consommateur ; l’utilisation directe respecte les mêmes contrats publics.

## Chaînes pratiques {#recipes}

| Usage | Construction et responsabilité |
| --- | --- |
| Insert de DAW | Filtre préparé → dynamique → gain de sortie ; déclarer anticipation et latence FIR à l’hôte. |
| Réverbération convolution | Décoder/adapter le taux de l’IR hors thread → préparer MatrixConvolver → send/mix → vider la queue. |
| Instrument | Planifier les notes → posséder l’allocation des voix → oscillateurs/samples → enveloppe/filtre → réserve/limitation. |
| Émetteur de jeu | Convertir pose/unités → propagation/matériaux/chemins → source indépendante → binaural/HOA → retour de pièce. |
| Affichage de mesure | Traiter l’analyse → copier l’instantané du propriétaire → publier à l’UI par une file de l’application. |

## Reconfiguration {#reconfigure}

Préparez processeurs de remplacement et données immuables hors audio. Publiez une commande à propriété sûre ou préparez une transition autorisée ; ne remplacez/détruisez pas des contextes vivants depuis un autre thread. Lors d’un changement de taux/disposition, arrêtez ou faites une transition explicite puis repréparez tous les composants concernés. Évitez pertes de distance et Doppler doublés, ainsi que latence dry/wet non compensée.

## Traces de temps optionnelles {#tracing}

Depuis la version 0.4.7, CyDSP peut instrumenter Gain, Biquad, RealFft et TimeStretch avec [CyInsightLib 0.1.1](https://github.com/MrMybal/CyInsightLib/tree/v0.1.1). Installez un runtime commun compatible, configurez `CYDSP_ENABLE_INSIGHT=ON` et fournissez son préfixe par `CMAKE_PREFIX_PATH`. Le défaut reste OFF et ne demande aucun package de traçage. Les DLL/plugins instrumentés partagent un seul runtime.

L’application possède la session. Démarrez/arrêtez-la, collectez les snapshots et écrivez les fichiers hors callback audio. Préparez aussi les sites dynamiques et les tracks logiques hors traitement. Recompilez runtime et consommateurs avec les mêmes en-têtes. Lancez explicitement `python scripts/validate_cyinsight.py` pour la validation native ; `--source-dir` accepte un dossier local de développement. Voir la [procédure d’intégration complète](https://github.com/MrMybal/CyDSP/blob/main/docs/CyInsightIntegration.md).
