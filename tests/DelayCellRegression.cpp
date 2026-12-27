// Sample-level delay, modulated all-pass and shelves set by Q: same values as the block classes,
// state transfer, refused arguments and allocation audit.
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cydsp/CyDSP.h>
#include <limits>
#include <numbers>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
void runRealtimeAudit(void (*function)(void*) noexcept, void* context);
namespace {
using namespace cydsp;
void require(bool value, const char* message) {
    if (!value)
        throw std::runtime_error(std::string("delay cell: ") + message);
}
void ok(Status status, const char* message) {
    require(status == Status::ok, message);
}
constexpr bool cellAtCompileTime() {
    std::array<double, 8> memory{};
    DelayCell<double> cell;
    if (cell.attach(memory) != Status::ok)
        return false;
    for (int i = 1; i <= 5; ++i)
        cell.push(i);
    return cell.read(0) == 5 && cell.read(4) == 1 && cell.readLinear(1.5) == 3.5 &&
           cell.readCubic(1.5) == 3.5 && cell.readLagrange(1.5) == 3.5;
}
static_assert(cellAtCompileTime());
static_assert(std::is_trivially_copyable_v<DelayCell<float>>);
static_assert(DelayCell<float>::memoryFrames(0) == 4 &&
              DelayCell<float>::memoryFrames(1021) == 1024 &&
              DelayCell<float>::memoryFrames(1022) == 2048);

template <class T> void sameAsHistory() {
    constexpr std::size_t capacity = 256;
    std::vector<T> memory(capacity, T(9));
    DelayCell<T> cell;
    CircularHistory<T> history;
    ok(cell.attach(memory), "attach");
    ok(history.prepare(1, capacity), "history");
    std::mt19937 random(3);
    std::uniform_real_distribution<double> noise(-1, 1), position(0, 1);
    for (std::size_t frame = 0; frame < 3000; ++frame) {
        const T input = T(noise(random));
        cell.push(input);
        ok(history.pushFrame({&input, 1}), "push");
        const auto whole = std::size_t(position(random) * (capacity - 1));
        const double linear = position(random) * (capacity - 2),
                     cubic = 1 + position(random) * (capacity - 4);
        require(cell.read(whole) == history.read(0, double(whole)), "whole age");
        require(cell.readLinear(linear) == history.read(0, linear), "linear");
        require(cell.readCubic(cubic) == history.read(0, cubic, HistoryInterpolation::catmullRom),
                "cubic");
        require(cell.readLagrange(cubic) == history.read(0, cubic, HistoryInterpolation::lagrange3),
                "lagrange");
    }
    for (const double age : {0., 1., double(capacity - 2)})
        require(cell.readLinear(age) == cell.read(std::size_t(age)), "linear at a sample");
    for (const double age : {1., 2., double(capacity - 3)})
        require(cell.readCubic(age) == cell.read(std::size_t(age)) &&
                    cell.readLagrange(age) == cell.read(std::size_t(age)),
                "cubic at a sample");
}
template <class T> void sameAsDiffuser() {
    constexpr std::size_t frames = 2000;
    constexpr double feedback = .6;
    for (const std::size_t delay : {1u, 2u, 37u, 256u}) {
        Diffuser<T> diffuser;
        const DiffusionStage stage{delay, feedback};
        ok(diffuser.prepare({48000, frames, 1}, {&stage, 1}), "diffuser");
        std::vector<T> memory(256), in(frames), expected(frames);
        std::mt19937 random(5);
        std::uniform_real_distribution<double> noise(-1, 1);
        for (auto& value : in)
            value = T(noise(random));
        const T* source = in.data();
        T* target = expected.data();
        ok(diffuser.process({&source, 1, frames}, {&target, 1, frames}), "diffuser block");
        for (const int kind : {0, 1, 2}) {
            if (kind == 2 && (delay < 2 || delay > 254))
                continue;
            if (kind == 1 && delay > 255)
                continue;
            AllPassCell<T> cell;
            ok(cell.attach(memory), "all-pass memory");
            for (std::size_t i = 0; i < frames; ++i) {
                const T output = kind == 0   ? cell.next(in[i], delay, feedback)
                                 : kind == 1 ? cell.nextLinear(in[i], double(delay), feedback)
                                             : cell.nextCubic(in[i], double(delay), feedback);
                require(output == expected[i], "all-pass of a whole delay");
            }
        }
    }
    // Between samples: the energy stays, except what the interpolation takes in the highs.
    std::vector<T> memory(64);
    AllPassCell<T> cell;
    ok(cell.attach(memory), "all-pass memory");
    std::vector<double> response(8192);
    for (std::size_t i = 0; i < response.size(); ++i)
        response[i] = double(cell.nextCubic(i ? T{} : T{1}, 23.4, .7));
    for (const double frequency : {100., 1000., 4000.}) {
        std::complex<double> sum = 0;
        for (std::size_t i = 0; i < response.size(); ++i)
            sum +=
                response[i] * std::polar(1., -2 * std::numbers::pi * frequency / 48000 * double(i));
        require(std::abs(std::abs(sum) - 1) < .01, "all-pass keeps the level");
    }
    // Swept and driven hard, it stays bounded.
    double peak = 0;
    std::mt19937 random(7);
    std::uniform_real_distribution<double> noise(-1, 1);
    for (int i = 0; i < 200000; ++i)
        peak = std::max(peak, std::abs(double(cell.nextCubic(T(noise(random)),
                                                             30 + 27 * std::sin(i * .003), .7))));
    require(peak < 12, "swept all-pass is bounded");
}
template <class T> void state() {
    std::vector<T> small(32), large(128), saved(32), other(32);
    DelayCell<T> source, target;
    DelayState state;
    require(source.attach(std::span<T>()) == Status::invalid_argument &&
                source.attach({large.data(), 2}) == Status::invalid_argument &&
                source.attach({large.data(), 48}) == Status::invalid_argument &&
                source.capacity() == 0,
            "refused memory");
    require(source.saveState(state, saved) == Status::not_prepared &&
                source.restoreState(state, saved) == Status::not_prepared,
            "state needs a memory");
    ok(source.attach(small), "small memory");
    ok(target.attach(large), "large memory");
    for (int i = 0; i < 45; ++i)
        source.push(T(i) / 8);
    require(source.saveState(state, {saved.data(), 16}) == Status::invalid_argument,
            "save needs the whole capacity");
    ok(source.saveState(state, saved), "save");
    require(state.frames == 32 && saved[0] == T(44) / 8 && saved[31] == T(13) / 8, "newest first");
    target.push(T(77));
    ok(target.restoreState(state, saved), "restore");
    require(target.read(40) == T{}, "what is missing is silent");
    for (int i = 0; i < 200; ++i) {
        const double age = 1 + (i % 28) + .37;
        if (i < 2)
            require(source.readCubic(age) == target.readCubic(age), "restored line goes on");
        source.push(T(i));
        target.push(T(i));
    }
    const auto before = target;
    auto wrong = state;
    wrong.format.kind = StateKind::biquad;
    require(target.restoreState(wrong, saved) == Status::unsupported_format, "other kind");
    wrong = state;
    wrong.format.version = 2;
    require(target.restoreState(wrong, saved) == Status::incompatible_version, "other version");
    wrong = state;
    wrong.frames = 31;
    require(target.restoreState(wrong, saved) == Status::invalid_argument, "other size");
    std::vector<T> longer(256);
    DelayState longState{DelayCell<T>::stateFormat, 256};
    require(target.restoreState(longState, longer) == Status::invalid_argument, "too long");
    saved[3] = std::numeric_limits<T>::quiet_NaN();
    require(target.restoreState(state, saved) == Status::invalid_argument, "not a number");
    require(target.read(0) == before.read(0) && target.read(100) == before.read(100),
            "a refused state changes nothing");
    target.reset();
    require(target.read(0) == T{} && target.read(127) == T{}, "reset");
}
double magnitude(const BiquadCoefficients& c, double frequency) {
    const auto z = std::polar(1., -2 * std::numbers::pi * frequency / 48000);
    return std::abs((c.b0 + c.b1 * z + c.b2 * z * z) / (1. + c.a1 * z + c.a2 * z * z));
}
void shelves() {
    for (const bool high : {false, true})
        for (const double gain : {-18., -3., 6., 24.}) {
            BiquadCoefficients slope, q, steep;
            ok(designShelfBiquad(high, 48000, 1500, 1, gain, slope), "slope shelf");
            ok(designResonantShelfBiquad(high, 48000, 1500, std::numbers::sqrt2 / 2, gain, q),
               "Q shelf");
            for (const auto member :
                 {&BiquadCoefficients::b0, &BiquadCoefficients::b1, &BiquadCoefficients::b2,
                  &BiquadCoefficients::a1, &BiquadCoefficients::a2})
                require(std::abs(slope.*member - q.*member) < 1e-12, "slope 1 is Q = 0.707");
            ok(designResonantShelfBiquad(high, 48000, 1500, 6, gain, steep), "resonant shelf");
            const double level = std::pow(10, gain / 20), kept = high ? 1 : 23999,
                         changed = high ? 23999 : 1;
            require(std::abs(magnitude(steep, changed) / level - 1) < 1e-3 &&
                        std::abs(magnitude(steep, kept) - 1) < 1e-3,
                    "resonant shelf keeps its levels");
            // Half the gain in decibels at the frequency itself, whatever Q; a peak beside it.
            double peak = 0;
            for (double frequency = 500; frequency < 5000; frequency *= 1.01)
                peak = std::max(peak, magnitude(steep, frequency));
            require(std::abs(magnitude(steep, 1500) / std::sqrt(level) - 1) < 1e-9 &&
                        std::abs(magnitude(slope, 1500) / std::sqrt(level) - 1) < 1e-9 &&
                        peak > 1.2 * std::max(1., level),
                    "resonant shelf rings");
            PreparedBiquad<float> prepared;
            ok(prepared.setCoefficients(steep), "prepared shelf");
        }
    BiquadCoefficients result{.25, 0, 0, 0, 0};
    const auto refused = [&](double rate, double frequency, double q, double gain) {
        require(designResonantShelfBiquad(true, rate, frequency, q, gain, result) ==
                        Status::invalid_argument &&
                    result.b0 == .25,
                "refused shelf");
    };
    refused(0, 100, 1, 0);
    refused(48000, 24000, 1, 0);
    refused(48000, 100, 0, 0);
    refused(48000, 100, 1, 121);
    refused(48000, 100, std::numeric_limits<double>::infinity(), 0);
}
struct Audit {
    std::vector<float> first = std::vector<float>(1024), second = std::vector<float>(1024),
                       saved = std::vector<float>(1024);
    DelayCell<float> line;
    AllPassCell<float> allPass;
    double sum = 0;
};
} // namespace
void delayCellRegression() {
    sameAsHistory<float>();
    sameAsHistory<double>();
    sameAsDiffuser<float>();
    sameAsDiffuser<double>();
    state<float>();
    state<double>();
    shelves();
    Audit audit;
    ok(audit.line.attach(audit.first), "audit line");
    ok(audit.allPass.attach(audit.second), "audit all-pass");
    runRealtimeAudit(
        [](void* context) noexcept {
            auto& a = *static_cast<Audit*>(context);
            for (int i = 0; i < 4000; ++i) {
                a.line.push(float(i % 17));
                a.sum += a.allPass.nextCubic(a.line.readCubic(500.25), 300.5, .5);
            }
            DelayState saved;
            (void)a.line.saveState(saved, a.saved);
            (void)a.line.restoreState(saved, a.saved);
            a.line.reset();
        },
        &audit);
}
