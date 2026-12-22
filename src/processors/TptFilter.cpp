#include "cydsp/processors/TptFilter.h"
#include "detail/PreciseSections.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <stdexcept>
#include <vector>
namespace cydsp {
namespace {
bool frequencyValid(double frequency, double rate) noexcept {
    return isFinite(frequency) && frequency > 0 && frequency < rate * 0.5;
}
struct Integrators {
    double a = 0, b = 0;
};
// The response is selected once per channel, outside the sample loops.
template <class T, class Output>
void runFirstOrder(const T* input, T* output, std::size_t frames, double gain, Integrators& memory,
                   Output law) noexcept {
    double state = memory.a;
    for (std::size_t i = 0; i < frames; ++i) {
        const double x = input[i], v = (x - state) * gain, low = v + state;
        state = low + v;
        output[i] = static_cast<T>(law(x, low));
    }
    memory.a = state;
}
template <class T, class Output>
void runSecondOrder(const T* input, T* output, std::size_t frames, double g, double a,
                    Integrators& memory, Output law) noexcept {
    double z1 = memory.a, z2 = memory.b;
    for (std::size_t i = 0; i < frames; ++i) {
        const double x = input[i], v3 = x - z2, band = a * (z1 + g * v3), low = z2 + g * band;
        z1 = 2 * band - z1;
        z2 = 2 * low - z2;
        output[i] = static_cast<T>(law(x, band, low));
    }
    memory = {z1, z2};
}
} // namespace
template <Sample T> struct TptFilter<T>::State {
    ProcessSpec spec;
    std::vector<Integrators> memory;
    double g = 0, k = 1, a = 1;
    TptFilterMode mode = TptFilterMode::lowPass;
};
#define CYDSP_LIFETIME(Class)                                                                      \
    template <Sample T> Class<T>::Class() = default;                                               \
    template <Sample T> Class<T>::~Class() = default;                                              \
    template <Sample T> Class<T>::Class(Class&&) noexcept = default;                               \
    template <Sample T> Class<T>& Class<T>::operator=(Class&&) noexcept = default;
CYDSP_LIFETIME(TptFilter)
template <Sample T> Status TptFilter<T>::prepare(const ProcessSpec& spec) noexcept {
    if (!spec.isValid())
        return Status::invalid_spec;
    try {
        auto next = std::make_unique<State>();
        next->spec = spec;
        next->memory.resize(spec.channels);
        next->g = std::tan(std::numbers::pi * 0.1);
        next->k = std::sqrt(2.0);
        next->a = 1 / (1 + next->g * (next->g + next->k));
        state_.swap(next);
        return Status::ok;
    } catch (const std::bad_alloc&) {
        return Status::allocation_failed;
    } catch (const std::length_error&) {
        return Status::invalid_argument;
    }
}
template <Sample T>
Status TptFilter<T>::setParameters(double frequency, double q, TptFilterMode mode) noexcept {
    if (!state_)
        return Status::not_prepared;
    if (!frequencyValid(frequency, state_->spec.sampleRate) || !isFinite(q) || q <= 0 || q > 1000 ||
        unsigned(mode) > unsigned(TptFilterMode::firstOrderAllPass))
        return Status::invalid_argument;
    const double g = std::tan(std::numbers::pi * frequency / state_->spec.sampleRate), k = 1 / q,
                 a = 1 / (1 + g * (g + k));
    if (!isFinite(g) || !isFinite(a))
        return Status::invalid_argument;
    state_->g = g;
    state_->k = k;
    state_->a = a;
    state_->mode = mode;
    return Status::ok;
}
template <Sample T> void TptFilter<T>::reset() noexcept {
    if (state_)
        std::fill(state_->memory.begin(), state_->memory.end(), Integrators{});
}
template <Sample T>
Status TptFilter<T>::process(AudioBlock<const T> in, AudioBlock<T> out) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    const auto status = validateProcessBlocks(s.spec, in, out);
    if (status != Status::ok)
        return status;
    const double g = s.g, k = s.k, a = s.a, first = s.g / (1 + s.g);
    for (std::size_t ch = 0; ch < in.channels(); ++ch) {
        const T* x = in.channel(ch).data();
        T* y = out.channel(ch).data();
        auto& z = s.memory[ch];
        const auto n = in.frames();
        switch (s.mode) {
        case TptFilterMode::lowPass:
            runSecondOrder(x, y, n, g, a, z, [](double, double, double low) { return low; });
            break;
        case TptFilterMode::bandPass:
            runSecondOrder(x, y, n, g, a, z, [](double, double band, double) { return band; });
            break;
        case TptFilterMode::highPass:
            runSecondOrder(x, y, n, g, a, z, [k](double input, double band, double low) {
                return input - k * band - low;
            });
            break;
        case TptFilterMode::notch:
            runSecondOrder(x, y, n, g, a, z,
                           [k](double input, double band, double) { return input - k * band; });
            break;
        case TptFilterMode::allPass:
            runSecondOrder(x, y, n, g, a, z,
                           [k](double input, double band, double) { return input - 2 * k * band; });
            break;
        case TptFilterMode::firstOrderLowPass:
            runFirstOrder(x, y, n, first, z, [](double, double low) { return low; });
            break;
        case TptFilterMode::firstOrderHighPass:
            runFirstOrder(x, y, n, first, z, [](double input, double low) { return input - low; });
            break;
        case TptFilterMode::firstOrderAllPass:
            runFirstOrder(x, y, n, first, z,
                          [](double input, double low) { return 2 * low - input; });
            break;
        }
    }
    return Status::ok;
}
// Two cascaded second-order Butterworth sections per branch (LR4), in double precision:
// at 192 kHz a 20 Hz crossover rounded to float would miss its gain by several decibels.
template <Sample T> struct LinkwitzRiley<T>::State {
    using Branch = std::array<detail::SectionMemory, 2>;
    ProcessSpec spec;
    BiquadCoefficients low, high;
    std::vector<Branch> lowMemory, highMemory;
};
CYDSP_LIFETIME(LinkwitzRiley)
namespace {
Status designCrossover(double rate, double frequency, BiquadCoefficients& low,
                       BiquadCoefficients& high) noexcept {
    const auto status = designBiquad(BiquadType::lowPass, rate, frequency, std::sqrt(0.5), low);
    return status == Status::ok
               ? designBiquad(BiquadType::highPass, rate, frequency, std::sqrt(0.5), high)
               : status;
}
} // namespace
template <Sample T> Status LinkwitzRiley<T>::prepare(const ProcessSpec& spec) noexcept {
    if (!spec.isValid())
        return Status::invalid_spec;
    try {
        auto next = std::make_unique<State>();
        next->spec = spec;
        next->lowMemory.resize(spec.channels);
        next->highMemory.resize(spec.channels);
        const auto status =
            designCrossover(spec.sampleRate, spec.sampleRate * 0.1, next->low, next->high);
        if (status != Status::ok)
            return status;
        state_.swap(next);
        return Status::ok;
    } catch (const std::bad_alloc&) {
        return Status::allocation_failed;
    } catch (const std::length_error&) {
        return Status::invalid_argument;
    }
}
template <Sample T> Status LinkwitzRiley<T>::setFrequency(double frequency) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    if (!frequencyValid(frequency, s.spec.sampleRate))
        return Status::invalid_argument;
    BiquadCoefficients low, high;
    const auto status = designCrossover(s.spec.sampleRate, frequency, low, high);
    if (status != Status::ok)
        return status;
    // Far below 1 mHz even double coefficients cannot hold the passband gain.
    const double denominator = 1 + low.a1 + low.a2;
    if (!low.isStable() || !high.isStable() ||
        !(std::abs(low.b0 + low.b1 + low.b2 - denominator) <= .01 * denominator))
        return Status::invalid_argument;
    s.low = low;
    s.high = high;
    return Status::ok;
}
template <Sample T> void LinkwitzRiley<T>::reset() noexcept {
    if (state_) {
        std::fill(state_->lowMemory.begin(), state_->lowMemory.end(), typename State::Branch{});
        std::fill(state_->highMemory.begin(), state_->highMemory.end(), typename State::Branch{});
    }
}
template <Sample T>
Status LinkwitzRiley<T>::process(AudioBlock<const T> in, AudioBlock<T> low,
                                 AudioBlock<T> high) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    auto status = validateProcessBlocks(s.spec, in, low);
    if (status != Status::ok)
        return status;
    status = validateProcessBlocks(s.spec, in, high);
    if (status != Status::ok)
        return status;
    const auto bytes = in.frames() * sizeof(T);
    for (std::size_t a = 0; a < low.channels(); ++a)
        for (std::size_t b = 0; b < high.channels(); ++b) {
            if (!bytes)
                continue;
            const auto x = reinterpret_cast<std::uintptr_t>(low.channel(a).data()),
                       y = reinterpret_cast<std::uintptr_t>(high.channel(b).data());
            if ((x <= y && y - x < bytes) || (y < x && x - y < bytes))
                return Status::partial_overlap;
        }
    // Either output may be the input itself: each frame is read before both writes.
    for (std::size_t ch = 0; ch < in.channels(); ++ch) {
        const T* source = in.channel(ch).data();
        T *lower = low.channel(ch).data(), *upper = high.channel(ch).data();
        auto lowState = s.lowMemory[ch], highState = s.highMemory[ch];
        const auto lowPass = s.low, highPass = s.high;
        for (std::size_t i = 0; i < in.frames(); ++i) {
            const double x = source[i];
            const double l = detail::runSection(detail::runSection(x, lowPass, lowState[0]),
                                                lowPass, lowState[1]);
            const double h = detail::runSection(detail::runSection(x, highPass, highState[0]),
                                                highPass, highState[1]);
            lower[i] = static_cast<T>(l);
            upper[i] = static_cast<T>(h);
        }
        s.lowMemory[ch] = lowState;
        s.highMemory[ch] = highState;
    }
    return Status::ok;
}
template <Sample T> struct LadderFilter<T>::State {
    ProcessSpec spec;
    std::vector<std::array<double, 4>> poles;
    double g = 0, resonance = 0, drive = 1;
};
CYDSP_LIFETIME(LadderFilter)
template <Sample T> Status LadderFilter<T>::prepare(const ProcessSpec& spec) noexcept {
    if (!spec.isValid())
        return Status::invalid_spec;
    try {
        auto next = std::make_unique<State>();
        next->spec = spec;
        next->poles.resize(spec.channels);
        const double g = std::tan(std::numbers::pi * 0.1);
        next->g = g / (1 + g);
        state_.swap(next);
        return Status::ok;
    } catch (const std::bad_alloc&) {
        return Status::allocation_failed;
    } catch (const std::length_error&) {
        return Status::invalid_argument;
    }
}
template <Sample T>
Status LadderFilter<T>::setParameters(double frequency, double resonance, double drive) noexcept {
    if (!state_)
        return Status::not_prepared;
    if (!frequencyValid(frequency, state_->spec.sampleRate) || !isFinite(resonance) ||
        resonance < 0 || resonance > 1 || !isFinite(drive) || drive <= 0 || drive > 64)
        return Status::invalid_argument;
    const double g = std::tan(std::numbers::pi * frequency / state_->spec.sampleRate);
    if (!isFinite(g))
        return Status::invalid_argument;
    state_->g = g / (1 + g);
    state_->resonance = 3.8 * resonance;
    state_->drive = drive;
    return Status::ok;
}
template <Sample T> void LadderFilter<T>::reset() noexcept {
    if (state_)
        std::fill(state_->poles.begin(), state_->poles.end(), std::array<double, 4>{});
}
template <Sample T>
Status LadderFilter<T>::process(AudioBlock<const T> in, AudioBlock<T> out) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    auto status = validateProcessBlocks(s.spec, in, out);
    if (status != Status::ok)
        return status;
    const double G = s.g * s.g * s.g * s.g;
    for (std::size_t ch = 0; ch < in.channels(); ++ch) {
        auto& z = s.poles[ch];
        for (std::size_t i = 0; i < in.frames(); ++i) {
            const double offset =
                (1 - s.g) * (s.g * s.g * s.g * z[0] + s.g * s.g * z[1] + s.g * z[2] + z[3]);
            const double x = std::tanh(static_cast<double>(in.channel(ch)[i]) * s.drive);
            const double u = (x - s.resonance * offset) / (1 + s.resonance * G);
            double y = u;
            for (auto& memory : z) {
                const double v = (y - memory) * s.g;
                y = v + memory;
                memory = y + v;
            }
            out.channel(ch)[i] = static_cast<T>(y / s.drive);
        }
    }
    return Status::ok;
}
#undef CYDSP_LIFETIME
Status designButterworth(BiquadType type, unsigned order, double rate, double cutoff,
                         std::span<BiquadCoefficients> output, std::size_t& count) noexcept {
    if ((type != BiquadType::lowPass && type != BiquadType::highPass) || order < 1 || order > 32 ||
        !isFinite(rate) || rate <= 0 || !frequencyValid(cutoff, rate) ||
        output.size() < (order + 1) / 2)
        return Status::invalid_argument;
    std::array<BiquadCoefficients, 16> next{};
    std::size_t n = 0;
    if (order % 2) {
        const double g = std::tan(std::numbers::pi * cutoff / rate), a = 1 / (1 + g);
        auto& c = next[n++];
        c.b0 = type == BiquadType::lowPass ? g * a : a;
        c.b1 = type == BiquadType::lowPass ? c.b0 : -c.b0;
        c.b2 = 0;
        c.a1 = (g - 1) * a;
        c.a2 = 0;
    }
    for (unsigned i = 0; i < order / 2; ++i) {
        const double angle = std::numbers::pi * (2 * static_cast<double>(i) + 1) / (2 * order);
        const double q = 1 / (2 * std::sin(angle));
        auto status = designBiquad(type, rate, cutoff, q, next[n++]);
        if (status != Status::ok)
            return status;
    }
    for (std::size_t i = 0; i < n; ++i)
        if (!next[i].isStable())
            return Status::invalid_argument;
    std::copy_n(next.begin(), n, output.begin());
    count = n;
    return Status::ok;
}
namespace {
double besselI0(double x) noexcept {
    double sum = 1, term = 1;
    for (unsigned n = 1; n < 100; ++n) {
        term *= x * x / (4 * static_cast<double>(n) * n);
        sum += term;
        if (term < sum * 1e-16)
            break;
    }
    return sum;
}
} // namespace
Status designWindowedFir(std::span<double> taps, double cutoff, bool highPass,
                         double attenuation) noexcept {
    if (taps.empty() || (highPass && taps.size() == 1) || taps.size() > 1048575 ||
        taps.size() % 2 == 0 || !isFinite(cutoff) || cutoff <= 0 || cutoff >= 0.5 ||
        !isFinite(attenuation) || attenuation < 0 || attenuation > 200)
        return Status::invalid_argument;
    const double beta = attenuation > 50    ? 0.1102 * (attenuation - 8.7)
                        : attenuation >= 21 ? 0.5842 * std::pow(attenuation - 21, 0.4) +
                                                  0.07886 * (attenuation - 21)
                                            : 0;
    const double denom = besselI0(beta), middle = static_cast<double>(taps.size() - 1) * 0.5;
    auto coefficient = [&](std::size_t i) {
        const double x = static_cast<double>(i) - middle, r = middle ? x / middle : 0;
        const double h = x == 0
                             ? 2 * cutoff
                             : std::sin(2 * std::numbers::pi * cutoff * x) / (std::numbers::pi * x);
        return h * besselI0(beta * std::sqrt(std::max(0.0, 1 - r * r))) / denom;
    };
    double sum = 0;
    for (std::size_t i = 0; i < taps.size(); ++i)
        sum += coefficient(i);
    if (!isFinite(sum) || sum == 0)
        return Status::invalid_argument;
    for (std::size_t i = 0; i < taps.size(); ++i)
        taps[i] = coefficient(i) / sum;
    if (highPass) {
        for (auto& value : taps)
            value = -value;
        taps[taps.size() / 2] += 1;
    }
    return Status::ok;
}
template class TptFilter<float>;
template class TptFilter<double>;
template class LinkwitzRiley<float>;
template class LinkwitzRiley<double>;
template class LadderFilter<float>;
template class LadderFilter<double>;
} // namespace cydsp
