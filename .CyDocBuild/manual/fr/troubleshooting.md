---
id: troubleshooting
title: Résoudre les problèmes
description: Diagnostiquer formes, silence, latence, flux et spatialisation.
section: Référence / Aide et limites
kind: guide
order: 43
sourceRevision: 3
previous: graphs
next:
---

Commencez par le `Status` retourné, puis comparez une petite entrée connue et sa sortie. Lisez les erreurs dans un instantané possédé par l’hôte ; gardez journalisation et accès fichiers hors callback audio.

## Symptômes courants {#symptoms}

| Symptôme | Vérification et correction | Résultat attendu |
| --- | --- | --- |
| `not_prepared` | Préparez tous les membres avec succès ; repréparez les objets sources déplacés. | Un bloc valide retourne `ok`. |
| `channel_mismatch` / `block_too_large` | Respectez canaux et frames maximales préparés, sidechains compris ; découpez les blocs trop grands. | Chaque vue respecte sa forme préparée. |
| `partial_overlap` | Utilisez des vues exactement en place autorisées ou des buffers disjoints ; comptez les offsets de sous-blocs. | La même forme d’entrée est acceptée sans erreur de recouvrement. |
| Silence après erreur de graphe | Copiez le premier état de nœud en échec dans un instantané du propriétaire ; vérifiez la durée de vie des contextes. Corrigez avant de réessayer. | Les nœuds retournent `ok` et la sortie externe reprend. |
| Clics lors des changements | Utilisez les [rampes ou transitions autorisées](doc:parameters#smoothing) ; gardez les deux contextes vivants pendant le fondu. | La modification se termine sans discontinuité brutale. |
| Flanging dry/wet | Alignez la [latence fixe](doc:graphs#timing) ; examinez séparément la phase IIR dépendante de la fréquence. | Les décalages fixes sont compensés ; la coloration de phase restante est comprise. |
| Entrée rééchantillonnée perdue | Conservez le suffixe après `inputConsumed` ; publiez seulement `outputProduced`. | Le compte d’entrée reste correct quand la capacité de sortie change. |
| `ClipStretch` renvoie `would_block` | Vérifiez la [limite à atteindre dans la source](doc:playback#stretch) pour le prochain bloc de sortie. Gardez toute l’entrée en attente et complétez par des zéros après la fin du clip. | Le nouvel appel consomme l’entrée une seule fois. |
| La hauteur change malgré `keepPitch` | Vérifiez les [deux extrémités de la rampe de vitesse](doc:playback#speed). | La hauteur suit la vitesse si une extrémité atteint ou franchit la borne de 0,3× ou de 3×. |
| `SoundAnalyzer` indique zéro BPM | Après une analyse réussie, vérifiez la [plage de tempos et les indices de confiance](doc:analysis#whole-sound). | Un son sans pulsation régulière peut donner un résultat valide avec `bpm == 0`. |
| Queue de convolution absente | Continuez les zéros ou utilisez la vidange autorisée par le processeur ; ne faites pas reset avant. | La queue attendue se termine avant reset. |
| Déclenchement de grain refusé | Vérifiez réserve, offset d’événement et durée de vie de source/position. Réessayez selon la politique documentée. | Un déclenchement valide est accepté dès qu’une place est disponible. |
| Analyse initiale absente | Accumulez une fenêtre complète ; vérifiez hop et indicateurs de disponibilité. | Un résultat devient disponible après assez d’entrée. |
| LUFS retourne `would_block` | L’historique exact est plein. Dimensionnez la session à l’avance ou terminez/réinitialisez volontairement la mesure. | Le traitement reprend avec une capacité d’historique suffisante. |
| Direction HRTF mobile refusée | Le fondu précédent peut être actif ; regroupez/réessayez les mises à jour sans attente dans le callback. | La dernière direction est acceptée après la transition. |
| Direction ou vitesse 3D incorrecte | Convertissez [axes et unités](doc:spatial#coordinates), ordre du quaternion et vitesses radiales. | Une position connue devant/à gauche/en haut est rendue dans la bonne direction. |
| Échantillons différents selon le backend | Faites correspondre réductions, approximation, antialiasing et découpage FFT. Comparez avec une tolérance adaptée. | Les différences respectent le contrat numérique choisi. |

## Examiner une chaîne minimale {#minimal}

Relevez version, ABI, taux, canaux, découpage de blocs et réglages exacts. Réduisez à un processeur et un signal fini ; vérifiez Status avant d’interpréter la sortie. Faites correspondre les contrats numériques lors d’une comparaison : latence, topologie du détecteur et antialiasing. Un algorithme plus rapide au comportement différent constitue un autre choix de qualité.

```steps
{"items":[{"title":"Isoler l’étape en échec","body":"Utilisez l’[exemple de gain stéréo](doc:quickstart#run) avec une entrée finie connue, puis ajoutez les étapes une à une.","result":"Vous identifiez la première étape qui change l’état ou la sortie attendus."},{"title":"Vérifier le contrat","body":"Comparez taux, canaux, frames, alias, latence et réglages au guide de l’étape et à la [référence API](doc:api).","result":"L’échec est rattaché à une erreur d’entrée/configuration ou reproduit avec des arguments valides."},{"title":"Conserver un cas reproductible","body":"Relevez version exacte, ABI cible, backend, découpage des blocs et paramètres hors temps réel. Indiquez résultats attendu et obtenu dans un signalement.","result":"Un autre développeur peut répéter la même séquence de traitement."}]}
```

## Trouver de l’aide dans ce manuel {#manual}

Appuyez sur **Ctrl+K** pour chercher du texte, du code ou un nom d’API. Filtrez par guides ou API au besoin, puis effacez les filtres pour élargir les résultats. Les correspondances de section ouvrent le titre concerné. Changez de langue sur la même page ; utilisez l’arbre pour les sujets et les liens précédent/suivant pour le parcours choisi.

Hors ligne, ouvrez `Documentation.html` en conservant tout le dossier `Documentation/`. Si la navigation reste vide ou des ressources manquent, extrayez/copiez à nouveau le dossier complet avec son sous-dossier `DocData/`.
