---
id: api-spatial
title: Audio spatial
description: Audio spatial
section: Référence API
kind: api
order: 1007
sourceRevision: 1
parent: api
---

| En-tête | Rôle |
| --- | --- |
| [AcousticPaths.h](doc:api-spatial-acousticpaths) | Emplacements stables de chemins acoustiques avec historique partagé, retards et gains trois bandes. |
| [AcousticRooms.h](doc:api-spatial-acousticrooms) | Transfert pièces/portails, interpolation de grilles de réponses et bus de réverbération conservés. |
| [Diffraction.h](doc:api-spatial-diffraction) | Gains de diffraction de bord/ouverture sur écran mince et filtre de bandes préparé. |
| [Doppler.h](doc:api-spatial-doppler) | Doppler par rééchantillonnage variable préparé et comptes explicites de flux. |
| [FdnReverb.h](doc:api-spatial-fdnreverb) | Réseaux de retards à rétroaction orthogonaux avec décroissance par bandes, diffusion et freeze. |
| [HybridReverb.h](doc:api-spatial-hybridreverb) | Réponse précoce par convolution préparée combinée à une queue FDN contrôlée indépendamment. |
| [NeuralHrtf.h](doc:api-spatial-neuralhrtf) | Champ directionnel HRTF neuronal natif expérimental et rendu binaural préparé. |
| [Sofa.h](doc:api-spatial-sofa) | Import SOFA optionnel depuis la mémoire, préparation float64 et cache HRTF portable. |
| [SpatialMath.h](doc:api-spatial-spatialmath) | Géométrie source/auditeur en mètres/radians, milieux, distance, Doppler, directivité et matériaux. |
| [SpatialRendering.h](doc:api-spatial-spatialrendering) | Binaural analytique/mesuré, préparation HRTF partagée, VBAP et Ambisonics ACN/SN3D d’ordre 7. |
