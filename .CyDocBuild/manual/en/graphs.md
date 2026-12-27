---
id: graphs
title: DSP graphs and latency compensation
description: Connect prepared processors, explicit sidechains and retained transitions.
section: Realtime integration
kind: guide
order: 36
revision: 5
previous: integration
next: troubleshooting
parent: contracts
---

## Graph preparation {#topology}

AudioGraph supplies a prepared single-bus DAG. MultiBusGraph adds DspNode, DspBus and DspConnection with explicit bus IDs local to each node. graphInputNode/graphOutputNode identify external boundaries. Preparation copies topology but borrows processor contexts/functions; keep them alive and serialized until the graph is replaced.

By default, MultiBusGraph accepts at most 256 nodes, 4096 connections and 32 buses per layout. `GraphOptions::limits` sets other limits at preparation. Cycles are rejected. Declare each node's fixed DspTiming and correct input/output shapes. Sidechains are real input buses rather than hidden main-channel conventions.

## Alignment, errors and transitions {#timing}

Branches entering a node and external outputs align to the greatest declared latency. Bypass keeps the processor warm and uses main bus 0 delayed to its declared latency. Unbounded tail uses SIZE_MAX; finite path tails are bounded by the graph's accepted limits. A callback error silences external output but cannot undo states of earlier nodes.

You can repeat `MultiBusGraph::setBypassed` with the same target and duration every block. The fade keeps running. Request fewer frames than remain to shorten it, or zero to switch immediately. `setGain` changes the gain of one connection with a ramp, under the same rule.

GraphTransition retains two prepared graphs under a fixed latency budget: stage outside processing, prewarm with live input, then crossfade. Use independent mutable contexts for the two graphs. No graph is destroyed at fade completion; later replacement/destruction occurs outside the callback. Latency stays fixed until new preparation/staging. Frequency-dependent IIR delay and creative pitch effects need an application timing policy beyond integer PDC.

## Change a graph while it plays {#live}

GraphTransition runs two graphs side by side, so a processor present in both would be processed twice. `LiveGraph` keeps the processors and changes the wiring around them:

```cpp
cydsp::LiveGraph<float> graph;
status = graph.prepare(spec);                                // Before playback
status = graph.publish(inputs, outputs, nodes, connections); // Control thread, at any time
status = graph.process(inputBlocks, outputBlocks);           // Audio thread
```

Each publication describes the whole graph. A node with the same id, context and buses goes on without a reset, with one call per block. Removed connections fade out, new ones fade in, and changed alignment delays crossfade. A new node first runs unheard until its signal has arrived. If the old and new wirings together would form a loop, the old one closes before the new one opens. External buses may change too; `process` receives them by id.

During a change, pass both the old and new external buses to `process` until the new revision settles. A missing input supplies silence. An unknown output is cleared. All blocks must have the same frame count, with at least one output and no overlap between outputs.

One control thread calls `publish` outside the callback. A new publication replaces any waiting version. A failed publication leaves previous versions intact. Each publication carries its own gains and bypass settings. Apply later edits on the audio thread with `setGain` and `setBypassed` once the connection or node is active.

**Destroying a removed processor.** Note `publishedRevision()` after the publication that removes it. Destroy it once `settledRevision()` has reached that number. This number advances only while blocks are processed, or on `reset`.

## Use several cores {#threads}

Use `GraphOptions::executor` for `MultiBusGraph` or `LiveGraphConfig::graph.executor` for `LiveGraph`. The example below prepares a `MultiBusGraph`. The host's `run` must invoke every task index once and return only after all tasks finish. It may use the calling thread. CyDSP creates no thread.

```cpp
cydsp::GraphOptions options;
options.limits.nodes = 1000;
options.executor = {&pool, runOnPool, workers}; // workers includes the calling thread
status = graph.prepare(spec, inputs, outputs, nodes, connections, options);
```

A node starts as soon as its inputs are ready, so a slow plugin delays only what depends on it. Each node sums its inputs in a fixed order: the samples are bit-identical with any number of threads, provided all threads use the same floating-point mode. Two nodes must not share a context. A thread without work spins instead of sleeping, so give at most one thread to each free core, and keep small graphs on a single thread.

## Explore a dry/wet route {#routing}

This illustrative graph splits one stereo input into dry and wet paths. The effect declares **128 frames** of latency; the graph compensates the dry route before mixing. These values describe this example, not every CyDSP effect. Define real nodes, buses and callbacks in C++; this illustration does not execute audio.

Select a node for its role and guide. **Explore graph** enables pan/zoom; Escape returns to reading. The **Text view** lists every node and connection without requiring canvas navigation.

```graph
{"id":"dry-wet-routing","title":"Explore a dry/wet route","controls":"minimal","nodes":[{"id":"input","title":"Graph input","x":0,"y":80,"description":"The same stereo program feeds the dry and wet paths.","outputs":[{"id":"audio","label":"Stereo","type":"float"}],"href":"doc:buffers#views"},{"id":"wet","title":"Wet effect: 128 frames","x":300,"y":0,"description":"Illustrative effect declaring 128 frames of latency. Its callback and context are supplied by the host.","inputs":[{"id":"main","label":"Main","type":"float"}],"outputs":[{"id":"audio","label":"Wet","type":"float"}],"href":"doc:contracts#timing"},{"id":"mix","title":"Mix aligned branches","x":600,"y":80,"description":"MultiBusGraph delays the dry route by 128 frames before this node. The host’s mix callback combines the aligned inputs with chosen gains.","inputs":[{"id":"dry","label":"Dry bus","type":"float"},{"id":"wet","label":"Wet bus","type":"float"}],"outputs":[{"id":"audio","label":"Mix","type":"float"}],"href":"doc:mixing"},{"id":"output","title":"Graph output","x":900,"y":80,"description":"This example has 128 frames of total declared latency when the mixer adds none. Report it to the host.","inputs":[{"id":"main","label":"Stereo","type":"float"}],"href":"doc:integration#callback"}],"links":[{"from":["input","audio"],"to":["wet","main"]},{"from":["input","audio"],"to":["mix","dry"]},{"from":["wet","audio"],"to":["mix","wet"]},{"from":["mix","audio"],"to":["output","main"]}]}
```

## Public API {#api}

- [cydsp/processors/AudioGraph.h](doc:api-processors-audiograph)
- [cydsp/processors/LiveGraph.h](doc:api-processors-livegraph)
- [cydsp/processors/MultiBusGraph.h](doc:api-processors-multibusgraph)
