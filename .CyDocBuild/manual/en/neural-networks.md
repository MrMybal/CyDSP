---
id: neural-networks
title: Small neural networks
description: Load trained dense layers and run them in real time.
section: Sound generation
kind: guide
order: 29
revision: 1
previous: sound-models
next:
parent: synthesis
---

## Load a network {#load}

`DenseNetwork` holds dense layers, each with an activation: linear, relu, leakyRelu, tanh, sigmoid, softsign or silu. `load` reads it from memory; your application reads the file. Recurrent and convolution layers are not available.

The data carries a version, its size and a checksum. A truncated or damaged file, sizes that do not match, or weights that are not numbers are refused, and the previous network stays.

```cpp
#include <cydsp/CyDSP.h>
#include <memory>
#include <span>
cydsp::Status loadEffect(std::span<const std::byte> file, cydsp::DenseNetworkRunner& runner) {
    std::shared_ptr<const cydsp::DenseNetwork> network;
    auto status = cydsp::DenseNetwork::load(file, network);
    if (status != cydsp::Status::ok) return status;
    // 32 inputs, one output: what this effect was trained for.
    if (network->info().inputs != 32 || network->info().outputs != 1)
        return cydsp::Status::channel_mismatch;
    return runner.prepare(network);
}
```

`info()` announces the cost before you run anything: multiplications and activations per frame, and memory per runner.

To export a trained network, use `pack()` in [dense_reference.py](https://github.com/MrMybal/CyDSP/blob/main/tests/data/neural/dense_reference.py). The format is described in `DenseNetwork.h`.

## Run it {#run}

Weights are shared; each voice or thread has its own `DenseNetworkRunner`. After `prepare`, no call allocates. `process` takes one frame, or a block where each channel is one input or output. Both give identical values, on every processor. Use blocks when the outputs do not feed the inputs: a long block costs up to three times less per frame.

Values that are not numbers are refused. Outputs are always finite.

## Public API {#api}

- [cydsp/neural/DenseNetwork.h](doc:api-neural-densenetwork)
