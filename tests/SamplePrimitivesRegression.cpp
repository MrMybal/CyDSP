// Sample-level primitives and the reference voice: independent references, state transfer,
// block-size independence and allocation audit.
#include "../examples/ReferenceVoice.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cydsp/CyDSP.h>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>
void runRealtimeAudit(void (*function)(void*) noexcept, void* context);
namespace {
using namespace cydsp;
using namespace cydsp::examples;
constexpr double nan = std::numeric_limits<double>::quiet_NaN(),
                 infinity = std::numeric_limits<double>::infinity();
void require(bool value, const char* message) {
    if (!value)
        throw std::runtime_error(std::string("sample primitives: ") + message);
}
void ok(Status status, const char* message) {
    require(status == Status::ok, message);
}
struct Noise {
    std::uint64_t state = 0x9e3779b97f4a7c15ULL;
    double next() noexcept {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        return static_cast<double>((state * 2685821657736338717ULL) >> 11) * 0x1.0p-52 - 1;
    }
};
static_assert(std::is_trivially_copyable_v<BiquadState>);
static_assert(std::is_trivially_copyable_v<ExponentialAdsrState>);
static_assert(std::is_trivially_copyable_v<BiquadCell<float>>);
static_assert(std::is_trivially_copyable_v<PreparedBiquad<float>>);
static_assert(sizeof(BiquadCell<float>) == 2 * sizeof(float));
constexpr bool cellAtCompileTime() {
    PreparedBiquad<double> coefficients;
    if (coefficients.setCoefficients({0.5, 0.25, 0.125, -0.5, 0.25}) != Status::ok ||
        coefficients.setCoefficients({1, 0, 0, 0, 1}) != Status::invalid_argument)
        return false;
    BiquadCell<double> cell;
    return cell.next(coefficients, 1) == 0.5 && cell.next(coefficients, 0) == 0.5 &&
           cell.next(coefficients, 0) == 0.25 && cell.next(coefficients, 0) == 0;
}
static_assert(cellAtCompileTime());

// ---- Biquad -------------------------------------------------------------------------------
// Direct form I: another topology, with its own memory, in double precision.
struct DirectForm {
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    double next(const BiquadCoefficients& c, double x) noexcept {
        const double y = c.b0 * x + c.b1 * x1 + c.b2 * x2 - c.a1 * y1 - c.a2 * y2;
        x2 = x1;
        x1 = x;
        y2 = y1;
        y1 = y;
        return y;
    }
};
std::vector<BiquadCoefficients> designs(double rate) {
    std::vector<BiquadCoefficients> result(6);
    ok(designBiquad(BiquadType::lowPass, rate, 1200, 0.707, result[0]), "low-pass design");
    ok(designBiquad(BiquadType::highPass, rate, 300, 4, result[1]), "high-pass design");
    ok(designBiquad(BiquadType::bandPass, rate, 5000, 12, result[2]), "band-pass design");
    ok(designPeakingBiquad(rate, 800, 2, 9, result[3]), "bell design");
    ok(designShelfBiquad(true, rate, 6000, 0.8, -12, result[4]), "shelf design");
    return result; // The last entry stays the identity.
}
template <class T> std::vector<T> signal(int kind, std::size_t frames) {
    std::vector<T> result(frames);
    Noise noise;
    for (std::size_t i = 0; i < frames; ++i)
        result[i] = static_cast<T>(kind == 0 ? (i == 0) : kind == 1 ? noise.next() : 0);
    return result;
}
template <class T> void cellMatchesBlocks() {
    constexpr std::size_t frames = 3000;
    // The recurrence rounds in T; the reference does not. Poles near the unit circle amplify
    // that rounding: at most 4.9e-5 in float and 2.1e-13 in double for these designs.
    const double tolerance = std::same_as<T, float> ? 1e-4 : 1e-12;
    for (const double rate : {44100., 48000., 96000.})
        for (const auto& design : designs(rate))
            for (int kind = 0; kind < 3; ++kind) {
                const auto input = signal<T>(kind, frames);
                PreparedBiquad<T> coefficients;
                ok(coefficients.setCoefficients(design), "prepared coefficients");
                BiquadCell<T> cell;
                DirectForm reference;
                std::vector<T> single(frames), block(input);
                double error = 0;
                for (std::size_t i = 0; i < frames; ++i) {
                    single[i] = cell.next(coefficients, input[i]);
                    error = std::max(
                        error, std::abs(single[i] -
                                        reference.next(coefficients.coefficients(), input[i])));
                }
                require(error < tolerance, "cell against direct form I");
                Biquad<T> filter;
                ok(filter.prepare({rate, 512, 1}), "block filter");
                ok(filter.setCoefficients(design), "block coefficients");
                const std::array<std::size_t, 5> sizes{1, 16, 64, 7, 512};
                for (std::size_t done = 0, turn = 0; done < frames; ++turn) {
                    const auto count = std::min(sizes[turn % sizes.size()], frames - done);
                    T* pointer = block.data() + done;
                    ok(filter.process({&pointer, 1, count}, {&pointer, 1, count}), "block");
                    done += count;
                }
                require(single == block, "cell and block outputs");
                BiquadState expected;
                ok(filter.saveState(0, expected), "block state");
                const auto actual = cell.saveState();
                require(actual.z1 == expected.z1 && actual.z2 == expected.z2,
                        "cell and block final states");
                if (kind == 2)
                    require(actual.z1 == 0 && actual.z2 == 0 &&
                                std::all_of(single.begin(), single.end(),
                                            [](T value) { return value == 0; }),
                            "silence stays silent");
            }
}
template <class T> void modulatedCoefficients() {
    // Coefficients change inside a block. The block filter has to be cut at each change; the
    // cell is not. The written-out recurrence is the reference: with moving coefficients,
    // another topology would be another filter.
    constexpr std::size_t frames = 2048;
    const auto input = signal<T>(1, frames);
    PreparedBiquad<T> coefficients;
    BiquadCell<T> cell;
    Biquad<T> filter;
    ok(filter.prepare({48000, 512, 1}), "modulated block filter");
    double z1 = 0, z2 = 0, error = 0;
    std::vector<T> block(input);
    for (std::size_t frame = 0, turn = 0; frame < frames; ++turn) {
        const auto count = std::min(1 + (turn * 13) % 37, frames - frame);
        BiquadCoefficients next;
        ok(designBiquad(BiquadType::lowPass, 48000,
                        400 + 3000 * (1 + std::sin(static_cast<double>(turn) * 0.3)), 2, next),
           "modulated design");
        ok(coefficients.setCoefficients(next), "modulated coefficients");
        ok(filter.setCoefficients(next), "modulated block coefficients");
        T* pointer = block.data() + frame;
        ok(filter.process({&pointer, 1, count}, {&pointer, 1, count}), "modulated block");
        const auto c = coefficients.coefficients();
        for (std::size_t i = 0; i < count; ++i, ++frame) {
            const T value = cell.next(coefficients, input[frame]);
            require(value == block[frame], "modulated cell and block");
            const double x = input[frame], y = c.b0 * x + z1;
            z1 = c.b1 * x - c.a1 * y + z2;
            z2 = c.b2 * x - c.a2 * y;
            error = std::max(error, std::abs(value - y));
        }
    }
    require(error < (std::same_as<T, float> ? 2e-5 : 1e-13), "modulated reference");
}
template <class T> void coefficientErrors() {
    PreparedBiquad<T> coefficients;
    BiquadCoefficients design;
    ok(designBiquad(BiquadType::lowPass, 48000, 900, 1, design), "error design");
    ok(coefficients.setCoefficients(design), "error coefficients");
    BiquadCell<T> cell, witness;
    for (int i = 0; i < 20; ++i)
        require(cell.next(coefficients, T(0.5)) == witness.next(coefficients, T(0.5)), "twins");
    const auto before = coefficients.coefficients();
    for (const BiquadCoefficients& bad :
         {BiquadCoefficients{1, 0, 0, 0, 1}, BiquadCoefficients{1, 0, 0, -2.1, 1.05},
          BiquadCoefficients{nan, 0, 0, 0, 0}, BiquadCoefficients{infinity, 0, 0, 0, 0}})
        require(coefficients.setCoefficients(bad) == Status::invalid_argument, "bad coefficients");
    // Stable in double, on the unit circle once rounded to float.
    require((coefficients.setCoefficients({1, 0, 0, 0, 0.999999999999}) == Status::ok) ==
                std::same_as<T, double>,
            "stability after rounding");
    if constexpr (std::same_as<T, double>)
        ok(coefficients.setCoefficients(design), "restore coefficients");
    const auto after = coefficients.coefficients();
    require(before.b0 == after.b0 && before.b1 == after.b1 && before.b2 == after.b2 &&
                before.a1 == after.a1 && before.a2 == after.a2,
            "a refused set keeps the previous coefficients");
    require(cell.next(coefficients, 1) == witness.next(coefficients, 1), "state after errors");
    // One cell is cleared; the other keeps its memory.
    cell.reset();
    const auto cleared = cell.saveState(), kept = witness.saveState();
    require(cleared.z1 == 0 && cleared.z2 == 0 && kept.z1 != 0, "independent reset");
}
template <class T> void biquadTransfer() {
    constexpr std::size_t frames = 600, cut = 237;
    const auto input = signal<T>(1, frames);
    BiquadCoefficients design;
    ok(designBiquad(BiquadType::bandPass, 48000, 700, 8, design), "transfer design");
    PreparedBiquad<T> coefficients;
    ok(coefficients.setCoefficients(design), "transfer coefficients");
    BiquadCell<T> witness, first, second;
    std::vector<T> expected(frames);
    for (std::size_t i = 0; i < frames; ++i)
        expected[i] = witness.next(coefficients, input[i]);
    for (std::size_t i = 0; i < cut; ++i)
        (void)first.next(coefficients, input[i]);
    const auto state = first.saveState();
    ok(second.restoreState(state), "cell transfer");
    // The block filter continues the same signal on its second channel only.
    Biquad<T> filter;
    ok(filter.prepare({48000, frames, 2}), "transfer block filter");
    ok(filter.setCoefficients(design), "transfer block coefficients");
    ok(filter.restoreState(1, state), "cell to block transfer");
    std::vector<T> silent(frames), block(input);
    T* pointers[]{silent.data() + cut, block.data() + cut};
    ok(filter.process({pointers, 2, frames - cut}, {pointers, 2, frames - cut}), "continue block");
    for (std::size_t i = cut; i < frames; ++i) {
        require(second.next(coefficients, input[i]) == expected[i], "cell continuation");
        require(block[i] == expected[i] && silent[i] == 0, "block continuation");
    }
    // Refusals leave the destination untouched.
    const auto kept = second.saveState();
    auto other = state;
    other.format.precision =
        std::same_as<T, float> ? StatePrecision::float64 : StatePrecision::float32;
    require(second.restoreState(other) == Status::unsupported_format, "precision mismatch");
    other = state;
    other.format.kind = StateKind::exponentialAdsr;
    require(second.restoreState(other) == Status::unsupported_format, "kind mismatch");
    other = state;
    ++other.format.version;
    require(second.restoreState(other) == Status::incompatible_version, "version mismatch");
    require(second.restoreState({}) == Status::unsupported_format, "default state");
    for (const double bad : {nan, infinity, -infinity}) {
        other = state;
        other.z2 = bad;
        require(second.restoreState(other) == Status::invalid_argument, "non-finite state");
        require(filter.restoreState(1, other) == Status::invalid_argument, "non-finite channel");
    }
    if constexpr (std::same_as<T, float>) {
        other = state;
        other.z1 = 1e300;
        require(second.restoreState(other) == Status::invalid_argument, "state beyond float");
    }
    const auto unchanged = second.saveState();
    require(unchanged.z1 == kept.z1 && unchanged.z2 == kept.z2, "refused transfer");
    BiquadState read;
    require(filter.restoreState(2, state) == Status::channel_mismatch &&
                filter.saveState(2, read) == Status::channel_mismatch,
            "missing channel");
    Biquad<T> unprepared;
    require(unprepared.restoreState(0, state) == Status::not_prepared &&
                unprepared.saveState(0, read) == Status::not_prepared,
            "unprepared block filter");
}

// ---- Waveforms ----------------------------------------------------------------------------
double independentSaw(double phase, double increment) {
    // Naive ramp plus the integral of a two-sample triangle, written around the nearest wrap.
    const double distance = (phase < 0.5 ? phase : phase - 1) / (increment > 0 ? increment : 1);
    double residual = 0;
    if (increment > 0 && std::abs(distance) < 1)
        residual =
            distance >= 0 ? -(1 - distance) * (1 - distance) : (1 + distance) * (1 + distance);
    return 2 * phase - 1 - residual;
}
void waveformValues() {
    const std::array<double, 9> increments{0, 1e-9, 0.001, 0.0123, 0.1, 0.25, 0.4, 0.4999, 0.5};
    std::vector<double> phases{0, 1e-12, 0.25, 0.5, 0.75, std::nextafter(1., 0.), 1 - 1e-12};
    for (const double increment : increments)
        for (const double part : {0.5, 0.999, 1., 1.001})
            for (const double phase : {increment * part, 1 - increment * part})
                if (phase >= 0 && phase < 1)
                    phases.push_back(phase);
    Noise noise;
    for (int i = 0; i < 500; ++i)
        phases.push_back((noise.next() + 1) / 2);
    for (const double phase : phases) {
        require(wrapPhase(phase) == phase, "phase already wrapped");
        require(std::abs(sineAtPhase(phase) - std::sin(2 * std::numbers::pi * phase)) == 0 &&
                    std::abs(triangleAtPhase(phase) -
                             (phase < 0.5 ? 4 * phase - 1 : 3 - 4 * phase)) < 1e-15,
                "sine and triangle");
        for (const double increment : increments) {
            const double saw = sawAtPhase(phase, increment);
            require(std::abs(saw - independentSaw(phase, increment)) < 1e-14, "saw reference");
            require(std::abs(saw) <= 1 + 1e-15, "saw range");
            require(saw == wrappedSaw(phase, increment), "unchecked saw");
            require(saw == sawAtPhase(phase, increment), "repeatable value");
            for (const double width : {0., 0.01, 0.3, 0.5, 0.77, 1.}) {
                const double centered = centeredPulseAtPhase(phase, increment, width),
                             pulse = pulseAtPhase(phase, increment, width);
                require(std::abs(pulse - centered - (2 * width - 1)) < 1e-15, "pulse conventions");
                double after = phase - width;
                after += after < 0;
                require(std::abs(centered - (independentSaw(after < 1 ? after : 0, increment) -
                                             independentSaw(phase, increment))) < 2e-14,
                        "pulse reference");
                const bool flat = phase > increment && phase < 1 - increment &&
                                  std::abs(phase - width) > increment && increment < 0.1;
                if (flat && width > 0 && width < 1)
                    require(std::abs(pulse - (phase < width ? 1 : -1)) < 1e-14, "pulse levels");
            }
            // Offset phases, on both sides of the wrap.
            for (const double cycles : {-3., -1., 1., 2.})
                if (phase > 1e-6 && phase < 1 - 1e-6 && increment >= 0.001)
                    require(std::abs(sawAtPhase(phase + cycles, increment) - saw) < 1e-11 &&
                                std::abs(triangleAtPhase(phase + cycles) - triangleAtPhase(phase)) <
                                    1e-14,
                            "offset phase");
        }
    }
    // The square of the oscillator is the pulse of width one half.
    for (const double phase : phases)
        for (const double increment : {0.001, 0.0123, 0.1}) {
            const double half = phase < 0.5 ? phase + 0.5 : phase - 0.5;
            require(std::abs(pulseAtPhase(phase, increment, 0.5) -
                             ((phase < 0.5 ? 1. : -1.) + polyBlep(phase, increment) -
                              polyBlep(half, increment))) < 1e-14,
                    "square");
        }
}
void waveformDomain() {
    require(wrapPhase(-1e-300) == 0 && wrapPhase(1) == 0 && wrapPhase(-0.25) == 0.75 &&
                wrapPhase(7.5) == 0.5,
            "wrap");
    for (const double phase : {nan, infinity, -infinity})
        require(wrapPhase(phase) == 0 && sineAtPhase(phase) == 0 && triangleAtPhase(phase) == -1 &&
                    sawAtPhase(phase, 0.1) == sawAtPhase(0, 0.1),
                "non-finite phase");
    for (const double increment : {-1e-9, 0.5000001, 3., nan, infinity, -infinity})
        require(!isPhaseIncrement(increment) && sawAtPhase(0.3, increment) == 0 &&
                    pulseAtPhase(0.3, increment, 0.2) == 0 &&
                    centeredPulseAtPhase(0.3, increment, 0.2) == 0,
                "increment outside the domain");
    require(pulseAtPhase(0.3, 0.01, nan) == 0 && centeredPulseAtPhase(0.3, 0.01, nan) == 0,
            "non-finite width");
    for (const double phase : {0., 0.2, 0.995}) {
        require(pulseAtPhase(phase, 0.01, -2) == -1 &&
                    std::abs(pulseAtPhase(phase, 0.01, 5) - 1) < 1e-15,
                "width bounds");
        require(pulseAtPhase(phase, 0.01, infinity) == pulseAtPhase(phase, 0.01, 1), "wide pulse");
    }
}
void waveformSpectrum() {
    // Whole number of cycles over the window: every harmonic falls on one bin and everything
    // else is aliasing. The reference is the Fourier series, 2 / (pi * k) for the saw.
    constexpr std::size_t frames = 4096, cycles = 211;
    constexpr double increment = double(cycles) / double(frames);
    std::vector<std::complex<double>> input(frames), corrected(frames), naive(frames);
    ComplexFft<double> fft;
    ok(fft.prepare(frames), "spectrum plan");
    const auto transform = [&](auto wave, std::vector<std::complex<double>>& output) {
        for (std::size_t i = 0; i < frames; ++i)
            input[i] = wave(static_cast<double>((i * cycles) % frames) / double(frames));
        ok(fft.process(input, output, FftDirection::forward), "spectrum");
        for (auto& bin : output)
            bin *= 2.0 / double(frames);
    };
    const auto aliasing = [&](const std::vector<std::complex<double>>& spectrum, std::size_t end) {
        double energy = 0;
        for (std::size_t bin = 1; bin < end; ++bin)
            if (bin % cycles)
                energy += std::norm(spectrum[bin]);
        return energy;
    };
    transform([&](double phase) { return sawAtPhase(phase, increment); }, corrected);
    transform([](double phase) { return 2 * phase - 1; }, naive);
    require(std::abs(corrected[0]) < 1e-12, "saw mean");
    // Measured against the naive saw: 15 dB less aliasing in all, 41 dB less below fs / 8. What
    // remains sits near Nyquist.
    require(aliasing(corrected, frames / 2) < aliasing(naive, frames / 2) / 20 &&
                aliasing(corrected, frames / 8) < aliasing(naive, frames / 8) / 5000,
            "saw aliasing");
    // The correction is a linear filter: a triangle of two samples, sinc^2 in frequency.
    for (std::size_t k = 1; k <= 4; ++k) {
        const double x = std::numbers::pi * double(k) * increment, sinc = std::sin(x) / x;
        require(std::abs(std::abs(corrected[k * cycles]) -
                         2 / (std::numbers::pi * double(k)) * sinc * sinc) < 0.004,
                "saw harmonics");
    }
    for (const double width : {0.1, 0.25, 0.5, 0.8}) {
        transform([&](double phase) { return centeredPulseAtPhase(phase, increment, width); },
                  corrected);
        require(std::abs(corrected[0]) < 1e-3, "centered pulse mean");
        for (std::size_t k = 1; k <= 4; ++k) {
            const double x = std::numbers::pi * double(k) * increment, sinc = std::sin(x) / x,
                         series = 4 / (std::numbers::pi * double(k)) *
                                  std::abs(std::sin(std::numbers::pi * double(k) * width));
            require(std::abs(std::abs(corrected[k * cycles]) - series * sinc * sinc) < 0.008,
                    "pulse harmonics");
        }
        transform([&](double phase) { return pulseAtPhase(phase, increment, width); }, corrected);
        require(std::abs(corrected[0].real() / 2 - (2 * width - 1)) < 1e-3, "pulse mean");
    }
}
void oscillatorsUnchanged() {
    // The formulas of the standalone oscillator, written out here.
    for (const auto waveform :
         {Waveform::sine, Waveform::triangle, Waveform::saw, Waveform::square})
        for (const double hz : {0., 55., 997., 15000., 24000.}) {
            Oscillator<double> oscillator;
            ok(oscillator.prepare({48000, 64, 1}), "oscillator");
            ok(oscillator.setFrequency(hz), "oscillator frequency");
            oscillator.setWaveform(waveform);
            const double increment = hz / 48000;
            double phase = 0;
            for (int i = 0; i < 2000; ++i) {
                const double value = oscillator.next(),
                             expected = waveform == Waveform::sine       ? sineAtPhase(phase)
                                        : waveform == Waveform::triangle ? triangleAtPhase(phase)
                                        : waveform == Waveform::saw
                                            ? sawAtPhase(phase, increment)
                                            : pulseAtPhase(phase, increment, 0.5);
                // The square looks for its second edge at phase + 0.5, the pulse at phase - 0.5.
                require(waveform == Waveform::square ? std::abs(value - expected) < 1e-12
                                                     : value == expected,
                        "standalone oscillator");
                phase += increment;
                if (phase >= 1)
                    phase -= 1;
            }
        }
}

// ---- Exponential envelope -----------------------------------------------------------------
PreparedExponentialAdsr shape(double rate, std::size_t step,
                              const ExponentialAdsrParameters& parameters = {}) {
    PreparedExponentialAdsr result;
    ok(result.prepare(rate, step), "envelope prepare");
    ok(result.setParameters(parameters), "envelope parameters");
    return result;
}
void envelopeCurve() {
    for (const double rate : {44100., 48000., 96000.}) {
        const ExponentialAdsrParameters p{0.01, 0.04, 0.6, 0.08};
        const auto prepared = shape(rate, 1, p);
        ExponentialAdsr envelope;
        require(!envelope.active() && envelope.next(prepared) == 0, "idle envelope");
        envelope.noteOn();
        // Closed form of each stage against the running recurrence.
        std::size_t n = 0;
        while (envelope.stage() == EnvelopeStage::attack) {
            const double value = envelope.next(prepared),
                         exact = 1.3 - 1.3 * std::exp(-double(++n) / (0.01 * rate));
            require(envelope.stage() == EnvelopeStage::attack ? std::abs(value - exact) < 1e-11
                                                              : value == 1 && exact >= 1 - 1e-11,
                    "attack curve");
        }
        // From 0 to 1 in ln(target / (target - 1)) time constants.
        require(std::abs(double(n) - 0.01 * rate * std::log(1.3 / 0.3)) <= 1, "attack duration");
        for (n = 0; envelope.stage() == EnvelopeStage::decay;) {
            const double value = envelope.next(prepared);
            require(std::abs(value - (0.6 + 0.4 * std::exp(-double(++n) / (0.04 * rate)))) < 1e-11,
                    "decay curve");
        }
        require(std::abs(envelope.value() - 0.6) < 1e-4, "sustain threshold");
        const auto hold = static_cast<int>(rate * 0.04 * 40);
        for (int i = 0; i < hold; ++i)
            (void)envelope.next(prepared);
        // Settles where a step no longer changes the rounded level: epsilon * constant * rate.
        require(std::abs(envelope.value() - 0.6) < 1e-12 && envelope.active(), "sustain level");
        envelope.noteOff();
        const double from = envelope.value();
        for (n = 0; envelope.active();) {
            const double value = envelope.next(prepared);
            require(!envelope.active() ||
                        std::abs(value - from * std::exp(-double(++n) / (0.08 * rate))) < 1e-11,
                    "release curve");
            require(n < std::size_t(rate * 2), "release ends");
        }
        require(envelope.value() == 0 && envelope.next(prepared) == 0, "true silence");
        require(std::abs(double(n) - 0.08 * rate * std::log(from / 1e-5)) <= 2, "release duration");
    }
}
void envelopeFractions() {
    const auto prepared = shape(48000, 16, {0.02, 0.05, 0.5, 0.1});
    const auto stages = {EnvelopeStage::attack, EnvelopeStage::decay, EnvelopeStage::sustain,
                         EnvelopeStage::release};
    for (const auto stage : stages) {
        ExponentialAdsr whole;
        auto state = whole.saveState();
        state.stage = stage;
        state.level = stage == EnvelopeStage::sustain ? 0.3 : 0.8;
        for (const double part : {0.5, 0.0625, 0.9375, 0.3}) {
            ExponentialAdsr split;
            ok(whole.restoreState(state), "whole step state");
            ok(split.restoreState(state), "split step state");
            const double expected = whole.next(prepared);
            (void)split.next(prepared, part);
            const double actual = split.next(prepared, 1 - part);
            require(whole.stage() == stage && split.stage() == stage &&
                        std::abs(actual - expected) < 1e-15,
                    "split step");
        }
    }
    // Fractions outside ]0, 1[.
    ExponentialAdsr envelope, reference;
    envelope.noteOn();
    reference.noteOn();
    require(envelope.next(prepared, 0.25) > 0, "first fraction");
    (void)reference.next(prepared, 0.25);
    const double level = envelope.value();
    for (const double none : {0., -1., -infinity, nan})
        require(envelope.next(prepared, none) == level, "no progress");
    require(envelope.next(prepared, 4) == reference.next(prepared), "at most one step");
}
void envelopeEvents() {
    const auto prepared = shape(48000, 1, {0.005, 0.02, 0.25, 0.03});
    ExponentialAdsr envelope;
    envelope.noteOff();
    require(!envelope.active(), "release while idle");
    envelope.noteOn();
    for (int i = 0; i < 100; ++i)
        (void)envelope.next(prepared);
    // Release during the attack, then retrigger: both start from the current level.
    double level = envelope.value();
    require(envelope.stage() == EnvelopeStage::attack && level < 1, "still in attack");
    envelope.noteOff();
    require(envelope.value() == level && envelope.next(prepared) < level, "release from attack");
    level = envelope.value();
    envelope.noteOn();
    require(envelope.value() == level && envelope.next(prepared) > level, "retrigger from level");
    // A new sustain during the hold is reached along the decay curve, without a jump.
    for (int i = 0; i < 48000; ++i)
        (void)envelope.next(prepared);
    require(envelope.stage() == EnvelopeStage::sustain, "hold");
    const auto louder = shape(48000, 1, {0.005, 0.02, 0.75, 0.03});
    level = envelope.value();
    const double next = envelope.next(louder);
    require(envelope.stage() == EnvelopeStage::sustain && next > level &&
                std::abs(next - level - 0.5 * (1 - std::exp(-1 / 960.))) < 1e-9,
            "sustain edit");
    for (int i = 0; i < 48000; ++i)
        (void)envelope.next(louder);
    require(std::abs(envelope.value() - 0.75) < 1e-12, "new sustain");
    // Zero durations: one stage per step, each on its target.
    const auto instant = shape(48000, 16, {0, 0, 0.4, 0});
    envelope.reset();
    envelope.noteOn();
    require(envelope.next(instant, 0.1) == 1 && envelope.stage() == EnvelopeStage::decay &&
                envelope.next(instant, 0.1) == 0.4 && envelope.stage() == EnvelopeStage::sustain,
            "instant attack and decay");
    envelope.noteOff();
    require(envelope.next(instant, 0.1) == 0 && !envelope.active(), "instant release");
    // A note held at zero settles far below hearing, never among subnormal values.
    const auto pluck = shape(48000, 16, {0, 0.002, 0, 0.1});
    envelope.noteOn();
    for (int i = 0; i < 2000; ++i)
        require(envelope.next(pluck) >= 1e-30, "no subnormal level");
    require(envelope.value() < 1.001e-30 && envelope.active(), "held at zero");
    envelope.noteOff();
    require(envelope.next(pluck) == 0 && !envelope.active(), "release from zero");
}
void envelopeErrors() {
    PreparedExponentialAdsr prepared;
    require(prepared.setParameters({}) == Status::not_prepared, "unprepared parameters");
    ExponentialAdsr envelope;
    envelope.noteOn();
    require(envelope.next(prepared) == 0, "unprepared envelope is silent");
    for (const double rate : {0., -1., nan, infinity, 2e9})
        require(prepared.prepare(rate) == Status::invalid_spec, "invalid rate");
    require(prepared.prepare(48000, 0) == Status::invalid_spec, "empty step");
    ok(prepared.prepare(48000), "valid rate");
    ok(prepared.setParameters({0.01, 0.02, 0.3, 0.04}), "valid parameters");
    ExponentialAdsr first, second;
    first.noteOn();
    second.noteOn();
    const auto copy = prepared;
    const auto refused = [&](auto edit) {
        ExponentialAdsrParameters p;
        edit(p);
        require(prepared.setParameters(p) == Status::invalid_argument, "invalid parameters");
    };
    for (const double bad : {-1., nan, infinity, 86401.}) {
        refused([&](auto& p) { p.attackTimeConstant = bad; });
        refused([&](auto& p) { p.decayTimeConstant = bad; });
        refused([&](auto& p) { p.releaseTimeConstant = bad; });
        refused([&](auto& p) { p.sustain = bad; });
        refused([&](auto& p) { p.attackTarget = bad; });
        refused([&](auto& p) { p.decayTolerance = bad; });
        refused([&](auto& p) { p.releaseFloor = bad; });
    }
    refused([](auto& p) { p.attackTarget = 1; });
    refused([](auto& p) { p.releaseFloor = 0; });
    for (int i = 0; i < 3000; ++i)
        require(first.next(prepared) == second.next(copy), "refused parameters change nothing");
}
void envelopeTransfer() {
    const auto prepared = shape(48000, 16, {0.01, 0.05, 0.5, 0.05});
    for (const int cut : {3, 20, 60, 400, 730}) {
        ExponentialAdsr witness, first, second;
        const auto drive = [&](ExponentialAdsr& envelope, int step) {
            if (step == 0)
                envelope.noteOn();
            if (step == 700)
                envelope.noteOff();
            return envelope.next(prepared, step % 7 ? 1 : 0.4);
        };
        std::vector<double> expected;
        for (int step = 0; step < 1000; ++step)
            expected.push_back(drive(witness, step));
        for (int step = 0; step < cut; ++step)
            (void)drive(first, step);
        const auto state = first.saveState();
        ok(second.restoreState(state), "envelope transfer");
        for (int step = cut; step < 1000; ++step)
            require(drive(second, step) == expected[std::size_t(step)], "envelope continuation");
        const auto kept = first.saveState();
        const auto refused = [&](Status expectedStatus, auto edit) {
            auto bad = state;
            edit(bad);
            require(first.restoreState(bad) == expectedStatus, "invalid envelope state");
        };
        refused(Status::unsupported_format, [](auto& s) { s.format.kind = StateKind::biquad; });
        refused(Status::incompatible_version, [](auto& s) { s.format.version = 99; });
        for (const double level : {nan, infinity, -0.1, 1.5})
            refused(Status::invalid_argument, [&](auto& s) { s.level = level; });
        refused(Status::invalid_argument, [](auto& s) { s.stage = EnvelopeStage(17); });
        refused(Status::invalid_argument, [](auto& s) {
            s.stage = EnvelopeStage::idle;
            s.level = 0.5;
        });
        const auto after = first.saveState();
        require(after.level == kept.level && after.stage == kept.stage, "refused envelope state");
    }
}

// ---- Reference voice ----------------------------------------------------------------------
constexpr std::size_t songFrames = 8192;
std::vector<ParameterEvent> song(std::size_t voice) {
    const auto at = [&](std::size_t frame) { return frame + voice * 37; };
    const double hz = 110 * std::pow(2., double(voice % 24) / 12);
    const auto gate = std::uint32_t(VoiceParameter::gate),
               frequency = std::uint32_t(VoiceParameter::frequency);
    return {{frequency, at(5), hz}, {gate, at(5), 1},    {frequency, at(777), hz * 1.5},
            {gate, at(1501), 0},    {gate, at(1603), 1}, {frequency, at(2222), hz * 0.75},
            {gate, at(3001), 0}};
}
template <class T> VoicePatch<T> patchFor(double rate, std::size_t control) {
    BiquadCoefficients design;
    ok(designBiquad(BiquadType::lowPass, rate, 2400, 2, design), "voice filter");
    VoicePatch<T> patch;
    ok(patch.prepare(rate, {0.004, 0.02, 0.6, 0.003}, design, control), "voice patch");
    return patch;
}
// Renders [begin, end) of the song in blocks taken from `sizes` in turn.
template <class T>
void play(const VoicePatch<T>& patch, ReferenceVoice<T>& voice,
          const std::vector<ParameterEvent>& events, std::vector<T>& output, std::size_t begin,
          std::size_t end, std::span<const std::size_t> sizes) {
    std::vector<ParameterEvent> local;
    for (std::size_t turn = 0; begin < end; ++turn) {
        const auto count = std::min(sizes[turn % sizes.size()], end - begin);
        local.clear();
        for (auto event : events)
            if (event.frameOffset >= begin && event.frameOffset < begin + count) {
                event.frameOffset -= begin;
                local.push_back(event);
            }
        ok(voice.render(patch, local, std::span<T>(output).subspan(begin, count)), "voice render");
        begin += count;
    }
}
bool sameState(const VoiceState& a, const VoiceState& b) {
    return a.filter.z1 == b.filter.z1 && a.filter.z2 == b.filter.z2 &&
           a.envelope.level == b.envelope.level && a.envelope.stage == b.envelope.stage &&
           a.phase == b.phase && a.increment == b.increment && a.elapsed == b.elapsed;
}
// The whole voice again without the library: naive ramp and residual, closed recurrences, direct
// form I in double. Per-sample envelope only.
std::vector<double> independentVoice(double rate, std::size_t voice, const BiquadCoefficients& c) {
    std::vector<double> output(songFrames);
    const auto events = song(voice);
    const double attack = std::exp(-1 / (0.004 * rate)), decay = std::exp(-1 / (0.02 * rate)),
                 release = std::exp(-1 / (0.003 * rate));
    DirectForm filter;
    double phase = 0, increment = 0, level = 0;
    int stage = 0;
    for (std::size_t i = 0, next = 0; i < songFrames; ++i) {
        for (; next < events.size() && events[next].frameOffset == i; ++next)
            if (events[next].id == std::uint32_t(VoiceParameter::frequency))
                increment = events[next].value / rate;
            else if (events[next].value > 0)
                stage = 1;
            else if (stage)
                stage = 3;
        if (!stage)
            continue;
        if (stage == 1) {
            level = 1.3 - (1.3 - level) * attack;
            if (level >= 1) {
                level = 1;
                stage = 2;
            }
        } else if (stage == 2)
            level = 0.6 + (level - 0.6) * decay;
        else {
            level *= release;
            if (level < 1e-5)
                level = stage = 0;
        }
        output[i] = 0.25 * level * filter.next(c, independentSaw(phase, increment));
        phase += increment;
        phase -= phase >= 1;
    }
    return output;
}
template <class T> void voiceBlockSizes() {
    const std::array<std::vector<std::size_t>, 5> divisions{
        {{songFrames}, {1}, {16}, {64, 1, 7, 33}, {512}}};
    for (const double rate : {44100., 48000., 96000.})
        for (const std::size_t voice : {0u, 7u, 31u}) {
            const auto events = song(voice);
            const auto patch = patchFor<T>(rate, 1);
            // Per-sample envelope: cutting the blocks changes no bit.
            std::vector<T> expected(songFrames);
            ReferenceVoice<T> reference;
            play<T>(patch, reference, events, expected, 0, songFrames, divisions[0]);
            require(!reference.active(), "voice returns to silence");
            const auto independent = independentVoice(rate, voice, patch.filter.coefficients());
            double error = 0, peak = 0;
            for (std::size_t i = 0; i < songFrames; ++i) {
                error = std::max(error, std::abs(expected[i] - independent[i]));
                peak = std::max(peak, std::abs(double(expected[i])));
            }
            // Rounding of the filter in T: up to 2.9e-6 in float (96 kHz), 6.3e-15 in double.
            require(peak > 0.05 && error < (std::same_as<T, float> ? 1e-5 : 1e-13),
                    "voice against the independent render");
            for (const auto& sizes : divisions) {
                std::vector<T> output(songFrames);
                ReferenceVoice<T> tested;
                play<T>(patch, tested, events, output, 0, songFrames, sizes);
                require(output == expected && sameState(tested.saveState(), reference.saveState()),
                        "voice block sizes");
            }
            // 16-frame envelope steps: a cut adds a point on the exact exponential between two
            // ends of a chord, and may move a threshold by less than one step. Measured: 2.4e-3
            // at most, 2.2e-4 RMS, the same in float and double.
            const auto coarse = patchFor<T>(rate, 16);
            std::vector<T> whole(songFrames);
            ReferenceVoice<T> stepped;
            play<T>(coarse, stepped, events, whole, 0, songFrames, divisions[0]);
            for (const auto& sizes : divisions) {
                std::vector<T> output(songFrames);
                ReferenceVoice<T> tested;
                play<T>(coarse, tested, events, output, 0, songFrames, sizes);
                double maximum = 0, sum = 0;
                for (std::size_t i = 0; i < songFrames; ++i) {
                    const double difference = double(output[i]) - double(whole[i]);
                    maximum = std::max(maximum, std::abs(difference));
                    sum += difference * difference;
                }
                require(maximum < 0.005 && std::sqrt(sum / double(songFrames)) < 0.0005,
                        "stepped voice block sizes");
            }
        }
}
template <class T> void voiceReplacement() {
    const std::array<std::size_t, 1> block{64};
    for (const std::size_t control : {1u, 16u}) {
        const auto patch = patchFor<T>(48000, control);
        // Eight voices; the odd ones are replaced in the attack, the hold and the release.
        for (const std::size_t cut : {128u, 1088u, 1536u, 2560u, 3264u}) {
            std::vector<T> expected(songFrames), output(songFrames);
            std::array<ReferenceVoice<T>, 8> witnesses, voices;
            for (std::size_t v = 0; v < voices.size(); ++v) {
                play<T>(patch, witnesses[v], song(v), expected, 0, songFrames, block);
                play<T>(patch, voices[v], song(v), output, 0, cut, block);
                if (v % 2) {
                    ReferenceVoice<T> replacement;
                    ok(replacement.restoreState(patch, voices[v].saveState()), "voice transfer");
                    voices[v] = replacement;
                }
                play<T>(patch, voices[v], song(v), output, cut, songFrames, block);
                require(sameState(voices[v].saveState(), witnesses[v].saveState()),
                        "replaced voice state");
            }
            require(output == expected, "replacement in the middle of notes");
        }
    }
    // A refused transfer, then the destination plays on as if nothing had happened.
    const auto patch = patchFor<T>(48000, 1);
    ReferenceVoice<T> voice, witness;
    std::vector<T> output(songFrames), expected(songFrames);
    play<T>(patch, voice, song(0), output, 0, 1000, block);
    play<T>(patch, witness, song(0), expected, 0, 1000, block);
    for (int field = 0; field < 4; ++field) {
        auto bad = voice.saveState();
        if (field == 0)
            bad.phase = 1;
        else if (field == 1)
            bad.increment = 0.6;
        else if (field == 2)
            bad.elapsed = 1;
        else
            bad.envelope.level = nan;
        require(voice.restoreState(patch, bad) == Status::invalid_argument, "bad voice state");
    }
    play<T>(patch, voice, song(0), output, 1000, songFrames, block);
    play<T>(patch, witness, song(0), expected, 1000, songFrames, block);
    require(output == expected, "destination after a refused transfer");
    // Event errors are reported before the first sample.
    std::array<T, 8> untouched{};
    const ParameterEvent late{std::uint32_t(VoiceParameter::gate), 8, 1};
    voice.reset();
    require(voice.render(patch, {&late, 1}, untouched) == Status::invalid_argument &&
                !voice.active(),
            "event outside the block");
}
template <class T> struct Audit {
    VoicePatch<T> patch;
    BiquadCoefficients design;
    std::vector<ParameterEvent> events;
    std::array<T, 512> output{};
    std::array<ReferenceVoice<T>, 32> voices;
    Biquad<T> filter;
    bool passed = true;
    static void run(void* raw) noexcept {
        auto& s = *static_cast<Audit*>(raw);
        const auto check = [&](Status status) { s.passed = s.passed && status == Status::ok; };
        PreparedExponentialAdsr shape = s.patch.envelope;
        for (int pass = 0; pass < 8; ++pass) {
            check(s.patch.filter.setCoefficients(s.design));
            check(shape.setParameters({0.001 * pass, 0.01, 0.5, 0.01}));
            s.patch.envelope = shape;
            for (auto& voice : s.voices) {
                check(voice.render(s.patch, pass ? std::span<const ParameterEvent>{} : s.events,
                                   s.output));
                check(voice.restoreState(s.patch, voice.saveState()));
            }
            T* pointer = s.output.data();
            check(s.filter.process({&pointer, 1, 512}, {&pointer, 1, 512}));
            BiquadState state;
            check(s.filter.saveState(0, state));
            check(s.filter.restoreState(0, state));
        }
        for (auto& voice : s.voices)
            voice.reset();
    }
};
template <class T> void allocationFree() {
    for (const std::size_t control : {1u, 16u}) {
        Audit<T> audit;
        audit.patch = patchFor<T>(48000, control);
        ok(designBiquad(BiquadType::lowPass, 48000, 1000, 1, audit.design), "audit design");
        audit.events = {{std::uint32_t(VoiceParameter::frequency), 3, 440},
                        {std::uint32_t(VoiceParameter::gate), 3, 1},
                        {std::uint32_t(VoiceParameter::gate), 301, 0}};
        ok(audit.filter.prepare({48000, 512, 1}), "audit filter");
        runRealtimeAudit(Audit<T>::run, &audit);
        require(audit.passed, "primitives run without allocation");
    }
}
template <class T> void typed() {
    cellMatchesBlocks<T>();
    modulatedCoefficients<T>();
    coefficientErrors<T>();
    biquadTransfer<T>();
    voiceBlockSizes<T>();
    voiceReplacement<T>();
    allocationFree<T>();
}
} // namespace
void samplePrimitivesRegression() {
    typed<float>();
    typed<double>();
    waveformValues();
    waveformDomain();
    waveformSpectrum();
    oscillatorsUnchanged();
    envelopeCurve();
    envelopeFractions();
    envelopeEvents();
    envelopeErrors();
    envelopeTransfer();
}
