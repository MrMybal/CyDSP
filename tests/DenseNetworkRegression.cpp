// Dense networks against NumPy's values (tests/data/neural), alone and in blocks, refused files,
// announced costs, sharing between threads, allocations.
#include "data/neural/DenseReference.inc"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cydsp/CyDSP.h>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
void runRealtimeAudit(void (*function)(void*) noexcept, void* context);
namespace {
using namespace cydsp;
using Bytes = std::vector<std::byte>;
using Network = std::shared_ptr<const DenseNetwork>;
void require(bool value, const std::string& message) {
    if (!value)
        throw std::runtime_error("dense network: " + message);
}
void check(Status status, const char* message) {
    require(status == Status::ok, std::string(message) + ", status " + std::to_string(int(status)));
}
void put(Bytes& bytes, std::uint32_t value, std::size_t at = SIZE_MAX) {
    if (at == SIZE_MAX) {
        at = bytes.size();
        bytes.resize(at + 4);
    }
    for (unsigned i = 0; i < 4; ++i)
        bytes[at + i] = std::byte(value >> 8 * i & 255);
}
std::uint32_t crc(const Bytes& bytes, std::size_t from) {
    auto value = 0xffffffffu;
    for (auto i = from; i < bytes.size(); ++i) {
        value ^= std::uint32_t(bytes[i]);
        for (int bit = 0; bit < 8; ++bit)
            value = value >> 1 ^ (value & 1 ? 0xedb88320u : 0);
    }
    return ~value;
}
// The size and the checksum made right again, for faults that these do not show.
Bytes sealed(Bytes bytes) {
    put(bytes, std::uint32_t(bytes.size()), 8);
    put(bytes, crc(bytes, 16), 12);
    return bytes;
}
template <std::size_t N> Bytes bytesOf(const std::array<std::uint32_t, N>& words) {
    Bytes bytes;
    for (const auto word : words)
        put(bytes, word);
    return bytes;
}
Network loaded(const Bytes& bytes) {
    Network network;
    check(DenseNetwork::load(bytes, network), "load");
    return network;
}
template <std::size_t N, std::size_t I, std::size_t O>
void reference(const std::array<std::uint32_t, N>& words, const std::array<double, I>& inputs,
               const std::array<double, O>& outputs, CpuBackend backend) {
    const auto network = loaded(bytesOf(words));
    DenseNetworkRunner runner;
    check(runner.prepare(network, backend), "prepare");
    const auto info = runner.info();
    const auto frames = I / info.inputs;
    require(frames * info.inputs == I && frames * info.outputs == O, "sizes");
    std::vector<float> in(info.inputs), out(info.outputs);
    for (std::size_t frame = 0; frame < frames; ++frame) {
        for (std::size_t i = 0; i < in.size(); ++i)
            in[i] = float(inputs[frame * in.size() + i]);
        check(runner.process(in, out), "frame");
        for (std::size_t i = 0; i < out.size(); ++i) {
            const auto wanted = outputs[frame * out.size() + i];
            require(std::abs(double(out[i]) - wanted) < 4e-6 * std::max(1., std::abs(wanted)),
                    "output " + std::to_string(out[i]) + " for " + std::to_string(wanted));
        }
    }
}
Bytes randomNetwork(std::uint32_t inputs,
                    const std::vector<std::pair<std::uint32_t, NeuralActivation>>& layers) {
    std::mt19937 random(3);
    std::normal_distribution<float> normal;
    Bytes bytes{std::byte{'C'}, std::byte{'Y'}, std::byte{'D'}, std::byte{'N'}};
    for (const auto value : {1u, 0u, 0u, inputs, std::uint32_t(layers.size())})
        put(bytes, value);
    for (const auto& [outputs, activation] : layers) {
        put(bytes, outputs);
        put(bytes, std::uint32_t(activation));
    }
    for (const auto& [outputs, activation] : layers) {
        for (std::uint32_t i = 0; i < outputs * (inputs + 1); ++i)
            put(bytes, std::bit_cast<std::uint32_t>(normal(random) / std::sqrt(float(inputs))));
        inputs = outputs;
    }
    return sealed(bytes);
}
void framesAndBlocks(CpuBackend backend) {
    using enum NeuralActivation;
    const auto network = loaded(randomNetwork(
        5, {{37, tanh}, {64, silu}, {3, relu}, {130, sigmoid}, {33, leakyRelu}, {7, softsign}}));
    DenseNetworkRunner runner;
    check(runner.prepare(network, backend), "prepare");
    constexpr std::size_t frames = 333;
    std::mt19937 random(8);
    std::normal_distribution<float> normal;
    AudioBuffer<float> in, out;
    check(in.resize(5, frames), "input");
    check(out.resize(7, frames), "output");
    for (std::size_t ch = 0; ch < 5; ++ch)
        for (std::size_t i = 0; i < frames; ++i)
            in.block().channel(ch)[i] = normal(random);
    std::array<std::array<float, 7>, frames> alone;
    for (std::size_t i = 0; i < frames; ++i) {
        std::array<float, 5> one;
        for (std::size_t ch = 0; ch < 5; ++ch)
            one[ch] = in.block().channel(ch)[i];
        check(runner.process(one, alone[i]), "frame");
    }
    for (const std::size_t block : {333u, 64u, 40u, 13u, 7u, 1u}) {
        for (std::size_t done = 0; done < frames; done += block) {
            const auto count = std::min(block, frames - done);
            check(runner.process(AudioBlock<const float>(in.block().subBlock(done, count)),
                                 out.block().subBlock(done, count)),
                  "block");
        }
        for (std::size_t i = 0; i < frames; ++i)
            for (std::size_t ch = 0; ch < 7; ++ch)
                require(out.block().channel(ch)[i] == alone[i][ch], "a block changes the values");
    }
    // Shared by runners on several threads.
    std::array<bool, 4> same{};
    std::vector<std::thread> threads;
    for (std::size_t t = 0; t < same.size(); ++t)
        threads.emplace_back([&, t] {
            DenseNetworkRunner own;
            bool good = own.prepare(network, backend) == Status::ok;
            for (std::size_t i = 0; i < frames && good; ++i) {
                std::array<float, 5> one;
                std::array<float, 7> result;
                for (std::size_t ch = 0; ch < 5; ++ch)
                    one[ch] = in.block().channel(ch)[i];
                good = own.process(one, result) == Status::ok && result == alone[i];
            }
            same[t] = good;
        });
    for (auto& thread : threads)
        thread.join();
    require(std::ranges::all_of(same, [](bool good) { return good; }), "shared between threads");
}
void refusedFiles() {
    const auto good = bytesOf(shaperNetwork);
    auto network = loaded(good);
    const auto kept = network;
    const auto refused = [&](const Bytes& bytes, Status status, const char* what) {
        require(DenseNetwork::load(bytes, network) == status && network == kept, what);
    };
    // Cut anywhere, or one bit changed anywhere.
    for (std::size_t size = 0; size < good.size(); ++size)
        refused(Bytes(good.begin(), good.begin() + std::ptrdiff_t(size)),
                size < 24 ? Status::unsupported_format : Status::invalid_argument, "cut");
    for (std::size_t at = 0; at < good.size(); ++at) {
        auto wrong = good;
        wrong[at] ^= std::byte(1u << at % 8);
        refused(wrong, at < 8 ? Status::unsupported_format : Status::invalid_argument, "changed");
    }
    auto longer = good;
    longer.resize(good.size() + 4);
    refused(longer, Status::invalid_argument, "longer");
    refused(sealed(longer), Status::invalid_argument, "longer, with its size");
    // Places: 4 version, 16 inputs, 20 layers, 24 outputs and 28 activation of the first layer.
    const auto with = [&](std::size_t at, std::uint32_t value) {
        auto wrong = good;
        put(wrong, value, at);
        return sealed(wrong);
    };
    refused(with(4, 2), Status::unsupported_format, "another version");
    for (const auto& [at, value] :
         std::vector<std::pair<std::size_t, std::uint32_t>>{{16, 0},
                                                            {16, 3},
                                                            {16, 0xffffffff},
                                                            {20, 0},
                                                            {20, 2},
                                                            {20, 4},
                                                            {20, 0x20000000},
                                                            {20, 0xffffffff},
                                                            {24, 0},
                                                            {24, 17},
                                                            {24, 0xffffffff},
                                                            {28, 7},
                                                            {28, 0xffffffff},
                                                            {48, 0x7f800000},
                                                            {48, 0x7fc00000},
                                                            {good.size() - 4, 0xff800000}})
        refused(with(at, value), Status::invalid_argument, "false data");
    for (const auto value : {2e15f, -2e15f, std::numeric_limits<float>::max()})
        refused(with(48, std::bit_cast<std::uint32_t>(value)), Status::invalid_argument, "huge");
    refused(randomNetwork(4097, {{1, NeuralActivation::relu}}), Status::invalid_argument, "wide");
}
// The largest weights and inputs allowed still give numbers.
void extremes(CpuBackend backend) {
    using enum NeuralActivation;
    for (const auto activation : {linear, relu, leakyRelu, tanh, sigmoid, softsign, silu}) {
        auto bytes = randomNetwork(
            4, {{20, activation}, {20, activation}, {20, activation}, {3, activation}});
        for (std::size_t at = 24 + 4 * 8; at < bytes.size(); at += 4)
            put(bytes, std::bit_cast<std::uint32_t>(at % 28 ? 1e15f : -1e15f), at);
        DenseNetworkRunner runner;
        check(runner.prepare(loaded(sealed(bytes)), backend), "prepare");
        for (const float value : {std::numeric_limits<float>::max(), -1e30f, 1.f, 0.f, 1e-42f}) {
            const std::array<float, 4> in{value, value, -value, value};
            std::array<float, 3> out{};
            check(runner.process(in, out), "extreme");
            for (const auto x : out)
                require(std::abs(x) <= DenseNetwork::maximumValue, "an extreme output");
        }
    }
}
// The fast tanh, against the real one, and the same bits on every processor.
void curves() {
    using enum NeuralActivation;
    std::array<std::vector<float>, 2> heard;
    for (const auto activation : {tanh, sigmoid, silu}) {
        auto bytes = randomNetwork(1, {{1, activation}});
        put(bytes, std::bit_cast<std::uint32_t>(1.f), 32);
        put(bytes, 0, 36);
        const auto network = loaded(sealed(bytes));
        for (const std::size_t i : {0u, 1u}) {
            DenseNetworkRunner runner;
            check(runner.prepare(network, i ? CpuBackend::automatic : CpuBackend::scalar),
                  "prepare");
            AudioBuffer<float> in, out;
            check(in.resize(1, 40001), "input");
            check(out.resize(1, 40001), "output");
            for (std::size_t n = 0; n < 40001; ++n)
                in.block().channel(0)[n] = float(n) * .001f - 20;
            check(runner.process(AudioBlock<const float>(in.block()), out.block()), "curve");
            for (std::size_t n = 0; n < 40001; ++n) {
                const double x = in.block().channel(0)[n], y = out.block().channel(0)[n];
                const auto s = 1 / (1 + std::exp(-x));
                const auto wanted = activation == tanh      ? std::tanh(x)
                                    : activation == sigmoid ? s
                                                            : x * s;
                require(std::abs(y - wanted) < 5e-7 * std::max(1., std::abs(x)), "curve");
                heard[i].push_back(float(y));
            }
        }
    }
    require(heard[0] == heard[1], "processors differ");
}
void costsAndRefusals() {
    using enum NeuralActivation;
    DenseNetworkRunner runner;
    std::array<float, 5> five{};
    std::array<float, 7> seven{};
    require(runner.process(five, seven) == Status::not_prepared && !runner.info().inputs,
            "not prepared");
    require(runner.prepare(nullptr) == Status::invalid_argument, "no network");
    check(runner.prepare(loaded(randomNetwork(5, {{10, tanh}, {20, relu}, {7, sigmoid}}))),
          "prepare");
    const auto info = runner.info();
    require(info.inputs == 5 && info.outputs == 7 && info.layers == 3 &&
                info.multiplications == 50 + 200 + 140 && info.parameters == 390 + 37 &&
                info.activations == 17 && info.runnerBytes >= 2 * 20 * sizeof(float),
            "announced costs");
    require(runner.process(seven, seven) == Status::channel_mismatch &&
                runner.process(five, five) == Status::channel_mismatch,
            "sizes");
    five[2] = std::numeric_limits<float>::quiet_NaN();
    seven.fill(3);
    require(runner.process(five, seven) == Status::invalid_argument && seven[0] == 3,
            "not a number");
    AudioBuffer<float> data;
    check(data.resize(12, 16), "buffer");
    const auto all = data.block();
    std::array<float*, 7> rows;
    for (std::size_t i = 0; i < 7; ++i)
        rows[i] = all.channel(i + 3).data();
    std::array<const float*, 5> in;
    for (std::size_t i = 0; i < 5; ++i)
        in[i] = all.channel(i).data();
    require(runner.process(AudioBlock<const float>(in.data(), 5, 16),
                           AudioBlock<float>(rows.data(), 7, 16)) == Status::partial_overlap,
            "overlap");
}
void allocationFree() {
    using enum NeuralActivation;
    struct Audit {
        DenseNetworkRunner runner;
        AudioBuffer<float> in, out;
        std::array<float, 8> one{};
        std::array<float, 2> two{};
        bool failed = false;
    } audit;
    check(audit.runner.prepare(loaded(randomNetwork(8, {{32, tanh}, {32, silu}, {2, linear}}))),
          "prepare");
    check(audit.in.resize(8, 500), "input");
    check(audit.out.resize(2, 500), "output");
    runRealtimeAudit(
        [](void* context) noexcept {
            auto& a = *static_cast<Audit*>(context);
            for (int i = 0; i < 50; ++i) {
                a.failed |= a.runner.process(AudioBlock<const float>(a.in.block()),
                                             a.out.block()) != Status::ok;
                a.failed |= a.runner.process(a.one, a.two) != Status::ok;
            }
        },
        &audit);
    require(!audit.failed, "audited calls");
}
} // namespace
void denseNetworkRegression() {
    for (const auto backend : {CpuBackend::scalar, CpuBackend::automatic}) {
        reference(everyNetwork, everyInputs, everyOutputs, backend);
        reference(shaperNetwork, shaperInputs, shaperOutputs, backend);
        framesAndBlocks(backend);
        extremes(backend);
    }
    curves();
    refusedFiles();
    costsAndRefusals();
    allocationFree();
}
