#include "cydsp/neural/DenseNetwork.h"
#include "cydsp/math/VectorOps.h"
#include "detail/Analysis.h"
#include "detail/VectorTable.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <utility>
namespace cydsp {
namespace {
// Frames computed together.
constexpr std::size_t tile = 64;
constexpr std::size_t headerBytes = 24, checkedFrom = 16;
constexpr auto crcTable = [] {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        auto value = i;
        for (int bit = 0; bit < 8; ++bit)
            value = value >> 1 ^ (value & 1 ? 0xedb88320u : 0);
        table[i] = value;
    }
    return table;
}();
std::uint32_t crc32(std::span<const std::byte> bytes) noexcept {
    auto value = 0xffffffffu;
    for (const auto byte : bytes)
        value = value >> 8 ^ crcTable[(value ^ std::uint32_t(byte)) & 255];
    return ~value;
}
class Reader {
  public:
    explicit Reader(std::span<const std::byte> bytes) noexcept : bytes_(bytes) {}
    [[nodiscard]] std::uint32_t next() noexcept {
        std::uint32_t value = 0;
        for (unsigned i = 0; i < 4; ++i)
            value |= std::uint32_t(bytes_[at_ + i]) << 8 * i;
        at_ += 4;
        return value;
    }

  private:
    std::span<const std::byte> bytes_;
    std::size_t at_ = 0;
};
constexpr auto most = DenseNetwork::maximumValue;
void activate(const detail::DenseKernels& k, NeuralActivation activation, float* values,
              std::size_t count) noexcept {
    const auto sigmoid = [&k](float* x, std::size_t n) {
        k.ramp(x, n, 0, .5f, -most, most);
        k.tanh(x, n);
        k.ramp(x, n, .5f, .5f, 0, 1);
    };
    switch (activation) {
    case NeuralActivation::linear:
        break;
    case NeuralActivation::relu:
        return k.ramp(values, count, 0, 1, 0, most);
    case NeuralActivation::leakyRelu:
        for (std::size_t i = 0; i < count; ++i)
            values[i] = values[i] < 0 ? .01f * values[i] : values[i];
        break;
    case NeuralActivation::tanh:
        return k.tanh(values, count);
    case NeuralActivation::sigmoid:
        return sigmoid(values, count);
    case NeuralActivation::softsign:
        for (std::size_t i = 0; i < count; ++i)
            values[i] = values[i] / (1 + std::abs(values[i]));
        return;
    case NeuralActivation::silu:
        for (std::size_t done = 0; done < count; done += tile) {
            std::array<float, tile> part;
            const auto n = std::min(tile, count - done);
            std::copy_n(values + done, n, part.begin());
            sigmoid(part.data(), n);
            for (std::size_t i = 0; i < n; ++i)
                values[done + i] *= part[i];
        }
        break;
    }
    k.ramp(values, count, 0, 1, -most, most);
}
} // namespace
Status DenseNetwork::load(std::span<const std::byte> bytes,
                          std::shared_ptr<const DenseNetwork>& result) noexcept {
    constexpr std::array<std::byte, 4> magic{std::byte{'C'}, std::byte{'Y'}, std::byte{'D'},
                                             std::byte{'N'}};
    if (bytes.size() < headerBytes || !std::equal(magic.begin(), magic.end(), bytes.begin()))
        return Status::unsupported_format;
    Reader reader(bytes.subspan(4));
    if (reader.next() != formatVersion)
        return Status::unsupported_format;
    // Every size is checked before it is used.
    if (reader.next() != bytes.size() || reader.next() != crc32(bytes.subspan(checkedFrom)))
        return Status::invalid_argument;
    const std::size_t inputs = reader.next(), count = reader.next();
    if (!inputs || inputs > maximumWidth || !count || count > maximumLayers ||
        (bytes.size() - headerBytes) / 8 < count)
        return Status::invalid_argument;
    try {
        std::shared_ptr<DenseNetwork> next(new DenseNetwork);
        auto& info = next->info_;
        next->width_ = info.inputs = inputs;
        info.layers = count;
        auto from = inputs;
        for (std::size_t i = 0; i < count; ++i) {
            const std::size_t outputs = reader.next();
            const auto activation = reader.next();
            if (!outputs || outputs > maximumWidth ||
                activation > std::uint32_t(NeuralActivation::silu))
                return Status::invalid_argument;
            Layer layer;
            layer.inputs = from;
            layer.outputs = outputs;
            layer.weights = info.parameters;
            layer.biases = layer.weights + from * outputs;
            layer.activation = NeuralActivation(activation);
            info.parameters = layer.biases + outputs;
            info.multiplications += from * outputs;
            if (layer.activation > NeuralActivation::leakyRelu)
                info.activations += outputs;
            if (info.parameters > maximumParameters)
                return Status::invalid_argument;
            next->layers_.push_back(layer);
            next->width_ = std::max(next->width_, outputs);
            from = outputs;
        }
        info.outputs = from;
        info.runnerBytes = 2 * next->width_ * tile * sizeof(float);
        if (bytes.size() != headerBytes + 8 * count + 4 * info.parameters)
            return Status::invalid_argument;
        if (const auto status = next->values_.resize(1, info.parameters); status != Status::ok)
            return status;
        const auto values = next->values_.block().channel(0);
        for (const auto& layer : next->layers_) {
            for (std::size_t out = 0; out < layer.outputs; ++out)
                for (std::size_t in = 0; in < layer.inputs; ++in)
                    values[layer.weights + in * layer.outputs + out] =
                        std::bit_cast<float>(reader.next());
            for (std::size_t out = 0; out < layer.outputs; ++out)
                values[layer.biases + out] = std::bit_cast<float>(reader.next());
        }
        if (!std::ranges::all_of(values, [](float x) { return std::abs(x) <= maximumValue; }))
            return Status::invalid_argument;
        result = std::move(next);
        return Status::ok;
    } catch (...) {
        return Status::allocation_failed;
    }
}
struct DenseNetworkRunner::State {
    std::shared_ptr<const DenseNetwork> network;
    VectorOps ops;
    // One channel: a tile of frames per value, before and after a layer.
    AudioBuffer<float> now, next;
    // Rows of 16 that a frame alone, and up to 16 frames of a tile, add up.
    std::size_t aloneRows = 0, tileRows = 0;

    // Each output is its bias, then the inputs times their weights, added in order: the same sums
    // whether they are made for all the outputs of a frame or for all the frames of an output.
    // The inputs are at the start of `now`; returns where the outputs are.
    [[nodiscard]] const float* frame() noexcept {
        auto *from = now.block().channel(0).data(), *into = next.block().channel(0).data();
        const auto& k = detail::VectorAccess::table(ops).dense;
        const auto* values = network->values_.block().channel(0).data();
        k.ramp(from, network->info_.inputs, 0, 1, -most, most);
        for (const auto& layer : network->layers_) {
            std::copy_n(values + layer.biases, layer.outputs, into);
            k.addRows(values + layer.weights, layer.outputs, from, 1, layer.inputs, into,
                      layer.outputs);
            activate(k, layer.activation, into, layer.outputs);
            std::swap(from, into);
        }
        return from;
    }
    void frames(AudioBlock<const float> inputs, AudioBlock<float> outputs) noexcept {
        const auto count = inputs.frames();
        auto *from = now.block().channel(0).data(), *into = next.block().channel(0).data();
        if (count * aloneRows <= (count + 15) / 16 * tileRows) {
            for (std::size_t i = 0; i < count; ++i) {
                for (std::size_t in = 0; in < inputs.channels(); ++in)
                    from[in] = inputs.channel(in)[i];
                const auto* result = frame();
                for (std::size_t out = 0; out < outputs.channels(); ++out)
                    outputs.channel(out)[i] = result[out];
            }
            return;
        }
        const auto& k = detail::VectorAccess::table(ops).dense;
        const auto* values = network->values_.block().channel(0).data();
        for (std::size_t in = 0; in < inputs.channels(); ++in) {
            std::copy_n(inputs.channel(in).data(), count, from + in * tile);
            k.ramp(from + in * tile, count, 0, 1, -most, most);
        }
        for (const auto& layer : network->layers_) {
            for (std::size_t out = 0; out < layer.outputs; ++out) {
                auto* sum = into + out * tile;
                std::fill_n(sum, count, values[layer.biases + out]);
                k.addRows(from, tile, values + layer.weights + out, layer.outputs, layer.inputs,
                          sum, count);
                activate(k, layer.activation, sum, count);
            }
            std::swap(from, into);
        }
        for (std::size_t out = 0; out < outputs.channels(); ++out)
            std::copy_n(from + out * tile, count, outputs.channel(out).data());
    }
};
DenseNetworkRunner::DenseNetworkRunner() = default;
DenseNetworkRunner::~DenseNetworkRunner() = default;
DenseNetworkRunner::DenseNetworkRunner(DenseNetworkRunner&&) noexcept = default;
DenseNetworkRunner& DenseNetworkRunner::operator=(DenseNetworkRunner&&) noexcept = default;
Status DenseNetworkRunner::prepare(std::shared_ptr<const DenseNetwork> network,
                                   CpuBackend backend) noexcept {
    if (!network)
        return Status::invalid_argument;
    try {
        auto next = std::make_unique<State>();
        if (const auto status = VectorOps::create(backend, next->ops); status != Status::ok)
            return status;
        for (auto* buffer : {&next->now, &next->next})
            if (const auto status = buffer->resize(1, network->width_ * tile); status != Status::ok)
                return status;
        for (const auto& layer : network->layers_) {
            next->aloneRows += layer.inputs * ((layer.outputs + 15) / 16);
            next->tileRows += layer.inputs * layer.outputs;
        }
        next->network = std::move(network);
        state_ = std::move(next);
        return Status::ok;
    } catch (...) {
        return Status::allocation_failed;
    }
}
Status DenseNetworkRunner::process(std::span<const float> inputs,
                                   std::span<float> outputs) noexcept {
    if (!state_)
        return Status::not_prepared;
    const auto& info = state_->network->info();
    if (inputs.size() != info.inputs || outputs.size() != info.outputs)
        return Status::channel_mismatch;
    if (!detail::boundedSamples(inputs))
        return Status::invalid_argument;
    std::copy(inputs.begin(), inputs.end(), state_->now.block().channel(0).begin());
    std::copy_n(state_->frame(), outputs.size(), outputs.begin());
    return Status::ok;
}
Status DenseNetworkRunner::process(AudioBlock<const float> inputs,
                                   AudioBlock<float> outputs) noexcept {
    if (!state_)
        return Status::not_prepared;
    const auto& info = state_->network->info();
    if (!inputs.isValid() || !outputs.isValid() || inputs.frames() != outputs.frames())
        return Status::invalid_argument;
    if (inputs.channels() != info.inputs || outputs.channels() != info.outputs)
        return Status::channel_mismatch;
    if (const auto status = validateDisjointBlocks<float>(inputs, outputs); status != Status::ok)
        return status;
    for (std::size_t in = 0; in < info.inputs; ++in)
        if (!detail::boundedSamples(inputs.channel(in)))
            return Status::invalid_argument;
    for (std::size_t done = 0; done < inputs.frames();) {
        const auto count = std::min(tile, inputs.frames() - done);
        state_->frames(inputs.subBlock(done, count), outputs.subBlock(done, count));
        done += count;
    }
    return Status::ok;
}
NeuralNetworkInfo DenseNetworkRunner::info() const noexcept {
    return state_ ? state_->network->info() : NeuralNetworkInfo{};
}
CpuBackend DenseNetworkRunner::backend() const noexcept {
    return state_ ? state_->ops.backend() : CpuBackend::scalar;
}
} // namespace cydsp
