---
id: api-processors-livegraph
title: LiveGraph
description: A graph whose nodes, connections and external buses change while it plays.
section: API reference
kind: api
order: 1157
revision: 1
parent: api-processors
symbol: cydsp::LiveGraph
---

A graph whose nodes, connections and external buses change while it plays.

## Include {#include}

```cpp
#include <cydsp/processors/LiveGraph.h>
```

[Usage and contracts](doc:graphs) · [Common processing rules](doc:contracts)

## `LiveGraphConfig` {#symbol-livegraphconfig}

```cpp
struct LiveGraphConfig;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `graph` | `GraphOptions` | — | Value/configuration in the declared type; apply the linked module contract. |
| `fadeSeconds` | `double` | `0.020` | Duration or position in seconds. |
| `closeSeconds` | `double` | `0.008` | Duration or position in seconds. |
| `settleSeconds` | `double` | `0.010` | Duration or position in seconds. |
| `openSeconds` | `double` | `0.003` | Duration or position in seconds. |

## `LiveGraphInput` {#symbol-livegraphinput}

```cpp
template <Sample T> struct LiveGraphInput;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `bus` | `std::uint32_t` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `audio` | `AudioBlock<const T>` | — | Borrowed read-only planar audio; keep samples and pointer table alive. |

## `LiveGraphOutput` {#symbol-livegraphoutput}

```cpp
template <Sample T> struct LiveGraphOutput;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `bus` | `std::uint32_t` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `audio` | `AudioBlock<T>` | — | Borrowed planar audio view; its sample constness determines writable access. |

## `LiveGraph` {#symbol-livegraph}

```cpp
template <Sample T> class LiveGraph;
```

### `LiveGraph::LiveGraph<T>` {#symbol-livegraph-livegraph-t}

```cpp
LiveGraph();
```

Construct an instance; prepare it before processing when the API requires preparation.

### `LiveGraph::~LiveGraph<T>` {#symbol-livegraph-livegraph-t-2}

```cpp
~LiveGraph();
```

Destroy only when no processing or borrowed users remain; destruction may release storage.

### `LiveGraph::LiveGraph<T>` {#symbol-livegraph-livegraph-t-3}

```cpp
LiveGraph(LiveGraph&&) noexcept;
```

Construct an instance; prepare it before processing when the API requires preparation.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `LiveGraph<T> &&` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

### `LiveGraph::operator=` {#symbol-livegraph-operator}

```cpp
LiveGraph& operator=(LiveGraph&&) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `LiveGraph<T> &&` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

Return: `LiveGraph<T> &` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `LiveGraph::prepare` {#symbol-livegraph-prepare}

```cpp
Status prepare(const ProcessSpec&, const LiveGraphConfig& = {}) noexcept;
```

Prepare outside the audio callback; check Status before using the new configuration.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const ProcessSpec &` | — | Prepared rate, maximum block size and channel count. |
| `argument 2` | `const LiveGraphConfig &` | `{}` | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `LiveGraph::publish` {#symbol-livegraph-publish}

```cpp
Status publish(std::span<const DspBus> inputs, std::span<const DspBus> outputs, std::span<const DspNode<T>>, std::span<const DspConnection>) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `inputs` | `std::span<const DspBus>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |
| `outputs` | `std::span<const DspBus>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |
| `argument 3` | `std::span<const DspNode<T>>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |
| `argument 4` | `std::span<const DspConnection>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |

Return: `Status` — Check Status; ok reports success.

### `LiveGraph::publishedRevision` {#symbol-livegraph-publishedrevision}

```cpp
std::uint64_t publishedRevision() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `std::uint64_t` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `LiveGraph::settledRevision` {#symbol-livegraph-settledrevision}

```cpp
std::uint64_t settledRevision() const noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

Return: `std::uint64_t` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `LiveGraph::timing` {#symbol-livegraph-timing}

```cpp
DspTiming timing() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `DspTiming` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `LiveGraph::process` {#symbol-livegraph-process}

```cpp
Status process(std::span<const LiveGraphInput<T>> inputs, std::span<const LiveGraphOutput<T>> outputs) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `inputs` | `std::span<const LiveGraphInput<T>>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |
| `outputs` | `std::span<const LiveGraphOutput<T>>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |

Return: `Status` — Check Status; ok reports success.

### `LiveGraph::setGain` {#symbol-livegraph-setgain}

```cpp
Status setGain(const DspConnection& connection, std::size_t rampFrames = 64) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `connection` | `const DspConnection &` | — | Value/configuration in the declared type; apply the linked module contract. |
| `rampFrames` | `std::size_t` | `64` | Frame count or offset; one frame contains one sample per channel. |

Return: `Status` — Check Status; ok reports success.

### `LiveGraph::setBypassed` {#symbol-livegraph-setbypassed}

```cpp
Status setBypassed(std::uint32_t node, bool bypassed, std::size_t fadeFrames = 64) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `node` | `std::uint32_t` | — | Value/configuration in the declared type; apply the linked module contract. |
| `bypassed` | `bool` | — | Explicit true/false option or predicate. |
| `fadeFrames` | `std::size_t` | `64` | Frame count or offset; one frame contains one sample per channel. |

Return: `Status` — Check Status; ok reports success.

### `LiveGraph::reset` {#symbol-livegraph-reset}

```cpp
void reset() noexcept;
```

Clear/restart signal history while retaining prepared storage; parameters and transition behavior follow the module contract.
