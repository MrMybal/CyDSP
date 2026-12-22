#include "cydsp/processors/Restoration.h"
#include "detail/Analysis.h"
#include "detail/PreciseSections.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
namespace cydsp {
template <Sample T> struct SpectralDenoiser<T>::State {
    ProcessSpec spec;
    Stft<T> stft;
    DenoiseParameters p;
    std::vector<double> noise, persistent, gain;
    std::vector<std::size_t> dwell;
    std::size_t bins = 0, hop = 0;
    double smooth = 0, persist = 0;
    // Linear forms of the decibel and millisecond parameters.
    double floor = 0, resonance = 0, cut = 0;
    std::size_t required = 0;
    bool learningFirst = true;
    void update() noexcept {
        floor = std::pow(10., -p.reductionDb / 20);
        resonance = std::pow(10., p.resonanceThresholdDb / 10);
        cut = std::pow(10., -p.resonanceReductionDb / 20);
        required = std::size_t(std::ceil(p.persistenceMs * spec.sampleRate / 1000));
    }
    static void callback(void* raw, std::size_t ch, std::span<std::complex<T>> bins) noexcept {
        auto& s = *static_cast<State*>(raw);
        const auto base = ch * s.bins;
        for (std::size_t k = 0; k < s.bins; ++k) {
            const double power = std::norm(std::complex<double>(bins[k]));
            auto& average = s.persistent[base + k];
            average = power + s.persist * (average - power);
            if (s.p.learnNoise)
                s.noise[base + k] = s.learningFirst ? power : .95 * s.noise[base + k] + .05 * power;
        }
        for (std::size_t k = 0; k < s.bins; ++k) {
            const auto index = base + k;
            const double power = std::norm(std::complex<double>(bins[k]));
            double target = 1;
            if (!s.p.learnNoise && s.noise[index] > 0)
                target =
                    std::max(s.floor, std::sqrt(std::max(0., 1 - s.p.strength * s.noise[index] /
                                                                     std::max(1e-30, power))));
            if (s.p.resonanceReductionDb > 0) {
                double neighbours = 0;
                std::size_t count = 0;
                for (std::size_t j = k > 8 ? k - 8 : 0; j <= std::min(s.bins - 1, k + 8); ++j)
                    if (j + 1 < k || j > k + 1) {
                        neighbours += s.persistent[base + j];
                        ++count;
                    }
                const double ratio =
                    s.persistent[index] /
                    std::max(1e-30, neighbours / double(std::max<std::size_t>(1, count)));
                s.dwell[index] =
                    ratio > s.resonance ? std::min(s.required, s.dwell[index] + s.hop) : 0;
                if (s.dwell[index] >= s.required)
                    target *= s.cut;
            }
            auto& g = s.gain[index];
            g = target + s.smooth * (g - target);
            bins[k] *= T(g);
        }
        if (ch + 1 == s.spec.channels && s.p.learnNoise)
            s.learningFirst = false;
    }
};
template <Sample T> SpectralDenoiser<T>::SpectralDenoiser() = default;
template <Sample T> SpectralDenoiser<T>::~SpectralDenoiser() = default;
template <Sample T> SpectralDenoiser<T>::SpectralDenoiser(SpectralDenoiser&&) noexcept = default;
template <Sample T>
SpectralDenoiser<T>& SpectralDenoiser<T>::operator=(SpectralDenoiser&&) noexcept = default;
template <Sample T>
Status SpectralDenoiser<T>::prepare(const ProcessSpec& spec, const StftConfig& config,
                                    CpuBackend backend) noexcept {
    try {
        auto s = std::make_unique<State>();
        s->spec = spec;
        s->hop = config.hopFrames;
        auto status = s->stft.prepare(spec, config, backend);
        if (status != Status::ok)
            return status;
        s->bins = s->stft.bins();
        s->noise.resize(spec.channels * s->bins);
        s->persistent.resize(spec.channels * s->bins);
        s->gain.resize(spec.channels * s->bins, 1);
        s->dwell.resize(spec.channels * s->bins);
        s->smooth = std::exp(-double(s->hop) / (.03 * spec.sampleRate));
        s->persist = std::exp(-double(s->hop) / (.5 * spec.sampleRate));
        s->update();
        s->stft.setProcessor(State::callback, s.get());
        state_.swap(s);
        return Status::ok;
    } catch (...) {
        return Status::allocation_failed;
    }
}
template <Sample T> Status SpectralDenoiser<T>::setParameters(const DenoiseParameters& p) noexcept {
    if (!state_)
        return Status::not_prepared;
    if (!isFinite(p.reductionDb) || p.reductionDb < 0 || p.reductionDb > 96 ||
        !isFinite(p.strength) || p.strength < 0 || p.strength > 10 || !isFinite(p.smoothingMs) ||
        p.smoothingMs < 0 || p.smoothingMs > 10000 || !isFinite(p.resonanceThresholdDb) ||
        p.resonanceThresholdDb < 0 || p.resonanceThresholdDb > 96 ||
        !isFinite(p.resonanceReductionDb) || p.resonanceReductionDb < 0 ||
        p.resonanceReductionDb > 60 || !isFinite(p.persistenceMs) || p.persistenceMs < 1 ||
        p.persistenceMs > 10000)
        return Status::invalid_argument;
    auto& s = *state_;
    s.p = p;
    s.smooth = p.smoothingMs == 0
                   ? 0
                   : std::exp(-1000 * double(s.hop) / (p.smoothingMs * s.spec.sampleRate));
    s.persist = std::exp(-1000 * double(s.hop) / (p.persistenceMs * s.spec.sampleRate));
    s.update();
    return Status::ok;
}
template <Sample T>
Status SpectralDenoiser<T>::setNoiseProfile(std::span<const double> p) noexcept {
    if (!state_)
        return Status::not_prepared;
    if (p.size() != state_->noise.size())
        return Status::invalid_argument;
    for (auto v : p)
        if (!isFinite(v) || v < 0 || v > 1e200)
            return Status::invalid_argument;
    std::copy(p.begin(), p.end(), state_->noise.begin());
    state_->learningFirst = false;
    return Status::ok;
}
template <Sample T> std::span<const double> SpectralDenoiser<T>::noiseProfile() const noexcept {
    return state_ ? std::span<const double>(state_->noise) : std::span<const double>{};
}
template <Sample T>
Status SpectralDenoiser<T>::process(AudioBlock<const T> in, AudioBlock<T> out) noexcept {
    return state_ ? state_->stft.process(in, out) : Status::not_prepared;
}
template <Sample T> void SpectralDenoiser<T>::reset() noexcept {
    if (state_) {
        state_->stft.reset();
        std::fill(state_->persistent.begin(), state_->persistent.end(), 0);
        std::fill(state_->gain.begin(), state_->gain.end(), 1);
        std::fill(state_->dwell.begin(), state_->dwell.end(), 0);
    }
}
template <Sample T> std::size_t SpectralDenoiser<T>::latencyFrames() const noexcept {
    return state_ ? state_->stft.latencyFrames() : 0;
}

// Notches a few tenths of a hertz wide near 50 Hz need double-precision poles: in float the
// attenuation of a 60 dB notch at 48 kHz stops near 32 dB.
template <Sample T> struct Dehum<T>::State {
    ProcessSpec spec;
    std::array<BiquadCoefficients, 64> sections{};
    std::vector<detail::SectionMemory> memory; // maximum sections per channel
    std::size_t maximum = 0, active = 0;
};
template <Sample T> Dehum<T>::Dehum() = default;
template <Sample T> Dehum<T>::~Dehum() = default;
template <Sample T> Dehum<T>::Dehum(Dehum&&) noexcept = default;
template <Sample T> Dehum<T>& Dehum<T>::operator=(Dehum&&) noexcept = default;
template <Sample T>
Status Dehum<T>::prepare(const ProcessSpec& spec, std::size_t maximum) noexcept {
    if (!detail::validAnalysisSpec(spec) || !maximum || maximum > 64)
        return Status::invalid_spec;
    try {
        auto s = std::make_unique<State>();
        s->spec = spec;
        s->maximum = maximum;
        s->memory.resize(spec.channels * maximum);
        state_.swap(s);
        return Status::ok;
    } catch (...) {
        return Status::allocation_failed;
    }
}
template <Sample T> Status Dehum<T>::setParameters(const DehumParameters& p) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    if (!isFinite(p.fundamentalHz) || p.fundamentalHz < 10 ||
        p.fundamentalHz > s.spec.sampleRate * .25 || !isFinite(p.q) || p.q < .5 || p.q > 1000 ||
        !isFinite(p.reductionDb) || p.reductionDb < 0 || p.reductionDb > 120 ||
        p.harmonics > s.maximum)
        return Status::invalid_argument;
    std::array<BiquadCoefficients, 64> coefficients{};
    const double wet = 1 - std::pow(10., -p.reductionDb / 20);
    std::size_t active = 0;
    for (std::size_t i = 0; i < p.harmonics; ++i) {
        const double frequency = p.fundamentalHz * double(i + 1);
        if (frequency >= s.spec.sampleRate * .49)
            break;
        auto& c = coefficients[i];
        auto status = designBiquad(BiquadType::notch, s.spec.sampleRate, frequency, p.q, c);
        if (status != Status::ok)
            return status;
        c.b0 = (1 - wet) + wet * c.b0;
        c.b1 = (1 - wet) * c.a1 + wet * c.b1;
        c.b2 = (1 - wet) * c.a2 + wet * c.b2;
        if (!c.isStable())
            return Status::invalid_argument;
        active = i + 1;
    }
    std::copy_n(coefficients.begin(), active, s.sections.begin());
    for (std::size_t ch = 0; ch < s.spec.channels; ++ch)
        for (std::size_t i = active; i < s.active; ++i)
            s.memory[ch * s.maximum + i] = {};
    s.active = active;
    return Status::ok;
}
template <Sample T> Status Dehum<T>::process(AudioBlock<const T> in, AudioBlock<T> out) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    auto status = detail::validateAnalysis(s.spec, in);
    if (status != Status::ok)
        return status;
    status = validateProcessBlocks(s.spec, in, out);
    if (status != Status::ok)
        return status;
    for (std::size_t ch = 0; ch < in.channels(); ++ch)
        detail::runSections<T>(in.channel(ch).data(), out.channel(ch).data(), in.frames(),
                               {s.sections.data(), s.active}, s.memory.data() + ch * s.maximum);
    return Status::ok;
}
template <Sample T> void Dehum<T>::reset() noexcept {
    if (state_)
        std::fill(state_->memory.begin(), state_->memory.end(), detail::SectionMemory{});
}

template <Sample T> struct Declicker<T>::State {
    ProcessSpec spec;
    DeclickParameters p;
    // Per channel: the last 2*context+1 samples as a ring, and the same values sorted.
    std::vector<double> ring, sorted;
    std::size_t context = 0, head = 0;
    std::uint64_t repaired = 0;
};
template <Sample T> Declicker<T>::Declicker() = default;
template <Sample T> Declicker<T>::~Declicker() = default;
template <Sample T> Declicker<T>::Declicker(Declicker&&) noexcept = default;
template <Sample T> Declicker<T>& Declicker<T>::operator=(Declicker&&) noexcept = default;
template <Sample T>
Status Declicker<T>::prepare(const ProcessSpec& spec, std::size_t context) noexcept {
    if (!detail::validAnalysisSpec(spec) || !context || context > 32)
        return Status::invalid_spec;
    try {
        auto s = std::make_unique<State>();
        s->spec = spec;
        s->context = context;
        s->ring.resize(spec.channels * (2 * context + 1));
        s->sorted.resize(s->ring.size());
        state_.swap(s);
        return Status::ok;
    } catch (...) {
        return Status::allocation_failed;
    }
}
template <Sample T> Status Declicker<T>::setParameters(const DeclickParameters& p) noexcept {
    if (!state_)
        return Status::not_prepared;
    if (!isFinite(p.absoluteThreshold) || p.absoluteThreshold < 0 || p.absoluteThreshold > 64 ||
        !isFinite(p.deviationRatio) || p.deviationRatio < 1 || p.deviationRatio > 100)
        return Status::invalid_argument;
    state_->p = p;
    return Status::ok;
}
template <Sample T>
Status Declicker<T>::process(AudioBlock<const T> in, AudioBlock<T> out) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    auto status = validateProcessBlocks(s.spec, in, out);
    if (status != Status::ok)
        return status;
    status = detail::validateAnalysis(s.spec, in);
    if (status != Status::ok)
        return status;
    std::array<double, 65> window{}, deviation{};
    const auto context = s.context, count = 2 * context + 1;
    auto head = s.head;
    for (std::size_t ch = 0; ch < in.channels(); ++ch) {
        const T* source = in.channel(ch).data();
        T* destination = out.channel(ch).data();
        auto* ring = s.ring.data() + ch * count;
        auto* sorted = s.sorted.data() + ch * count;
        head = s.head;
        for (std::size_t i = 0; i < in.frames(); ++i) {
            const double x = source[i], leaving = ring[head];
            ring[head] = x;
            if (++head == count)
                head = 0;
            // One value leaves the sorted window and one enters it: slide the values between.
            auto slot = std::size_t(std::lower_bound(sorted, sorted + count, leaving) - sorted);
            for (; slot + 1 < count && sorted[slot + 1] < x; ++slot)
                sorted[slot] = sorted[slot + 1];
            for (; slot > 0 && sorted[slot - 1] > x; --slot)
                sorted[slot] = sorted[slot - 1];
            sorted[slot] = x;
            const auto oldest = head + context;
            const double median = sorted[context],
                         center = ring[oldest >= count ? oldest - count : oldest];
            double value = center;
            // The threshold is at least absoluteThreshold: only a sample beyond it needs the
            // median absolute deviation.
            if (std::abs(center - median) > s.p.absoluteThreshold) {
                for (std::size_t k = 0; k < count; ++k) {
                    // window[0] is the newest sample.
                    window[k] =
                        ring[head + count - 1 - k >= count ? head - 1 - k : head + count - 1 - k];
                    deviation[k] = std::abs(window[k] - median);
                }
                std::nth_element(deviation.begin(), deviation.begin() + std::ptrdiff_t(context),
                                 deviation.begin() + std::ptrdiff_t(count));
                const double threshold =
                    s.p.absoluteThreshold + s.p.deviationRatio * deviation[context];
                if (std::abs(center - median) > threshold) {
                    std::size_t left = 0, right = 0;
                    for (std::size_t k = 1; k <= context; ++k) {
                        if (!left && std::abs(window[context + k] - median) <= threshold)
                            left = k;
                        if (!right && std::abs(window[context - k] - median) <= threshold)
                            right = k;
                    }
                    value = left && right ? (window[context + left] * double(right) +
                                             window[context - right] * double(left)) /
                                                double(left + right)
                                          : median;
                    ++s.repaired;
                }
            }
            destination[i] = T(value);
        }
    }
    s.head = head;
    return Status::ok;
}
template <Sample T> void Declicker<T>::reset() noexcept {
    if (state_) {
        std::fill(state_->ring.begin(), state_->ring.end(), 0);
        std::fill(state_->sorted.begin(), state_->sorted.end(), 0);
        state_->head = 0;
        state_->repaired = 0;
    }
}
template <Sample T> std::size_t Declicker<T>::latencyFrames() const noexcept {
    return state_ ? state_->context : 0;
}
template <Sample T> std::uint64_t Declicker<T>::repairedSamples() const noexcept {
    return state_ ? state_->repaired : 0;
}
template class SpectralDenoiser<float>;
template class SpectralDenoiser<double>;
template class Dehum<float>;
template class Dehum<double>;
template class Declicker<float>;
template class Declicker<double>;
} // namespace cydsp
