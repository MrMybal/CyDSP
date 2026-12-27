// A client of the sample-level primitives that has the headers only. This program is not linked
// with the library: a primitive or a preparation that needs it fails to link here.
#include "../examples/ReferenceVoice.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cydsp/processors/DelayCell.h>
namespace {
using namespace cydsp;
bool failed = false;
void require(bool value, const char* what) {
    if (!value) {
        std::fprintf(stderr, "FAIL header-only client: %s\n", what);
        failed = true;
    }
}
double magnitude(const BiquadCoefficients& c, double frequency, double sampleRate) {
    const double w = 2 * std::numbers::pi * frequency / sampleRate;
    const auto power = [&](double c0, double c1, double c2) {
        const double re = c0 + c1 * std::cos(w) + c2 * std::cos(2 * w),
                     im = c1 * std::sin(w) + c2 * std::sin(2 * w);
        return re * re + im * im;
    };
    return std::sqrt(power(c.b0, c.b1, c.b2) / power(1, c.a1, c.a2));
}
template <class T> void filters() {
    constexpr double rate = 48000, frequency = 1200, q = 2;
    for (const auto type : {BiquadType::lowPass, BiquadType::highPass, BiquadType::bandPass,
                            BiquadType::notch, BiquadType::allPass}) {
        BiquadCoefficients design;
        PreparedBiquad<T> prepared;
        require(designBiquad(type, rate, frequency, q, design) == Status::ok &&
                    prepared.setCoefficients(design) == Status::ok,
                "designBiquad");
        // The response read from the cell itself is the one that was designed.
        BiquadCell<T> cell;
        double re = 0, im = 0;
        for (int i = 0; i < 20000; ++i) {
            const double h = cell.next(prepared, i ? T{} : T{1}),
                         w = 2 * std::numbers::pi * 2000 / rate * i;
            re += h * std::cos(w);
            im += h * std::sin(w);
        }
        require(std::abs(std::hypot(re, im) - magnitude(design, 2000, rate)) < 1e-4,
                "cell response");
    }
    BiquadCoefficients peak, shelf, repeated;
    require(designPeakingBiquad(rate, frequency, q, 6, peak) == Status::ok &&
                std::abs(magnitude(peak, frequency, rate) - std::pow(10, 0.3)) < 1e-9,
            "designPeakingBiquad");
    require(designShelfBiquad(false, rate, frequency, 0.7, -6, shelf) == Status::ok &&
                std::abs(magnitude(shelf, 1, rate) - std::pow(10, -0.3)) < 1e-4,
            "designShelfBiquad");
    PeakingBiquadDesigner designer;
    require(designer.prepare(rate, frequency, q) == Status::ok &&
                designer.design(6, repeated) == Status::ok &&
                std::abs(repeated.b0 - peak.b0) < 1e-12,
            "PeakingBiquadDesigner");
    BiquadCell<T> copy;
    require(copy.restoreState(BiquadCell<T>{}.saveState()) == Status::ok, "BiquadState");
}
void envelopes() {
    PreparedExponentialAdsr shape;
    require(shape.setParameters({}) == Status::not_prepared &&
                shape.prepare(48000, 16) == Status::ok &&
                shape.setParameters({.attackTimeConstant = 0.001, .sustain = 0.5}) == Status::ok,
            "PreparedExponentialAdsr");
    ExponentialAdsr whole, parts;
    whole.noteOn();
    parts.noteOn();
    for (int i = 0; i < 2; ++i) {
        (void)whole.next(shape);
        (void)parts.next(shape, 0.25);
        (void)parts.next(shape, 0.75);
    }
    require(std::abs(whole.value() - parts.value()) < 1e-12 && whole.value() > 0.3,
            "ExponentialAdsr");
    require(parts.restoreState(whole.saveState()) == Status::ok && parts.value() == whole.value(),
            "ExponentialAdsrState");
}
void waveforms() {
    double sum = 0;
    for (int i = 0; i < 100; ++i) {
        const double phase = wrapPhase(i * 0.01);
        sum += sineAtPhase(phase) + triangleAtPhase(phase) + sawAtPhase(phase, 0.01) +
               pulseAtPhase(phase, 0.01, 0.5) + centeredPulseAtPhase(phase, 0.01, 0.3);
    }
    require(std::abs(sum) < 1e-6, "waveforms have no mean");
}
template <class T> void delays() {
    std::array<T, 64> memory{}, other{}, saved{};
    DelayCell<T> line;
    AllPassCell<T> allPass;
    require(line.attach(memory) == Status::ok && allPass.attach(other) == Status::ok,
            "delay memory");
    double energy = 0;
    for (int i = 0; i < 4000; ++i) {
        line.push(T(i % 50));
        const double output = double(allPass.nextCubic(i ? T{} : T{1}, 20.5, 0.6));
        energy += output * output;
    }
    require(line.read(0) == T(49) && std::abs(double(line.readLinear(3.5)) - 45.5) < 1e-6 &&
                std::abs(double(line.readCubic(3.5)) - 45.5) < 1e-6 &&
                std::abs(double(line.readLagrange(3.5)) - 45.5) < 1e-6,
            "DelayCell");
    // Halfway between two samples, the interpolation takes some of the highest frequencies.
    require(energy > 0.7 && energy < 1.0001, "AllPassCell");
    DelayState state;
    require(line.saveState(state, saved) == Status::ok &&
                allPass.line().restoreState(state, saved) == Status::ok &&
                allPass.line().read(7) == line.read(7),
            "DelayState");
    BiquadCoefficients shelf;
    require(designResonantShelfBiquad(true, 48000, 1200, 2, 6, shelf) == Status::ok &&
                std::abs(magnitude(shelf, 1200, 48000) - std::pow(10, 0.15)) < 1e-9,
            "designResonantShelfBiquad");
}
template <class T> void voice() {
    BiquadCoefficients design;
    examples::VoicePatch<T> patch;
    require(designBiquad(BiquadType::lowPass, 48000, 2000, 0.7, design) == Status::ok &&
                patch.prepare(48000, {}, design, 16) == Status::ok,
            "voice preparation");
    examples::ReferenceVoice<T> player;
    std::array<T, 512> output{};
    const std::array<ParameterEvent, 2> events{
        {{std::uint32_t(examples::VoiceParameter::frequency), 0, 220},
         {std::uint32_t(examples::VoiceParameter::gate), 0, 1}}};
    require(player.render(patch, events, output) == Status::ok, "voice");
    double energy = 0;
    for (const auto sample : output)
        energy += double(sample) * double(sample);
    require(energy > 0.01, "voice is heard");
}
} // namespace
int main() {
    filters<float>();
    filters<double>();
    envelopes();
    waveforms();
    delays<float>();
    delays<double>();
    voice<float>();
    voice<double>();
    if (failed)
        return 1;
    std::puts("PASS sample primitives from the headers only");
}
