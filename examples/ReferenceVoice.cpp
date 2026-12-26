// Eight voices with separate memories and one shared patch. Preparation belongs to the owner,
// outside the audio callback; render may run inside it.
#include "ReferenceVoice.h"
#include <array>
namespace cydsp::examples {
class VoiceGroup {
  public:
    [[nodiscard]] Status prepare(double sampleRate) noexcept {
        BiquadCoefficients coefficients;
        const auto status = designBiquad(BiquadType::lowPass, sampleRate, 2400, 0.9, coefficients);
        return status == Status::ok ? patch_.prepare(sampleRate, {}, coefficients) : status;
    }
    // One sorted event list per voice; offsets are relative to this block.
    [[nodiscard]] Status render(std::span<const std::span<const ParameterEvent>, 8> events,
                                std::span<float> output) noexcept {
        std::fill(output.begin(), output.end(), 0.f);
        for (std::size_t voice = 0; voice < voices_.size(); ++voice) {
            const auto status = voices_[voice].render(patch_, events[voice], output);
            if (status != Status::ok)
                return status;
        }
        return Status::ok;
    }
    // Called by the owner of both groups between two blocks. On error this voice is unchanged
    // and the caller may keep the old group, crossfade, or start from silence.
    [[nodiscard]] Status continueFrom(const VoiceGroup& previous, std::size_t voice) noexcept {
        if (voice >= voices_.size())
            return Status::invalid_argument;
        return voices_[voice].restoreState(patch_, previous.voices_[voice].saveState());
    }

  private:
    VoicePatch<float> patch_;
    std::array<ReferenceVoice<float>, 8> voices_;
};
Status referenceVoiceExample() {
    VoiceGroup group, replacement;
    auto status = group.prepare(48000);
    if (status == Status::ok)
        status = replacement.prepare(48000);
    if (status != Status::ok)
        return status;
    const std::array<ParameterEvent, 4> note{{
        {std::uint32_t(VoiceParameter::frequency), 5, 220},
        {std::uint32_t(VoiceParameter::gate), 5, 1},
        {std::uint32_t(VoiceParameter::frequency), 37, 330},
        {std::uint32_t(VoiceParameter::gate), 101, 0},
    }};
    std::array<std::span<const ParameterEvent>, 8> events{};
    events[0] = note;
    std::array<float, 128> output;
    status = group.render(events, output);
    return status == Status::ok ? replacement.continueFrom(group, 0) : status;
}
} // namespace cydsp::examples
