---
id: graphs
title: Graphes DSP et compensation de latence
description: Connecter processeurs préparés, sidechains et transitions conservées.
section: Intégration temps réel
kind: guide
order: 36
sourceRevision: 5
previous: integration
next: troubleshooting
parent: contracts
---

## Préparer la topologie {#topology}

AudioGraph fournit un DAG monobus préparé. MultiBusGraph ajoute DspNode, DspBus et DspConnection avec ID de bus explicites locaux à chaque nœud. graphInputNode/graphOutputNode identifient les frontières externes. La préparation copie la topologie mais emprunte contextes/fonctions ; gardez-les vivants et sérialisés jusqu’au remplacement du graphe.

Par défaut, MultiBusGraph accepte au plus 256 nœuds, 4096 connexions et 32 bus par disposition. `GraphOptions::limits` fixe d’autres limites à la préparation. Les cycles sont rejetés. Déclarez le DspTiming fixe de chaque nœud et ses formes entrée/sortie. Les sidechains sont de vrais bus d’entrée, sans convention cachée sur les canaux principaux.

## Alignement, erreurs et transitions {#timing}

Les branches entrant dans un nœud et les sorties externes s’alignent sur la plus grande latence déclarée. Bypass garde le processeur chaud et utilise le bus principal 0 retardé à sa latence. Une queue infinie utilise SIZE_MAX ; les queues finies respectent les limites de chemin acceptées. Une erreur de callback réduit la sortie externe au silence sans annuler les états des nœuds antérieurs.

Vous pouvez rappeler `MultiBusGraph::setBypassed` à chaque bloc avec la même cible et la même durée. Le fondu se poursuit. Pour le raccourcir, demandez moins de frames qu’il n’en reste, ou zéro pour basculer immédiatement. `setGain` change le gain d’une connexion avec une rampe, selon la même règle.

GraphTransition conserve deux graphes préparés sous un budget de latence fixe : stage hors traitement, préchauffage par entrée vivante, puis fondu. Utilisez des contextes mutables indépendants entre graphes. Aucun graphe n’est détruit en fin de fondu ; remplacement/destruction ultérieurs se font hors callback. La latence reste fixe jusqu’à nouvelle préparation/staging. Le retard IIR dépendant de la fréquence et les effets créatifs de hauteur exigent une politique de temps au-delà d’une PDC entière.

## Modifier un graphe pendant la lecture {#live}

GraphTransition fait tourner deux graphes côte à côte : un processeur présent dans les deux serait traité deux fois. `LiveGraph` garde les processeurs et change le câblage autour d’eux :

```cpp
cydsp::LiveGraph<float> graph;
status = graph.prepare(spec);                                // Avant la lecture
status = graph.publish(inputs, outputs, nodes, connections); // Fil de contrôle, à tout moment
status = graph.process(inputBlocks, outputBlocks);           // Fil audio
```

Chaque publication décrit le graphe entier. Un nœud de même identifiant, de même contexte et de mêmes bus continue sans remise à zéro, avec un appel par bloc. Les connexions retirées se ferment en fondu, les nouvelles s’ouvrent en fondu, et les retards d’alignement qui changent passent aussi par un fondu. Un nouveau nœud tourne d’abord sans être entendu, jusqu’à l’arrivée de son signal. Si l’ancien et le nouveau câblage forment ensemble une boucle, l’ancien se ferme avant que le nouveau s’ouvre. Les bus externes peuvent changer aussi ; `process` les reçoit par identifiant.

Pendant une transition, fournissez à `process` les anciens et les nouveaux bus externes jusqu’à la stabilisation de la nouvelle version. Une entrée absente fournit du silence. Le graphe met à zéro toute sortie inconnue. Tous les blocs doivent avoir le même nombre de frames. Fournissez au moins une sortie et évitez tout recouvrement entre sorties.

Un seul fil de contrôle appelle `publish` hors du callback. Une publication remplace toute version en attente. En cas d’échec, les versions précédentes restent intactes. Chaque publication fixe ses propres gains et états de bypass. Pour les modifier ensuite, appelez `setGain` et `setBypassed` sur le fil audio dès que la connexion ou le nœud est actif.

**Détruire un processeur retiré.** Notez `publishedRevision()` après la publication qui le retire. Détruisez-le une fois que `settledRevision()` a atteint ce nombre. Il n’avance que si des blocs sont traités, ou avec `reset`.

## Utiliser plusieurs cœurs {#threads}

Utilisez `GraphOptions::executor` pour `MultiBusGraph` ou `LiveGraphConfig::graph.executor` pour `LiveGraph`. L’exemple ci-dessous prépare un `MultiBusGraph`. La fonction `run` de l’hôte doit appeler chaque indice de tâche une fois et attendre la fin de toutes les tâches avant de rendre la main. Elle peut utiliser le fil appelant. CyDSP ne crée aucun fil.

```cpp
cydsp::GraphOptions options;
options.limits.nodes = 1000;
options.executor = {&pool, runOnPool, workers}; // workers compte aussi le fil appelant
status = graph.prepare(spec, inputs, outputs, nodes, connections, options);
```

Un nœud démarre dès que ses entrées sont prêtes : un plugin lent ne retarde que ce qui dépend de lui. Chaque nœud additionne ses entrées dans un ordre fixe : les échantillons sont identiques au bit près quel que soit le nombre de fils, si tous utilisent le même mode flottant. Deux nœuds ne doivent pas partager un contexte. Un fil sans travail attend activement au lieu de dormir : donnez au plus un fil par cœur libre, et gardez les petits graphes sur un seul fil.

## Explorer un routage dry/wet {#routing}

Ce graphe illustratif sépare une entrée stéréo en branches sèche et traitée. L’effet déclare **128 frames** de latence ; le graphe compense la branche sèche avant mixage. Ces valeurs concernent l’exemple, pas tous les effets CyDSP. Définissez les vrais nœuds, bus et callbacks en C++ ; l’illustration ne traite pas d’audio.

Sélectionnez un nœud pour lire son rôle et son guide. **Explorer le graphe** active déplacement/zoom ; Échap revient à la lecture. La **Vue texte** liste chaque nœud et connexion sans navigation sur le canevas.

```graph
{"id":"dry-wet-routing","title":"Explorer un routage dry/wet","controls":"minimal","nodes":[{"id":"input","title":"Entrée du graphe","x":0,"y":80,"description":"Le même programme stéréo alimente les branches sèche et traitée.","outputs":[{"id":"audio","label":"Stéréo","type":"float"}],"href":"doc:buffers#views"},{"id":"wet","title":"Effet : 128 frames","x":300,"y":0,"description":"Effet illustratif déclarant 128 frames de latence. L’hôte fournit son callback et son contexte.","inputs":[{"id":"main","label":"Principal","type":"float"}],"outputs":[{"id":"audio","label":"Traité","type":"float"}],"href":"doc:contracts#timing"},{"id":"mix","title":"Mixer les branches alignées","x":600,"y":80,"description":"MultiBusGraph retarde la branche sèche de 128 frames avant ce nœud. Le callback de mixage de l’hôte combine les entrées alignées avec les gains choisis.","inputs":[{"id":"dry","label":"Bus sec","type":"float"},{"id":"wet","label":"Bus traité","type":"float"}],"outputs":[{"id":"audio","label":"Mixage","type":"float"}],"href":"doc:mixing"},{"id":"output","title":"Sortie du graphe","x":900,"y":80,"description":"Cet exemple a 128 frames de latence déclarée totale si le mixeur n’en ajoute pas. Signalez-la à l’hôte.","inputs":[{"id":"main","label":"Stéréo","type":"float"}],"href":"doc:integration#callback"}],"links":[{"from":["input","audio"],"to":["wet","main"]},{"from":["input","audio"],"to":["mix","dry"]},{"from":["wet","audio"],"to":["mix","wet"]},{"from":["mix","audio"],"to":["output","main"]}]}
```

## API publique {#api}

- [cydsp/processors/AudioGraph.h](doc:api-processors-audiograph)
- [cydsp/processors/LiveGraph.h](doc:api-processors-livegraph)
- [cydsp/processors/MultiBusGraph.h](doc:api-processors-multibusgraph)
