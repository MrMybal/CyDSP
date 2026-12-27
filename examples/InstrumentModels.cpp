// Compile-only examples; the application reads the files, makes the models and owns the threads.
#include <algorithm>
#include <array>
#include <cydsp/CyDSP.h>
#include <memory>
#include <span>
namespace cydsp::examples {
// An instrument that plays one sound model on several notes. Every call belongs to the audio
// thread, except prepare().
class ModelInstrument {
  public:
    static constexpr std::size_t polyphony = 16;
    Status prepare(double sampleRate, std::size_t maximumFrames,
                   std::shared_ptr<const SoundModel> model) noexcept {
        if (!model)
            return Status::invalid_argument;
        ModelInstrument next;
        for (std::size_t i = 0; i < polyphony; ++i) {
            SoundModelVoiceConfig config;
            // No more than the model has; other noises for every voice.
            config.maximumPartials = std::clamp<std::size_t>(model->partials(), 1, 1024);
            config.seed = std::uint32_t(i);
            if (const auto status = next.voices_[i].voice.prepare(sampleRate, config);
                status != Status::ok)
                return status;
        }
        if (const auto status = next.one_.resize(2, maximumFrames); status != Status::ok)
            return status;
        next.model_ = std::move(model);
        *this = std::move(next);
        return Status::ok;
    }
    Status noteOn(int note, double velocity) noexcept {
        if (!model_)
            return Status::not_prepared;
        // A free voice, or else the oldest one.
        auto* chosen = &voices_.front();
        for (auto& voice : voices_) {
            if (!voice.voice.active()) {
                chosen = &voice;
                break;
            }
            if (voice.started < chosen->started)
                chosen = &voice;
        }
        chosen->note = note;
        chosen->started = ++count_;
        return chosen->voice.start(*model_, settings_, note, velocity);
    }
    void noteOff(int note) noexcept {
        for (auto& voice : voices_)
            if (voice.note == note) {
                voice.voice.release();
                voice.note = -1;
            }
    }
    Status setSettings(const SoundModelSettings& settings) noexcept {
        for (auto& voice : voices_)
            if (voice.voice.active())
                if (const auto status = voice.voice.setSettings(settings); status != Status::ok)
                    return status;
        settings_ = settings;
        return Status::ok;
    }
    // A machine under load: fewer partials, from the highest ones.
    void setPartialLimit(std::size_t partials) noexcept {
        for (auto& voice : voices_)
            voice.voice.setPartialLimit(partials);
    }
    // Adds to a stereo block.
    Status process(AudioBlock<float> stereo) noexcept {
        if (!model_)
            return Status::not_prepared;
        const auto one = one_.block(stereo.frames());
        if (!one.isValid())
            return Status::block_too_large;
        if (stereo.channels() != 2)
            return Status::channel_mismatch;
        for (auto& voice : voices_) {
            if (!voice.voice.active())
                continue;
            if (const auto status = voice.voice.render(one); status != Status::ok)
                return status;
            for (std::size_t ch = 0; ch < 2; ++ch)
                for (std::size_t i = 0; i < one.frames(); ++i)
                    stereo.channel(ch)[i] += one.channel(ch)[i];
        }
        return Status::ok;
    }

  private:
    struct Voice {
        SoundModelVoice voice;
        int note = -1;
        std::uint64_t started = 0;
    };
    std::shared_ptr<const SoundModel> model_; // Outlives the notes.
    std::array<Voice, polyphony> voices_;
    AudioBuffer<float> one_;
    SoundModelSettings settings_;
    std::uint64_t count_ = 0;
};
// A trained effect: one sample out of the last ones in and of two knobs. The network was trained
// with its inputs in that order.
class NetworkEffect {
  public:
    static constexpr std::size_t taps = 30, inputs = taps + 2;
    Status prepare(std::span<const std::byte> file, std::size_t maximumFrames) noexcept {
        std::shared_ptr<const DenseNetwork> network;
        if (const auto status = DenseNetwork::load(file, network); status != Status::ok)
            return status;
        if (network->info().inputs != inputs || network->info().outputs != 1)
            return Status::channel_mismatch;
        NetworkEffect next;
        if (const auto status = next.runner_.prepare(std::move(network)); status != Status::ok)
            return status;
        if (const auto status = next.past_.resize(1, taps - 1 + maximumFrames);
            status != Status::ok)
            return status;
        if (const auto status = next.knobs_.resize(2, maximumFrames); status != Status::ok)
            return status;
        *this = std::move(next);
        return Status::ok;
    }
    // Multiplications for each sample: what to show before this effect is used on many tracks.
    [[nodiscard]] std::size_t cost() const noexcept {
        return runner_.info().multiplications;
    }
    Status process(std::span<const float> in, std::span<float> out,
                   std::array<float, 2> knobs) noexcept {
        if (!past_.block().isValid())
            return Status::not_prepared;
        const auto frames = in.size();
        const auto past = past_.block().channel(0);
        if (!frames || out.size() != frames)
            return Status::invalid_argument;
        if (frames > past.size() - (taps - 1))
            return Status::block_too_large;
        std::copy(in.begin(), in.end(), past.begin() + std::ptrdiff_t(taps - 1));
        // Every tap is a channel, a frame further into the same samples. No copy.
        std::array<const float*, inputs> channels;
        for (std::size_t tap = 0; tap < taps; ++tap)
            channels[tap] = past.data() + tap;
        for (std::size_t knob = 0; knob < 2; ++knob) {
            std::fill_n(knobs_.block().channel(knob).begin(), frames, knobs[knob]);
            channels[taps + knob] = knobs_.block().channel(knob).data();
        }
        float* result = out.data();
        const auto status =
            runner_.process(AudioBlock<const float>(channels.data(), inputs, frames),
                            AudioBlock<float>(&result, 1, frames));
        std::copy_n(past.begin() + std::ptrdiff_t(frames), taps - 1, past.begin());
        return status;
    }

  private:
    DenseNetworkRunner runner_;
    AudioBuffer<float> past_, knobs_;
};
} // namespace cydsp::examples
