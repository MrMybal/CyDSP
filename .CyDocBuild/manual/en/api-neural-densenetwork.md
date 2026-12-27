---
id: api-neural-densenetwork
title: DenseNetwork
description: Dense neural network loaded from checked memory, computed per sample or per block.
section: API reference
kind: api
order: 1127
revision: 1
parent: api-neural
symbol: cydsp::DenseNetwork
---

Dense neural network loaded from checked memory, computed per sample or per block.

## Include {#include}

```cpp
#include <cydsp/neural/DenseNetwork.h>
```

[Usage and contracts](doc:neural-networks) · [Common processing rules](doc:contracts)

## `NeuralActivation` {#symbol-neuralactivation}

```cpp
enum class NeuralActivation { linear, relu, leakyRelu, tanh, sigmoid, softsign, silu };
```

## `NeuralNetworkInfo` {#symbol-neuralnetworkinfo}

```cpp
struct NeuralNetworkInfo;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `inputs` | `std::size_t` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `outputs` | `std::size_t` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `layers` | `std::size_t` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `parameters` | `std::size_t` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `multiplications` | `std::size_t` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `activations` | `std::size_t` | `0` | Value/configuration in the declared type; apply the linked module contract. |
| `runnerBytes` | `std::size_t` | `0` | Value/configuration in the declared type; apply the linked module contract. |

## `DenseNetwork` {#symbol-densenetwork}

```cpp
class DenseNetwork;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `formatVersion` | `std::uint32_t` | `1` | Value/configuration in the declared type; apply the linked module contract. |
| `maximumWidth` | `std::size_t` | `4096` | Value/configuration in the declared type; apply the linked module contract. |
| `maximumLayers` | `std::size_t` | `256` | Value/configuration in the declared type; apply the linked module contract. |
| `maximumParameters` | `std::size_t` | `std::size_t{1} << 26` | Value/configuration in the declared type; apply the linked module contract. |
| `maximumValue` | `float` | `1e15f` | Value/configuration in the declared type; apply the linked module contract. |

### `DenseNetwork::load` {#symbol-densenetwork-load}

```cpp
static Status load(std::span<const std::byte>, std::shared_ptr<const DenseNetwork>& result) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `std::span<const std::byte>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |
| `result` | `std::shared_ptr<const DenseNetwork> &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `DenseNetwork::info` {#symbol-densenetwork-info}

```cpp
const NeuralNetworkInfo& info() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `const NeuralNetworkInfo &` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `DenseNetworkRunner` {#symbol-densenetworkrunner}

```cpp
class DenseNetworkRunner;
```

### `DenseNetworkRunner::DenseNetworkRunner` {#symbol-densenetworkrunner-densenetworkrunner}

```cpp
DenseNetworkRunner();
```

Construct an instance; prepare it before processing when the API requires preparation.

### `DenseNetworkRunner::~DenseNetworkRunner` {#symbol-densenetworkrunner-densenetworkrunner-2}

```cpp
~DenseNetworkRunner();
```

Destroy only when no processing or borrowed users remain; destruction may release storage.

### `DenseNetworkRunner::DenseNetworkRunner` {#symbol-densenetworkrunner-densenetworkrunner-3}

```cpp
DenseNetworkRunner(DenseNetworkRunner&&) noexcept;
```

Construct an instance; prepare it before processing when the API requires preparation.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `DenseNetworkRunner &&` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

### `DenseNetworkRunner::operator=` {#symbol-densenetworkrunner-operator}

```cpp
DenseNetworkRunner& operator=(DenseNetworkRunner&&) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `DenseNetworkRunner &&` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

Return: `DenseNetworkRunner &` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `DenseNetworkRunner::prepare` {#symbol-densenetworkrunner-prepare}

```cpp
Status prepare(std::shared_ptr<const DenseNetwork>, CpuBackend = CpuBackend::automatic) noexcept;
```

Prepare outside the audio callback; check Status before using the new configuration.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `std::shared_ptr<const DenseNetwork>` | — | Value/configuration in the declared type; apply the linked module contract. |
| `argument 2` | `CpuBackend` | `CpuBackend::automatic` | Compiled CPU/OS-supported kernel choice; automatic selects during preparation. |

Return: `Status` — Check Status; ok reports success.

### `DenseNetworkRunner::process` {#symbol-densenetworkrunner-process}

```cpp
Status process(std::span<const float> inputs, std::span<float> outputs) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `inputs` | `std::span<const float>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |
| `outputs` | `std::span<float>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |

Return: `Status` — Check Status; ok reports success.

### `DenseNetworkRunner::process` {#symbol-densenetworkrunner-process-2}

```cpp
Status process(AudioBlock<const float> inputs, AudioBlock<float> outputs) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `inputs` | `AudioBlock<const float>` | — | Borrowed read-only planar audio; keep samples and pointer table alive. |
| `outputs` | `AudioBlock<float>` | — | Borrowed planar audio view; its sample constness determines writable access. |

Return: `Status` — Check Status; ok reports success.

### `DenseNetworkRunner::info` {#symbol-densenetworkrunner-info}

```cpp
NeuralNetworkInfo info() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `NeuralNetworkInfo` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `DenseNetworkRunner::backend` {#symbol-densenetworkrunner-backend}

```cpp
CpuBackend backend() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `CpuBackend` — Returned value/view; respect borrowed lifetime and the units named by this API.
