#include "cydsp/processors/Generators.h"
#include "detail/OscillatorMath.h"
#include <algorithm>
#include <cmath>
#include <numbers>
namespace cydsp {
Status Adsr::prepare(double rate) noexcept {
    if (!isFinite(rate) || rate <= 0 || rate > 1e9)
        return Status::invalid_spec;
    sampleRate_ = rate;
    reset();
    return Status::ok;
}
Status Adsr::setParameters(const AdsrParameters& p) noexcept {
    if (!isFinite(p.attackSeconds) || !isFinite(p.decaySeconds) || !isFinite(p.sustain) ||
        !isFinite(p.releaseSeconds) || p.attackSeconds < 0 || p.decaySeconds < 0 ||
        p.releaseSeconds < 0 || p.sustain < 0 || p.sustain > 1 || p.attackSeconds > 86400 ||
        p.decaySeconds > 86400 || p.releaseSeconds > 86400)
        return Status::invalid_argument;
    const double before = seconds(stage_);
    parameters_ = p;
    if (stage_ == Stage::idle)
        return Status::ok;
    if (stage_ == Stage::sustain) {
        value_ = target_ = p.sustain;
        return Status::ok;
    }
    const double duration = seconds(stage_), target = level(stage_);
    if (duration == before && target == target_)
        return Status::ok;
    if (duration == 0) {
        enter(stage_);
        return Status::ok;
    }
    // A timed stage has remaining_ >= 1, hence before > 0.
    const double full = duration * sampleRate_;
    double left = (static_cast<double>(remaining_) + fraction_) * (duration / before);
    if (!(left <= full)) // Also covers an overflowing ratio from a near-zero duration.
        left = full;
    remaining_ = std::max<std::uint64_t>(1, static_cast<std::uint64_t>(std::ceil(left)));
    fraction_ = left - static_cast<double>(remaining_);
    target_ = target;
    step_ = (target_ - value_) / static_cast<double>(remaining_);
    return Status::ok;
}
double Adsr::seconds(Stage stage) const noexcept {
    return stage == Stage::attack    ? parameters_.attackSeconds
           : stage == Stage::decay   ? parameters_.decaySeconds
           : stage == Stage::release ? parameters_.releaseSeconds
                                     : 0;
}
double Adsr::level(Stage stage) const noexcept {
    return stage == Stage::attack                             ? 1
           : stage == Stage::decay || stage == Stage::sustain ? parameters_.sustain
                                                              : 0;
}
void Adsr::reset() noexcept {
    value_ = step_ = target_ = fraction_ = 0;
    remaining_ = 0;
    stage_ = Stage::idle;
}
void Adsr::enter(Stage stage) noexcept {
    stage_ = stage;
    if (stage == Stage::idle) {
        reset();
        return;
    }
    if (stage == Stage::sustain) {
        value_ = target_ = parameters_.sustain;
        remaining_ = 0;
        return;
    }
    target_ = level(stage);
    const double exact = seconds(stage) * sampleRate_;
    remaining_ = static_cast<std::uint64_t>(std::ceil(exact));
    fraction_ = exact - static_cast<double>(remaining_);
    step_ = remaining_ ? (target_ - value_) / static_cast<double>(remaining_) : 0;
    if (!remaining_) {
        value_ = target_;
        enter(stage == Stage::attack  ? Stage::decay
              : stage == Stage::decay ? Stage::sustain
                                      : Stage::idle);
    }
}
void Adsr::noteOn() noexcept {
    if (sampleRate_ > 0)
        enter(Stage::attack);
}
void Adsr::noteOff() noexcept {
    if (stage_ != Stage::idle)
        enter(Stage::release);
}
double Adsr::next() noexcept {
    if (remaining_) {
        value_ += step_;
        if (!--remaining_) {
            value_ = target_;
            const auto following = stage_ == Stage::attack  ? Stage::decay
                                   : stage_ == Stage::decay ? Stage::sustain
                                                            : Stage::idle;
            // Preserve the endpoint of this frame before advancing the state.
            const double result = value_;
            enter(following);
            return result;
        }
    }
    return value_;
}
template <class T> void Adsr::render(std::span<T> output) noexcept {
    std::size_t done = 0;
    while (done < output.size()) {
        if (!remaining_) {
            // Sustain and idle hold one value until the next note command.
            std::fill(output.begin() + static_cast<std::ptrdiff_t>(done), output.end(),
                      static_cast<T>(value_));
            return;
        }
        const auto count = static_cast<std::size_t>(
            std::min<std::uint64_t>(remaining_, output.size() - done));
        // Same running sum as next(), so both forms return identical values.
        double value = value_;
        const double step = step_;
        for (std::size_t i = 0; i < count; ++i) {
            value += step;
            output[done + i] = static_cast<T>(value);
        }
        value_ = value;
        done += count;
        remaining_ -= count;
        if (!remaining_) {
            value_ = target_;
            output[done - 1] = static_cast<T>(value_);
            enter(stage_ == Stage::attack  ? Stage::decay
                  : stage_ == Stage::decay ? Stage::sustain
                                           : Stage::idle);
        }
    }
}
void Adsr::process(std::span<float> output) noexcept {
    render(output);
}
void Adsr::process(std::span<double> output) noexcept {
    render(output);
}

Status PreparedExponentialAdsr::prepare(double sampleRate, std::size_t stepFrames) noexcept {
    if (!isFinite(sampleRate) || sampleRate <= 0 || sampleRate > 1e9 || !stepFrames)
        return Status::invalid_spec;
    sampleRate_ = sampleRate;
    stepFrames_ = stepFrames;
    // The current parameters were already accepted.
    return setParameters(parameters_);
}
Status PreparedExponentialAdsr::setParameters(const ExponentialAdsrParameters& p) noexcept {
    const auto within = [](double value, double minimum, double maximum) {
        return value >= minimum && value <= maximum;
    };
    if (sampleRate_ == 0)
        return Status::not_prepared;
    if (!within(p.attackTimeConstant, 0, 86400) || !within(p.decayTimeConstant, 0, 86400) ||
        !within(p.releaseTimeConstant, 0, 86400) || !within(p.sustain, 0, 1) ||
        !within(p.attackTarget, 1.001, 1000) || !within(p.decayTolerance, 1e-12, 0.1) ||
        !within(p.releaseFloor, 1e-12, 0.1))
        return Status::invalid_argument;
    const auto kept = [this](double timeConstant) {
        return timeConstant > 0
                   ? std::exp(-static_cast<double>(stepFrames_) / (timeConstant * sampleRate_))
                   : 0;
    };
    parameters_ = p;
    sustain_ = std::max(p.sustain, 1e-30);
    const double decay = kept(p.decayTimeConstant);
    kept_ = {1, kept(p.attackTimeConstant), decay, decay, kept(p.releaseTimeConstant)};
    return Status::ok;
}
double ExponentialAdsr::next(const PreparedExponentialAdsr& prepared, double fraction) noexcept {
    if (fraction >= 1)
        return next(prepared);
    if (!(fraction > 0))
        return level_;
    return advance(prepared, std::pow(prepared.kept_[std::size_t(stage_)], fraction));
}
Status ExponentialAdsr::restoreState(const ExponentialAdsrState& state) noexcept {
    const auto status = checkStateFormat(state.format, stateFormat);
    if (status != Status::ok)
        return status;
    if (state.stage > EnvelopeStage::release || !(state.level >= 0 && state.level <= 1) ||
        (state.stage == EnvelopeStage::idle && state.level != 0))
        return Status::invalid_argument;
    stage_ = state.stage;
    level_ = state.level;
    return Status::ok;
}

template <Sample T> Status Oscillator<T>::prepare(const ProcessSpec& spec) noexcept {
    if (!spec.isValid())
        return Status::invalid_spec;
    spec_ = spec;
    prepared_ = true;
    increment_ = std::min(440.0 / spec.sampleRate, 0.125);
    reset();
    return Status::ok;
}
template <Sample T> Status Oscillator<T>::setFrequency(double hz) noexcept {
    if (!prepared_)
        return Status::not_prepared;
    if (!isFinite(hz) || hz < 0 || hz > spec_.sampleRate * 0.5)
        return Status::invalid_argument;
    increment_ = hz / spec_.sampleRate;
    return Status::ok;
}
template <Sample T> void Oscillator<T>::reset(double phase) noexcept {
    phase_ = isFinite(phase) ? phase - std::floor(phase) : 0;
    random_ = 1;
}
template <Sample T> T Oscillator<T>::next() noexcept {
    if (!prepared_)
        return T{};
    double value = 0;
    switch (waveform_) {
    case Waveform::sine:
        value = std::sin(2 * std::numbers::pi * phase_);
        break;
    case Waveform::triangle:
        value = 1 - 4 * std::abs(phase_ - 0.5);
        break;
    case Waveform::saw:
        value = 2 * phase_ - 1 - detail::polyBlep(phase_, increment_);
        break;
    case Waveform::square: {
        double p = phase_ + 0.5;
        if (p >= 1)
            p -= 1;
        value = (phase_ < 0.5 ? 1.0 : -1.0) + detail::polyBlep(phase_, increment_) -
                detail::polyBlep(p, increment_);
        break;
    }
    case Waveform::whiteNoise:
        random_ ^= random_ >> 12;
        random_ ^= random_ << 25;
        random_ ^= random_ >> 27;
        value = static_cast<double>((random_ * 2685821657736338717ULL) >> 11) * 0x1.0p-52 - 1;
        break;
    }
    phase_ += increment_;
    if (phase_ >= 1)
        phase_ -= 1;
    return static_cast<T>(value);
}
template <Sample T> Status Oscillator<T>::process(AudioBlock<T> output, bool add) noexcept {
    if (!prepared_)
        return Status::not_prepared;
    if (!output.isValid())
        return Status::invalid_argument;
    if (output.channels() != spec_.channels)
        return Status::channel_mismatch;
    if (output.frames() > spec_.maxBlockFrames)
        return Status::block_too_large;
    // Validate output aliasing before phase advancement.
    auto status = validateProcessBlocks<T>(spec_, output, output);
    if (status != Status::ok)
        return status;
    for (std::size_t frame = 0; frame < output.frames(); ++frame) {
        const T value = next();
        for (std::size_t ch = 0; ch < output.channels(); ++ch) {
            if (add)
                output.channel(ch)[frame] += value;
            else
                output.channel(ch)[frame] = value;
        }
    }
    return Status::ok;
}
template class Oscillator<float>;
template class Oscillator<double>;
} // namespace cydsp
