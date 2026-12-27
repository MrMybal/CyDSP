#pragma once
#include "cydsp/core/AudioBuffer.h"
#include "cydsp/core/Cpu.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>
namespace cydsp {
// leakyRelu: 0.01 x below zero. softsign: x / (1 + |x|). silu: x sigmoid(x).
enum class NeuralActivation : std::uint32_t {
    linear,
    relu,
    leakyRelu,
    tanh,
    sigmoid,
    softsign,
    silu
};
struct NeuralNetworkInfo {
    std::size_t inputs = 0, outputs = 0, layers = 0, parameters = 0;
    // What one frame costs: multiplications with an addition, and values through an activation
    // other than linear and the two relu.
    std::size_t multiplications = 0, activations = 0;
    // The memory of one runner. The weights are shared.
    std::size_t runnerBytes = 0;
};
// Dense layers one after the other, their weights shared by any number of runners, on any threads.
//
// Format, little-endian, without padding:
//   "CYDN", then five uint32: version (1), size of the whole in bytes, CRC-32 (zlib's) of what
//   follows it, inputs, layers;
//   per layer, two uint32: outputs, activation;
//   per layer, float32: the weights, all those of the first output, then of the second...; and
//   the biases.
class DenseNetwork {
  public:
    static constexpr std::uint32_t formatVersion = 1;
    static constexpr std::size_t maximumWidth = 4096, maximumLayers = 256,
                                 maximumParameters = std::size_t{1} << 26;
    // A weight past it is refused; inputs, and what each layer gives, are kept within it, so that
    // the outputs are always finite.
    static constexpr float maximumValue = 1e15f;
    // unsupported_format: not this format, or another version of it. invalid_argument: false or
    // damaged data. `result` is then untouched.
    [[nodiscard]] static Status load(std::span<const std::byte>,
                                     std::shared_ptr<const DenseNetwork>& result) noexcept;
    [[nodiscard]] const NeuralNetworkInfo& info() const noexcept {
        return info_;
    }

  private:
    friend class DenseNetworkRunner;
    struct Layer {
        std::size_t inputs = 0, outputs = 0, weights = 0, biases = 0; // Places in values_.
        NeuralActivation activation = NeuralActivation::linear;
    };
    DenseNetwork() = default;
    NeuralNetworkInfo info_;
    std::size_t width_ = 0;
    std::vector<Layer> layers_;
    AudioBuffer<float> values_; // One channel; the weights input by input.
};
// Computes a network, in float. One per voice or thread; only prepare() allocates. A frame gives
// the same values alone or in a block.
class DenseNetworkRunner {
  public:
    DenseNetworkRunner();
    ~DenseNetworkRunner();
    DenseNetworkRunner(DenseNetworkRunner&&) noexcept;
    DenseNetworkRunner& operator=(DenseNetworkRunner&&) noexcept;
    [[nodiscard]] Status prepare(std::shared_ptr<const DenseNetwork>,
                                 CpuBackend = CpuBackend::automatic) noexcept;
    // One frame.
    [[nodiscard]] Status process(std::span<const float> inputs, std::span<float> outputs) noexcept;
    // One frame per sample, one input or output per channel. A long block costs less per frame.
    [[nodiscard]] Status process(AudioBlock<const float> inputs,
                                 AudioBlock<float> outputs) noexcept;
    [[nodiscard]] NeuralNetworkInfo info() const noexcept;
    [[nodiscard]] CpuBackend backend() const noexcept;

  private:
    struct State;
    std::unique_ptr<State> state_;
};
} // namespace cydsp
