---
id: api-synthesis
title: Génération sonore
description: Génération sonore
section: Référence API
kind: api
order: 1006
sourceRevision: 1
parent: api
---

| En-tête | Rôle |
| --- | --- |
| [AdvancedSynthesis.h](doc:api-synthesis-advancedsynthesis) | FM/PM, synchronisation, unisson, enveloppes multisegments, LFO sample-and-hold et sources procédurales. |
| [ContactExciter.h](doc:api-synthesis-contactexciter) | Excitation de contact en force/vitesse/impulsion pour impacts, glissement, roulement et archet. |
| [Granulator.h](doc:api-synthesis-granulator) | Voix de grains bornées sur samples préparés et nuages planifiés reproductibles. |
| [LiveGranulator.h](doc:api-synthesis-livegranulator) | Historique circulaire live préparé, freeze et grains avant/arrière routés indépendamment. |
| [PhysicalModels.h](doc:api-synthesis-physicalmodels) | Cordes et tubes Karplus–Strong/guides d’ondes, banques modales et modes de membranes/plaques. |
| [SampleData.h](doc:api-synthesis-sampledata) | Samples copiés en mémoire, mips antirepliement préparés, interpolation et fondus de boucles. |
| [SoundModel.h](doc:api-synthesis-soundmodel) | Modèles partagés de notes enregistrées, et la voix qui les joue. |
| [SourceBatch.h](doc:api-synthesis-sourcebatch) | Emplacements de sources fixes, banques de samples/tables partagées, voix sinus SIMD et gains multicanaux. |
| [Wavetable.h](doc:api-synthesis-wavetable) | Tables préparées par bandes harmoniques et banques d’oscillateurs antirepliement sélectionnées par bloc. |
