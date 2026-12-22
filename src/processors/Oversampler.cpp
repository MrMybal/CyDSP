#include "cydsp/processors/Oversampler.h"
#include "cydsp/core/AudioBuffer.h"
#include "cydsp/processors/BiquadCascade.h"
#include "cydsp/processors/FilterDesign.h"
#include "cydsp/processors/TptFilter.h"
#include "detail/VectorTable.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
namespace cydsp {
namespace {
// The same FIR for both directions, evaluated only where it matters: interpolation skips the
// inserted zeros by splitting the filter into `factor` phases, and decimation computes only
// the frames it keeps. Results do not depend on how a stream is cut into blocks.
template <Sample T> class PolyphaseFir {
  public:
    Status prepare(std::span<const T> taps, std::size_t factor, std::size_t frames,
                   std::size_t channels, CpuBackend backend) {
        const auto status = VectorOps::create(backend, ops_);
        if (status != Status::ok)
            return status;
        factor_ = factor;
        rows_ = (taps.size() + factor - 1) / factor;
        columns_ = taps.size();
        upLine_ = rows_ - 1 + frames;
        downLine_ = columns_ - 1 + frames * factor;
        // Coefficients are stored in reverse order, for windows running forward in time.
        taps_.assign(taps.rbegin(), taps.rend());
        phases_.assign(rows_ * factor, T{});
        for (std::size_t i = 0; i < taps.size(); ++i)
            phases_[i % factor * rows_ + rows_ - 1 - i / factor] = taps[i] * static_cast<T>(factor);
        // A half-band filter has one phase that only delays the signal.
        delays_.assign(factor, rows_);
        for (std::size_t p = 0; p < factor; ++p) {
            const auto row = std::span<const T>(phases_).subspan(p * rows_, rows_);
            const auto one = std::find(row.begin(), row.end(), T{1});
            if (one != row.end() &&
                std::count(row.begin(), row.end(), T{}) == std::ptrdiff_t(rows_ - 1))
                delays_[p] = std::size_t(one - row.begin());
        }
        up_.resize(upLine_ * channels);
        down_.resize(downLine_ * channels);
        return Status::ok;
    }
    void interpolate(AudioBlock<const T> in, AudioBlock<T> out) noexcept {
        const auto& kernels = detail::VectorAccess::kernels<T>(ops_);
        const auto frames = in.frames();
        for (std::size_t ch = 0; ch < in.channels(); ++ch) {
            auto* window = up_.data() + ch * upLine_;
            auto* result = out.channel(ch).data();
            kernels.copy(in.channel(ch).data(), window + rows_ - 1, frames);
            for (std::size_t p = 0; p < factor_; ++p)
                if (delays_[p] < rows_)
                    for (std::size_t i = 0; i < frames; ++i)
                        result[i * factor_ + p] = window[i + delays_[p]];
                else
                    for (std::size_t i = 0; i < frames; ++i)
                        result[i * factor_ + p] =
                            kernels.dot(window + i, phases_.data() + p * rows_, rows_);
            std::copy(window + frames, window + frames + rows_ - 1, window);
        }
    }
    void decimate(AudioBlock<const T> in, AudioBlock<T> out) noexcept {
        const auto& kernels = detail::VectorAccess::kernels<T>(ops_);
        const auto frames = in.frames();
        for (std::size_t ch = 0; ch < in.channels(); ++ch) {
            auto* window = down_.data() + ch * downLine_;
            auto* result = out.channel(ch).data();
            kernels.copy(in.channel(ch).data(), window + columns_ - 1, frames);
            for (std::size_t i = 0; i < out.frames(); ++i)
                result[i] = kernels.dot(window + i * factor_, taps_.data(), columns_);
            std::copy(window + frames, window + frames + columns_ - 1, window);
        }
    }
    void reset() noexcept {
        std::fill(up_.begin(), up_.end(), T{});
        std::fill(down_.begin(), down_.end(), T{});
    }

  private:
    VectorOps ops_;
    std::size_t factor_ = 1, rows_ = 1, columns_ = 1, upLine_ = 0, downLine_ = 0;
    std::vector<T> taps_, phases_, up_, down_;
    std::vector<std::size_t> delays_;
};
} // namespace
template <Sample T> struct Oversampler<T>::State {
    ProcessSpec spec;
    unsigned factor = 1;
    OversamplingMode mode = OversamplingMode::fir;
    struct Stage {
        PolyphaseFir<T> fir;
        BiquadCascade<T> iirUp, iirDown;
        AudioBuffer<T> high, zero, filtered; // The last two serve the IIR mode only.
    };
    std::vector<Stage> stages;
    double dcLatency = 0;
    PolyphaseFir<T> fir;
    AudioBuffer<T> high;
    std::size_t pending = 0;
    bool armed = false;
};
template <Sample T> Oversampler<T>::Oversampler() = default;
template <Sample T> Oversampler<T>::~Oversampler() = default;
template <Sample T> Oversampler<T>::Oversampler(Oversampler&&) noexcept = default;
template <Sample T> Oversampler<T>& Oversampler<T>::operator=(Oversampler&&) noexcept = default;
template <Sample T>
Status Oversampler<T>::prepare(const ProcessSpec& spec, unsigned factor,
                               CpuBackend backend) noexcept {
    return prepare(spec, factor, OversamplingMode::fir, backend);
}
template <Sample T>
Status Oversampler<T>::prepare(const ProcessSpec& spec, unsigned factor, OversamplingMode mode,
                               CpuBackend backend) noexcept {
    if (!spec.isValid())
        return Status::invalid_spec;
    if (static_cast<unsigned>(mode) > static_cast<unsigned>(OversamplingMode::iir))
        return Status::invalid_argument;
    if ((factor != 1 && factor != 2 && factor != 4 && factor != 8 && factor != 16) ||
        spec.maxBlockFrames > std::numeric_limits<std::size_t>::max() / factor ||
        !isFinite(spec.sampleRate * factor))
        return Status::invalid_argument;
    try {
        auto next = std::make_unique<State>();
        next->spec = spec;
        next->factor = factor;
        next->mode = mode;
        if (mode != OversamplingMode::fir && factor > 1) {
            VectorOps checked;
            auto result = VectorOps::create(backend, checked);
            if (result != Status::ok)
                return result;
            unsigned level = 0;
            for (unsigned value = factor; value > 1; value /= 2)
                ++level;
            next->stages.resize(level);
            double multiplier = 2;
            for (auto& stage : next->stages) {
                ProcessSpec stageSpec{spec.sampleRate * multiplier,
                                      spec.maxBlockFrames * std::size_t(multiplier), spec.channels};
                for (auto* buffer : {&stage.high, &stage.zero, &stage.filtered}) {
                    if (buffer != &stage.high && mode == OversamplingMode::halfBandFir)
                        continue;
                    result = buffer->resize(stageSpec.channels, stageSpec.maxBlockFrames);
                    if (result != Status::ok)
                        return result;
                }
                if (mode == OversamplingMode::halfBandFir) {
                    std::array<double, 65> designed{};
                    result = designWindowedFir(designed, .25, false, 100);
                    if (result != Status::ok)
                        return result;
                    std::array<T, 65> taps{};
                    double oddSum = 0;
                    for (std::size_t i = 1; i < 65; i += 2)
                        oddSum += designed[i];
                    for (std::size_t i = 1; i < 65; i += 2)
                        taps[i] = static_cast<T>(designed[i] * .5 / oddSum);
                    taps[32] = T{.5};
                    result = stage.fir.prepare(taps, 2, stageSpec.maxBlockFrames / 2, spec.channels,
                                               backend);
                    if (result != Status::ok)
                        return result;
                    next->dcLatency += 64 / multiplier;
                } else {
                    IirDesign design;
                    design.family = IirFamily::elliptic;
                    design.order = 8;
                    design.sampleRate = stageSpec.sampleRate;
                    design.cutoff = stageSpec.sampleRate * .24;
                    design.rippleDb = .05;
                    design.ellipticRolloff = 0;
                    std::array<BiquadCoefficients, 8> c{};
                    std::size_t n = 0;
                    result = designIir(design, c, n);
                    if (result != Status::ok)
                        return result;
                    double response = 1;
                    for (std::size_t i = 0; i < n; ++i)
                        response *= (c[i].b0 + c[i].b1 + c[i].b2) / (1 + c[i].a1 + c[i].a2);
                    c[0].b0 /= response;
                    c[0].b1 /= response;
                    c[0].b2 /= response;
                    for (std::size_t i = 0; i < n; ++i)
                        next->dcLatency +=
                            2 *
                            ((c[i].b1 + 2 * c[i].b2) / (c[i].b0 + c[i].b1 + c[i].b2) -
                             (c[i].a1 + 2 * c[i].a2) / (1 + c[i].a1 + c[i].a2)) /
                            multiplier;
                    result = stage.iirUp.prepare(stageSpec, std::span(c).first(n));
                    if (result != Status::ok)
                        return result;
                    result = stage.iirDown.prepare(stageSpec, std::span(c).first(n));
                    if (result != Status::ok)
                        return result;
                }
                multiplier *= 2;
            }
            state_.swap(next);
            return Status::ok;
        }
        next->dcLatency = factor > 1 ? 32 : 0;
        auto status = next->high.resize(spec.channels, spec.maxBlockFrames * factor);
        if (status != Status::ok)
            return status;
        std::vector<double> designed(factor == 1 ? 1 : 32 * factor + 1, 1);
        if (factor > 1) {
            status = designWindowedFir(designed, 0.46 / factor, false, 100);
            if (status != Status::ok)
                return status;
        }
        std::vector<T> taps(designed.size());
        std::transform(designed.begin(), designed.end(), taps.begin(),
                       [](double v) { return static_cast<T>(v); });
        status = next->fir.prepare(taps, factor, spec.maxBlockFrames, spec.channels, backend);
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
template <Sample T>
Status Oversampler<T>::processUp(AudioBlock<const T> in, AudioBlock<T>& result) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    if (s.armed)
        return Status::transition_in_progress;
    if (!in.isValid())
        return Status::invalid_argument;
    if (in.channels() != s.spec.channels)
        return Status::channel_mismatch;
    if (in.frames() > s.spec.maxBlockFrames)
        return Status::block_too_large;
    if (!s.stages.empty()) {
        AudioBlock<const T> input = in;
        for (auto& stage : s.stages) {
            const auto size = input.frames() * 2;
            auto high = stage.high.block(size);
            if (s.mode == OversamplingMode::halfBandFir) {
                stage.fir.interpolate(input, high);
                input = high;
                continue;
            }
            auto zero = stage.zero.block(size);
            for (std::size_t ch = 0; ch < in.channels(); ++ch) {
                std::fill(zero.channel(ch).begin(), zero.channel(ch).end(), T{});
                for (std::size_t i = 0; i < input.frames(); ++i)
                    zero.channel(ch)[i * 2] = input.channel(ch)[i] * T{2};
            }
            const auto r = stage.iirUp.process(zero, high);
            if (r != Status::ok)
                return r;
            input = high;
        }
        s.armed = true;
        s.pending = in.frames();
        result = s.stages.back().high.block(in.frames() * s.factor);
        return Status::ok;
    }
    result = s.high.block(in.frames() * s.factor);
    s.fir.interpolate(in, result);
    s.armed = true;
    s.pending = in.frames();
    return Status::ok;
}
template <Sample T> Status Oversampler<T>::processDown(AudioBlock<T> out) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    if (!s.armed)
        return Status::not_prepared;
    if (out.frames() != s.pending)
        return Status::invalid_argument;
    auto status = validateProcessBlocks<T>(s.spec, out, out);
    if (status != Status::ok)
        return status;
    if (!s.stages.empty()) {
        std::size_t frames = s.pending * s.factor;
        for (std::size_t index = s.stages.size(); index-- > 0;) {
            auto& stage = s.stages[index];
            auto high = stage.high.block(frames);
            auto low = index ? s.stages[index - 1].high.block(frames / 2) : out;
            if (s.mode == OversamplingMode::halfBandFir) {
                stage.fir.decimate(high, low);
                frames /= 2;
                continue;
            }
            auto filtered = stage.filtered.block(frames);
            const auto r = stage.iirDown.process(high, filtered);
            if (r != Status::ok)
                return r;
            for (std::size_t ch = 0; ch < out.channels(); ++ch)
                for (std::size_t i = 0; i < frames / 2; ++i)
                    low.channel(ch)[i] = filtered.channel(ch)[2 * i];
            frames /= 2;
        }
        s.armed = false;
        return Status::ok;
    }
    s.fir.decimate(s.high.block(s.pending * s.factor), out);
    s.armed = false;
    return Status::ok;
}
template <Sample T> void Oversampler<T>::reset() noexcept {
    if (state_) {
        for (auto& stage : state_->stages) {
            stage.fir.reset();
            stage.iirUp.reset();
            stage.iirDown.reset();
        }
        state_->fir.reset();
        state_->armed = false;
        state_->pending = 0;
    }
}
template <Sample T> unsigned Oversampler<T>::factor() const noexcept {
    return state_ ? state_->factor : 0;
}
template <Sample T> std::size_t Oversampler<T>::latencyFrames() const noexcept {
    return state_ && linearPhase() ? static_cast<std::size_t>(std::llround(state_->dcLatency)) : 0;
}
template <Sample T> bool Oversampler<T>::linearPhase() const noexcept {
    return state_ && state_->mode != OversamplingMode::iir;
}
template <Sample T> double Oversampler<T>::latencyAtDcFrames() const noexcept {
    return state_ ? state_->dcLatency : 0;
}
template class Oversampler<float>;
template class Oversampler<double>;
} // namespace cydsp
