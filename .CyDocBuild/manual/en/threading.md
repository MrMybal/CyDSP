---
id: threading
title: Realtime ownership
description: Serialize access and publish bounded control data.
section: Realtime integration
kind: guide
order: 5
revision: 2
previous: buffers
next: parameters
parent: contracts
---

## One owner per mutable processor {#owner}

CyDSP creates no processing thread. By default, give each mutable instance one owner and serialize all calls. Copy display metrics to application-owned snapshots. Run [whole-sound analysis](doc:analysis#whole-sound) on a worker thread, even though it allocates no memory after preparation.

Keep borrowed samples, pointer tables and callback contexts alive at stable addresses. A [SoundModelVoice](doc:sound-models#voice) borrows its model until the note ends, including release. A prepared [DenseNetworkRunner](doc:neural-networks#run) holds a shared reference to its network. Share immutable models and weights across voices, with a separate voice or runner for each simultaneous call. See also [HRTF preparation](doc:hrtf).

## Bounded communication {#queues}

`SpscQueue` requires exactly one producer and one consumer. Prepare capacity outside processing; check push/pop success and define a full-queue policy. Do not put values requiring realtime destruction into a queue without an ownership protocol.

`AsyncConvolver` explicitly supports one producer staging an IR concurrently with one audio consumer. Three retained slots prevent callback waits and destruction of retired plans. Preparation, reset and destruction require both sides quiescent. Treat queue pressure as a normal result.

For [LiveGraph](doc:graphs#live), one control thread calls `publish`, `publishedRevision`, `settledRevision` and `timing`. The audio thread owns `process`, `setGain`, `setBypassed` and `reset`. Stop both sides before preparing, moving or destroying the graph.

Allocation-free does not mean cheap: long loudness queries, HRTF interpolation, HOA rotations and coefficient design still require scheduling. `noexcept` is not a CPU-time bound.

## Public API {#api}

- [cydsp/core/SpscQueue.h](doc:api-core-spscqueue)
- [cydsp/processors/AsyncConvolver.h](doc:api-processors-asyncconvolver)
