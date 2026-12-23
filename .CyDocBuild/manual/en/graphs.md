---
id: graphs
title: DSP graphs and latency compensation
description: Connect prepared processors, explicit sidechains and retained transitions.
section: Realtime integration
kind: guide
order: 33
revision: 3
previous: integration
next: troubleshooting
parent: contracts
---

## Graph preparation {#topology}

AudioGraph supplies a prepared single-bus DAG. MultiBusGraph adds DspNode, DspBus and DspConnection with explicit bus IDs local to each node. graphInputNode/graphOutputNode identify external boundaries. Preparation copies topology but borrows processor contexts/functions; keep them alive and serialized until the graph is replaced.

MultiBusGraph supports at most 256 nodes, 4096 connections and 32 buses per layout. Cycles are rejected. Declare each node's fixed DspTiming and correct input/output shapes. Sidechains are real input buses rather than hidden main-channel conventions.

## Alignment, errors and transitions {#timing}

Branches entering a node and external outputs align to the greatest declared latency. Bypass keeps the processor warm and uses main bus 0 delayed to its declared latency. Unbounded tail uses SIZE_MAX; finite path tails are bounded by the graph's accepted limits. A callback error silences external output but cannot undo states of earlier nodes.

You can repeat `MultiBusGraph::setBypassed` with the same target and duration every block. The fade keeps running. Request fewer frames than remain to shorten it, or zero to switch immediately.

GraphTransition retains two prepared graphs under a fixed latency budget: stage outside processing, prewarm with live input, then crossfade. Use independent mutable contexts for the two graphs. No graph is destroyed at fade completion; later replacement/destruction occurs outside the callback. Latency stays fixed until new preparation/staging. Frequency-dependent IIR delay and creative pitch effects need an application timing policy beyond integer PDC.

## Explore a dry/wet route {#routing}

This illustrative graph splits one stereo input into dry and wet paths. The effect declares **128 frames** of latency; the graph compensates the dry route before mixing. These values describe this example, not every CyDSP effect. Define real nodes, buses and callbacks in C++; this illustration does not execute audio.

Select a node for its role and guide. **Explore graph** enables pan/zoom; Escape returns to reading. The **Text view** lists every node and connection without requiring canvas navigation.

```graph
{"id":"dry-wet-routing","title":"Explore a dry/wet route","controls":"minimal","nodes":[{"id":"input","title":"Graph input","x":0,"y":80,"description":"The same stereo program feeds the dry and wet paths.","outputs":[{"id":"audio","label":"Stereo","type":"float"}],"href":"doc:buffers#views"},{"id":"wet","title":"Wet effect: 128 frames","x":300,"y":0,"description":"Illustrative effect declaring 128 frames of latency. Its callback and context are supplied by the host.","inputs":[{"id":"main","label":"Main","type":"float"}],"outputs":[{"id":"audio","label":"Wet","type":"float"}],"href":"doc:contracts#timing"},{"id":"mix","title":"Mix aligned branches","x":600,"y":80,"description":"MultiBusGraph delays the dry route by 128 frames before this node. The host’s mix callback combines the aligned inputs with chosen gains.","inputs":[{"id":"dry","label":"Dry bus","type":"float"},{"id":"wet","label":"Wet bus","type":"float"}],"outputs":[{"id":"audio","label":"Mix","type":"float"}],"href":"doc:mixing"},{"id":"output","title":"Graph output","x":900,"y":80,"description":"This example has 128 frames of total declared latency when the mixer adds none. Report it to the host.","inputs":[{"id":"main","label":"Stereo","type":"float"}],"href":"doc:integration#callback"}],"links":[{"from":["input","audio"],"to":["wet","main"]},{"from":["input","audio"],"to":["mix","dry"]},{"from":["wet","audio"],"to":["mix","wet"]},{"from":["mix","audio"],"to":["output","main"]}]}
```

## Public API {#api}

- [cydsp/processors/AudioGraph.h](doc:api-processors-audiograph)
- [cydsp/processors/MultiBusGraph.h](doc:api-processors-multibusgraph)
