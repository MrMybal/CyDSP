#pragma once
#include "cydsp/core/AudioBlock.h"
#include "cydsp/core/Cpu.h"
#include <atomic>
#include <cstdint>
#include <memory>
#include <span>
namespace cydsp {
struct SoundAnalyzerConfig {
    // The beat is looked for between these tempos: an octave and a half, or more.
    double minimumBpm = 60, maximumBpm = 200;
};
// Where a sound suddenly starts, or gets louder.
struct SoundAttack {
    std::uint64_t frame = 0;
    float strength = 0; // Of its spectrum's rise: 0.1 faint, 1 clear.
    float bass = 0;     // The same, below 200 Hz.
};
struct SoundAnalysis {
    // 0 when the sound has no steady tempo; so are then the fields down to doubleConfidence.
    double bpm = 0;
    // The first beat of the sound, in frames.
    double firstBeat = 0;
    // How regularly the sound repeats at this tempo, 0 to 1, and at half and at twice this tempo:
    // the likely mistakes, that a listener may prefer.
    double confidence = 0, halfConfidence = 0, doubleConfidence = 0;
    bool hasKey = false, keyMinor = false;
    unsigned keyPitchClass = 0; // 0 = C, ... 11 = B.
    double keyConfidence = 0;   // Likeness with that key's usual notes, 0 to 1.
    double tuningCents = 0;     // From A = 440 Hz, -50 to 50.
    std::uint64_t frames = 0;   // How much of the sound this comes from.
};
// Tempo, attacks and key of a whole sound, given in pieces of any size. For work outside the
// audio thread; no call after prepare() allocates. The pieces do not change the results.
// MusicalAnalyzer follows a live signal; loudness is LoudnessMeter's.
template <Sample T>
    requires(!std::is_const_v<T>)
class SoundAnalyzer {
  public:
    SoundAnalyzer();
    ~SoundAnalyzer();
    SoundAnalyzer(SoundAnalyzer&&) noexcept;
    SoundAnalyzer& operator=(SoundAnalyzer&&) noexcept;
    // maximumFrames: the longest sound, about 8 bytes per 5 ms of it being kept.
    [[nodiscard]] Status prepare(const ProcessSpec&, std::uint64_t maximumFrames,
                                 const SoundAnalyzerConfig& = {},
                                 CpuBackend = CpuBackend::automatic) noexcept;
    // The next piece. block_too_large, and nothing taken, past maximumFrames.
    [[nodiscard]] Status process(AudioBlock<const T>) noexcept;
    // From what has been given so far; more may follow. Once *cancel is true, gives up shortly:
    // would_block, the result as it was, and the call can be made again.
    [[nodiscard]] Status analyze(SoundAnalysis& result,
                                 const std::atomic<bool>* cancel = nullptr) noexcept;
    // In order, 40 ms apart at least. Those of the last 50 ms given may still be missing.
    [[nodiscard]] std::span<const SoundAttack> attacks() const noexcept;
    // Another sound.
    void reset() noexcept;
    [[nodiscard]] CpuBackend backend() const noexcept;

  private:
    struct State;
    std::unique_ptr<State> state_;
};
extern template class SoundAnalyzer<float>;
extern template class SoundAnalyzer<double>;
} // namespace cydsp
