#pragma once
// Reference voice built from the sample-level primitives: phase-driven saw, exponential
// envelope, biquad, gain. It is a source example shared by the regression suite and the
// measurements, not a part of the library. The caller owns events, voice allocation and mixing.
#include <algorithm>
#include <cydsp/control/Parameters.h>
#include <cydsp/processors/Biquad.h>
#include <cydsp/processors/Generators.h>
#include <cydsp/processors/PhaseWaveforms.h>
#include <span>
namespace cydsp::examples {
// Event identifiers. gate: above 0 starts or retriggers the note, 0 releases it.
enum class VoiceParameter : std::uint32_t { gate, frequency };
// Prepared outside the callback, then read by every voice.
template <Sample T> struct VoicePatch {
    double sampleRate = 0, gain = 0.25;
    // Frames per envelope step. 1 evaluates it at every sample; above, the level follows a
    // line between control points and a step may be cut by an event or by the end of a block.
    std::size_t controlFrames = 1;
    PreparedExponentialAdsr envelope;
    PreparedBiquad<T> filter;
    [[nodiscard]] Status prepare(double rate, const ExponentialAdsrParameters& shape,
                                 const BiquadCoefficients& coefficients,
                                 std::size_t framesPerControl = 1) noexcept {
        VoicePatch next;
        next.gain = gain;
        auto status = next.envelope.prepare(rate, framesPerControl);
        if (status == Status::ok)
            status = next.envelope.setParameters(shape);
        if (status == Status::ok)
            status = next.filter.setCoefficients(coefficients);
        if (status != Status::ok)
            return status;
        next.sampleRate = rate;
        next.controlFrames = framesPerControl;
        *this = next;
        return Status::ok;
    }
};
// Everything a compatible voice needs to continue the note.
struct VoiceState {
    BiquadState filter;
    ExponentialAdsrState envelope;
    double phase = 0, increment = 0;
    std::size_t elapsed = 0;
};
template <Sample T> class ReferenceVoice {
  public:
    [[nodiscard]] bool active() const noexcept {
        return envelope_.active();
    }
    void reset() noexcept {
        *this = {};
    }
    // Adds the voice to output. Events are sorted by offset and fall inside the block; an
    // invalid list is refused before the first sample.
    [[nodiscard]] Status render(const VoicePatch<T>& patch, std::span<const ParameterEvent> events,
                                std::span<T> output) noexcept {
        std::size_t previous = 0;
        for (const auto& event : events) {
            const bool known = event.id == std::uint32_t(VoiceParameter::gate) ||
                               (event.id == std::uint32_t(VoiceParameter::frequency) &&
                                isPhaseIncrement(event.value / patch.sampleRate));
            if (!known || !isFinite(event.value) || event.rampFrames ||
                event.frameOffset < previous || event.frameOffset >= output.size())
                return Status::invalid_argument;
            previous = event.frameOffset;
        }
        std::size_t frame = 0;
        for (const auto& event : events) {
            advance(patch, output.subspan(frame, event.frameOffset - frame));
            frame = event.frameOffset;
            apply(patch, event);
        }
        advance(patch, output.subspan(frame));
        return Status::ok;
    }
    [[nodiscard]] VoiceState saveState() const noexcept {
        return {filter_.saveState(), envelope_.saveState(), phase_, increment_, elapsed_};
    }
    [[nodiscard]] Status restoreState(const VoicePatch<T>& patch,
                                      const VoiceState& state) noexcept {
        ReferenceVoice next;
        auto status = next.filter_.restoreState(state.filter);
        if (status == Status::ok)
            status = next.envelope_.restoreState(state.envelope);
        if (status != Status::ok)
            return status;
        if (!(state.phase >= 0 && state.phase < 1) || !isPhaseIncrement(state.increment) ||
            state.elapsed >= patch.controlFrames)
            return Status::invalid_argument;
        next.phase_ = state.phase;
        next.increment_ = state.increment;
        next.elapsed_ = state.elapsed;
        *this = next;
        return Status::ok;
    }

  private:
    void apply(const VoicePatch<T>& patch, const ParameterEvent& event) noexcept {
        if (event.id == std::uint32_t(VoiceParameter::frequency)) {
            increment_ = event.value / patch.sampleRate;
        } else if (event.value > 0) {
            // A retrigger keeps the phase, the filter memory and the current level.
            if (!envelope_.active()) {
                filter_.reset();
                phase_ = 0;
                elapsed_ = 0;
            }
            envelope_.noteOn();
        } else {
            envelope_.noteOff();
        }
    }
    void advance(const VoicePatch<T>& patch, std::span<T> output) noexcept {
        // Local copies stay in registers: the output could otherwise alias the voice.
        const auto coefficients = patch.filter;
        const auto shape = patch.envelope;
        const double gain = patch.gain, increment = increment_;
        auto filter = filter_;
        auto envelope = envelope_;
        double phase = phase_;
        const auto sample = [&](double level) noexcept {
            const auto wave = static_cast<T>(wrappedSaw(phase, increment));
            phase += increment;
            if (phase >= 1)
                phase -= 1;
            return static_cast<T>(gain * level * filter.next(coefficients, wave));
        };
        // The voice stops where its release ends: on that frame when the envelope runs at every
        // sample, at the end of the current step otherwise.
        if (patch.controlFrames == 1) {
            for (auto& value : output) {
                if (!envelope.active())
                    break;
                value += sample(envelope.next(shape));
            }
        } else {
            std::size_t frame = 0;
            while (frame < output.size() && envelope.active()) {
                const auto count = std::min(patch.controlFrames - elapsed_, output.size() - frame);
                const double from = envelope.value(),
                             to =
                                 envelope.next(shape, static_cast<double>(count) /
                                                          static_cast<double>(patch.controlFrames)),
                             slope = (to - from) / static_cast<double>(count);
                for (std::size_t i = 0; i < count; ++i)
                    output[frame + i] += sample(from + slope * static_cast<double>(i + 1));
                frame += count;
                elapsed_ = (elapsed_ + count) % patch.controlFrames;
            }
        }
        filter_ = filter;
        envelope_ = envelope;
        phase_ = phase;
    }
    BiquadCell<T> filter_;
    ExponentialAdsr envelope_;
    double phase_ = 0, increment_ = 0;
    std::size_t elapsed_ = 0;
};
} // namespace cydsp::examples
