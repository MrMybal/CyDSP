#pragma once
#include "cydsp/core/AudioBlock.h"
#include "cydsp/core/ProcessorState.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
namespace cydsp {
struct AdsrParameters {
    double attackSeconds = 0.01, decaySeconds = 0.1, sustain = 0.7, releaseSeconds = 0.2;
};
class Adsr {
  public:
    [[nodiscard]] Status prepare(double sampleRate) noexcept;
    // Safe to call on every block: the running stage keeps the fraction already completed,
    // its remaining time follows the new duration and its slope aims at the new target.
    [[nodiscard]] Status setParameters(const AdsrParameters&) noexcept;
    void reset() noexcept;
    void noteOn() noexcept;
    void noteOff() noexcept;
    [[nodiscard]] double next() noexcept;
    // Block form: writes exactly the values of output.size() successive next() calls.
    void process(std::span<float> output) noexcept;
    void process(std::span<double> output) noexcept;
    [[nodiscard]] bool active() const noexcept {
        return stage_ != Stage::idle;
    }
    [[nodiscard]] double value() const noexcept {
        return value_;
    }

  private:
    enum class Stage { idle, attack, decay, sustain, release };
    void enter(Stage) noexcept;
    [[nodiscard]] double seconds(Stage) const noexcept;
    [[nodiscard]] double level(Stage) const noexcept;
    template <class T> void render(std::span<T>) noexcept;
    AdsrParameters parameters_{};
    double sampleRate_ = 0, value_ = 0, step_ = 0, target_ = 0;
    // Exact duration left minus remaining_, in (-1, 0]: repeated edits do not drift.
    double fraction_ = 0;
    std::uint64_t remaining_ = 0;
    Stage stage_ = Stage::idle;
};
// Envelope whose stages approach a target exponentially, as a capacitor charges:
//     level = target + (level - target) * kept^fraction
// where kept is the share of the gap left after one step. Adsr has straight segments of a set
// duration; here a stage ends on a level, and parameters may change at any step without a jump.
struct ExponentialAdsrParameters {
    // Time constants in seconds: the gap to the target is divided by e in that time. The attack
    // goes from 0 to 1 in ln(attackTarget / (attackTarget - 1)) time constants. With 0, the
    // stage reaches its target in one step.
    double attackTimeConstant = 0.007, decayTimeConstant = 0.02, sustain = 0.7,
           releaseTimeConstant = 0.04;
    // The attack aims here and ends at 1. A target near 1 bends it more. Within [1.001, 1000].
    double attackTarget = 1.3;
    // The decay becomes the sustain below this distance (same curve on both sides); the release
    // ends in silence below the floor. Both within [1e-12, 0.1].
    double decayTolerance = 1e-4, releaseFloor = 1e-5;
};
// The parameters turned into factors for one step: shared by every voice that uses them.
class PreparedExponentialAdsr {
  public:
    // stepFrames: distance between two control points; 1 for an envelope per sample.
    [[nodiscard]] Status prepare(double sampleRate, std::size_t stepFrames = 1) noexcept;
    // Between two steps, without allocation. Refused values leave the previous ones in place.
    [[nodiscard]] Status setParameters(const ExponentialAdsrParameters&) noexcept;
    [[nodiscard]] const ExponentialAdsrParameters& parameters() const noexcept {
        return parameters_;
    }
    [[nodiscard]] std::size_t stepFrames() const noexcept {
        return stepFrames_;
    }

  private:
    friend class ExponentialAdsr;
    ExponentialAdsrParameters parameters_{};
    // By stage. Before prepare, every stage stands still.
    std::array<double, 5> kept_{1, 1, 1, 1, 1};
    // The sustain level, at least 1e-30 (-600 dB): a note held at zero settles there instead of
    // crawling through subnormal values, at no cost per step.
    double sustain_ = 1e-30, sampleRate_ = 0;
    std::size_t stepFrames_ = 1;
};
enum class EnvelopeStage : std::uint32_t { idle, attack, decay, sustain, release };
// Neither the sample rate nor the position inside a step is here: the first is in the prepared
// parameters, the second belongs to the caller that cuts the steps.
struct ExponentialAdsrState {
    StateFormat format;
    EnvelopeStage stage = EnvelopeStage::idle;
    double level = 0;
};
// Memory of one voice. The level stays in [0, 1].
class ExponentialAdsr {
  public:
    static constexpr StateFormat stateFormat{StateKind::exponentialAdsr, StatePrecision::float64,
                                             1};
    // Starts or restarts the attack from the current level.
    void noteOn() noexcept {
        stage_ = EnvelopeStage::attack;
    }
    // Releases from the current level, whatever the stage.
    void noteOff() noexcept {
        if (stage_ != EnvelopeStage::idle)
            stage_ = EnvelopeStage::release;
    }
    void reset() noexcept {
        *this = {};
    }
    // Advances by one step and returns the new level. A stage ends with the step that reaches
    // its threshold: the rest of that step is not given to the next stage.
    [[nodiscard]] CYDSP_ALWAYS_INLINE double
    next(const PreparedExponentialAdsr& prepared) noexcept {
        return advance(prepared, prepared.kept_[std::size_t(stage_)]);
    }
    // Part of a step, when a block ends or an event falls between two control points. While the
    // stage stays the same, the parts of a step add up to that step. 0 or less, or NaN, does
    // nothing; above 1 counts as 1. Costs one std::pow.
    [[nodiscard]] double next(const PreparedExponentialAdsr&, double fraction) noexcept;
    [[nodiscard]] double value() const noexcept {
        return level_;
    }
    [[nodiscard]] EnvelopeStage stage() const noexcept {
        return stage_;
    }
    [[nodiscard]] bool active() const noexcept {
        return stage_ != EnvelopeStage::idle;
    }
    // Owner only, between steps. A refused state leaves the envelope unchanged.
    [[nodiscard]] ExponentialAdsrState saveState() const noexcept {
        return {stateFormat, stage_, level_};
    }
    [[nodiscard]] Status restoreState(const ExponentialAdsrState&) noexcept;

  private:
    CYDSP_ALWAYS_INLINE double advance(const PreparedExponentialAdsr& c, double kept) noexcept {
        const auto& p = c.parameters_;
        switch (stage_) {
        case EnvelopeStage::idle:
            break;
        case EnvelopeStage::attack:
            level_ = p.attackTarget + (level_ - p.attackTarget) * kept;
            if (level_ >= 1) {
                level_ = 1;
                stage_ = EnvelopeStage::decay;
            }
            break;
        case EnvelopeStage::decay:
        case EnvelopeStage::sustain:
            level_ = c.sustain_ + (level_ - c.sustain_) * kept;
            if (stage_ == EnvelopeStage::decay && std::abs(level_ - c.sustain_) < p.decayTolerance)
                stage_ = EnvelopeStage::sustain;
            break;
        case EnvelopeStage::release:
            level_ *= kept;
            if (level_ < p.releaseFloor) {
                level_ = 0;
                stage_ = EnvelopeStage::idle;
            }
            break;
        }
        return level_;
    }
    double level_ = 0;
    EnvelopeStage stage_ = EnvelopeStage::idle;
};
// Complete here: the primitives of a voice need the installed headers only, not the library.
inline Status PreparedExponentialAdsr::prepare(double sampleRate, std::size_t stepFrames) noexcept {
    if (!isFinite(sampleRate) || sampleRate <= 0 || sampleRate > 1e9 || !stepFrames)
        return Status::invalid_spec;
    sampleRate_ = sampleRate;
    stepFrames_ = stepFrames;
    // The current parameters were already accepted.
    return setParameters(parameters_);
}
inline Status PreparedExponentialAdsr::setParameters(const ExponentialAdsrParameters& p) noexcept {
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
inline double ExponentialAdsr::next(const PreparedExponentialAdsr& prepared,
                                    double fraction) noexcept {
    if (fraction >= 1)
        return next(prepared);
    if (!(fraction > 0))
        return level_;
    return advance(prepared, std::pow(prepared.kept_[std::size_t(stage_)], fraction));
}
inline Status ExponentialAdsr::restoreState(const ExponentialAdsrState& state) noexcept {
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
enum class Waveform { sine, triangle, saw, square, whiteNoise };
template <Sample T> class Oscillator {
  public:
    [[nodiscard]] Status prepare(const ProcessSpec&) noexcept;
    [[nodiscard]] Status setFrequency(double hz) noexcept;
    void setWaveform(Waveform value) noexcept {
        waveform_ = value;
    }
    void reset(double phase = 0) noexcept;
    [[nodiscard]] T next() noexcept;
    [[nodiscard]] Status process(AudioBlock<T> output, bool add = false) noexcept;

  private:
    ProcessSpec spec_{};
    Waveform waveform_ = Waveform::sine;
    double phase_ = 0, increment_ = 0;
    std::uint64_t random_ = 1;
    bool prepared_ = false;
};
extern template class Oscillator<float>;
extern template class Oscillator<double>;
} // namespace cydsp
