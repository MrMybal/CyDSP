#pragma once
#include "cydsp/core/AudioBlock.h"
#include "cydsp/core/Cpu.h"
#include <cstdint>
#include <memory>
#include <span>
#include <vector>
namespace cydsp {
// A plucked string that replaces the partials of a zone: a loop one period long, with its losses.
struct SoundModelString {
    // Per period: a gain and one or two (order) first-order shelves, (1 - zero z)/(1 - pole z).
    float gain = 0.999f, pole = 0, zero = 0;
    int order = 1;
    // Stiffness: up to 4 all-pass stages, coefficient -0.95 to 0.
    float dispersion = 0;
    int stages = 0;
    // What the body takes at each period, fixed in Hz; 3 at most.
    struct Dip {
        float hz = 0, q = 1, db = 0;
    };
    std::vector<Dip> dips;
    int start = 0; // The frame the string was measured at.
    // The level of each harmonic there, without the body's, and the body's per band.
    std::vector<float> excitationDb, bodyEdges, bodyDb;
};
// A recorded note: its partials and its noise over time. What an analysis gives, as plain data.
struct SoundModelZone {
    int rootNote = 60;
    float f0 = 261.63f, velocity = 0.8f, gain = 1;
    // One row of the tables per frame, or per key frame: from 0 to frames - 1, rising, the frames
    // between them interpolated.
    float frameSeconds = 0.01f;
    int frames = 0;
    std::vector<int> keyFrames;
    // Partial k, from 1, is at k f0 sqrt(1 + inharmonicity k^2); or, when they are given, at
    // ratios[k - 1] f0, as in a bar or a bell.
    float inharmonicity = 0;
    std::vector<float> ratios;
    float onset = 0;         // Seconds to its attack. Zones played together meet there.
    SoundModelString string; // Played in place of the partials when it has an excitation.
    // rows x harmonicCount peak amplitudes of sines; in stereo, RMS of both channels.
    int harmonicCount = 0;
    std::vector<float> harmonics;
    // rows x bandCount one-sided power densities (amplitude^2 / Hz), between bandCount + 1 edges.
    int bandCount = 0;
    std::vector<float> noiseEdges, noise;
    std::vector<float> pitchCents; // Per row, from f0. Empty: none.
    // Stereo, empty when both channels are the same. Rows at stereoFrames: the gain of each
    // partial and of each band, per side. Per partial, the phase of the right side against the
    // left one; per band, how alike both noises are, 0 to 1.
    std::vector<int> stereoFrames;
    std::vector<float> partialLeft, partialRight, phaseCos, phaseSin;
    std::vector<float> noiseLeft, noiseRight, noiseCoherence;
    // The first moments of the recording, played as they are. The rest comes in under the last
    // headFade samples, its partials there at headPhase. headRight empty: the same.
    std::vector<float> headLeft, headRight, headPhase;
    float headRate = 48000;
    int headFade = 0;
    // Without a head: what the partials miss of the attack.
    std::vector<float> attack;
    float attackRate = 48000, attackGain = 1;
    // While the key is down, back and forth between these frames. -1: none.
    int loopStart = -1, loopEnd = -1;
    // Where the recorded release begins. -1: none.
    int release = -1;
};
// Zones checked once, then shared by any number of voices, on any threads.
class SoundModel {
  public:
    // invalid_argument, and `result` untouched, unless every table has the size, the order and
    // the range that playing it needs.
    [[nodiscard]] static Status create(std::vector<SoundModelZone> zones,
                                       std::shared_ptr<const SoundModel>& result) noexcept;
    [[nodiscard]] std::span<const SoundModelZone> zones() const noexcept {
        return zones_;
    }
    // The most partials that one of its zones has.
    [[nodiscard]] std::size_t partials() const noexcept {
        return partials_;
    }

  private:
    SoundModel() = default;
    std::vector<SoundModelZone> zones_;
    std::size_t partials_ = 0;
};
struct SoundModelSettings {
    float harmonics = 1, noise = 1, attack = 1; // Levels, 0 to 2.
    float brightness = 0;                       // dB per octave of partials, -24 to 24.
    float formant = 0;            // 0: the spectrum moves with the note, 1: it stays in place.
    float inharmonicity = 1;      // Of the recorded one, 0 to 4.
    float pitchCurve = 1;         // Of the recorded vibrato and drift, 0 to 2.
    float speed = 1;              // Of the frames, 0.25 to 4.
    float releaseSeconds = -1;    // Up to 10. Negative: the recorded release, else 0.3 s.
    float noisePitch = 0;         // How far the noise follows the note, 0 to 1.
    float attackPitch = 1;        // How far the attack does.
    float velocityDb = 24;        // Between the softest and the loudest, 0 to 48.
    float velocityBrightness = 3; // Between them too, dB per octave, -12 to 12.
};
struct SoundModelVoiceConfig {
    std::size_t maximumPartials = 96; // At most 1024. Those above are not played.
    std::uint32_t seed = 0;           // Voices with other seeds have other noises.
};
// One note at a time, at any pitch and velocity: the zones around them play as one. Only
// prepare() allocates.
class SoundModelVoice {
  public:
    // Settings, release and pitch are read this often, whatever the blocks.
    static constexpr std::size_t controlFrames = 32;
    SoundModelVoice();
    ~SoundModelVoice();
    SoundModelVoice(SoundModelVoice&&) noexcept;
    SoundModelVoice& operator=(SoundModelVoice&&) noexcept;
    [[nodiscard]] Status prepare(double sampleRate, const SoundModelVoiceConfig& = {},
                                 CpuBackend = CpuBackend::automatic) noexcept;
    // Any note under way stops at once. note: MIDI, fractions allowed, 0 to 127; velocity: 0 to 1.
    // The model must live until the note ends, or until reset() or the next start().
    [[nodiscard]] Status start(const SoundModel&, const SoundModelSettings&, double note,
                               double velocity) noexcept;
    void release() noexcept;
    // While a note plays.
    [[nodiscard]] Status setSettings(const SoundModelSettings&) noexcept;
    // Another version of the model, being edited. The note ends if its zones are gone.
    void setModel(const SoundModel&) noexcept;
    [[nodiscard]] Status setPitchRatio(double) noexcept; // 1/16 to 16; 1 at start().
    // Lighter: only the first ones are played. Kept from note to note.
    void setPartialLimit(std::size_t) noexcept;
    // Stereo, or their mean in mono. Silence when no note plays.
    template <Sample T>
        requires(!std::is_const_v<T>)
    [[nodiscard]] Status render(AudioBlock<T> output) noexcept;
    [[nodiscard]] bool active() const noexcept;
    void reset() noexcept;

  private:
    struct State;
    std::unique_ptr<State> state_;
};
extern template Status SoundModelVoice::render(AudioBlock<float>) noexcept;
extern template Status SoundModelVoice::render(AudioBlock<double>) noexcept;
} // namespace cydsp
