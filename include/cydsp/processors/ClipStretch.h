#pragma once
#include "cydsp/core/AudioBlock.h"
#include "cydsp/core/Cpu.h"
#include <cstdint>
#include <memory>
#include <span>
#include <vector>
namespace cydsp {
// beats: the sound cut at its attacks, each slice played as it is from where its attack falls;
// slowed down, a slice fades out before the next one. Drums keep their transients.
// texture: long windows whose phases are drawn at random, for pads and noises, up to very long
// stretches. Not transparent, even at normal speed.
// TimeStretch covers the tonal case.
enum class ClipStretchMode { beats, texture };
// What an output frame plays: a frame of the source, transposed.
struct StretchPoint {
    double sourceFrame = 0, pitchSemitones = 0;
};
// The whole way through the source, as a function of the output frame. Used only during a call.
// The source never goes back; its speed and the pitch may change at any frame.
struct StretchTimeline {
    const void* context = nullptr;
    StretchPoint (*at)(const void* context, double outputFrame) noexcept = nullptr;
};
struct StretchAnchor {
    double outputFrame = 0, sourceFrame = 0, pitchSemitones = 0;
};
// A timeline made of points: straight between them, the end speeds going on outside, the end
// pitches held. Immutable once prepared.
class StretchAnchors {
  public:
    // Two anchors at least, output frames rising, source frames never going back.
    [[nodiscard]] Status prepare(std::span<const StretchAnchor>) noexcept;
    [[nodiscard]] StretchPoint at(double outputFrame) const noexcept;
    // Refers to this object.
    [[nodiscard]] StretchTimeline timeline() const noexcept;

  private:
    std::vector<StretchAnchor> anchors_;
};
struct ClipStretchConfig {
    ClipStretchMode mode = ClipStretchMode::beats;
    // Source frames per output frame. The slowest one sets outputLatency(), the fastest one the
    // memory kept. A timeline may go beyond them if the input keeps up, see inputNeeded().
    double minimumSpeed = 0.25, maximumSpeed = 4;
    // Either way; at most 48.
    double maximumPitchSemitones = 12;
    // Fade after a jump into the middle of a sound, from what was last heard.
    std::size_t transitionFrames = 64;
};
// Streaming stretch at one sample rate. All channels are cut, or turned, together: their relative
// timing and phase stay. The same input and timeline give the same output whatever the blocks.
template <Sample T>
    requires(!std::is_const_v<T>)
class ClipStretch {
  public:
    ClipStretch();
    ~ClipStretch();
    ClipStretch(ClipStretch&&) noexcept;
    ClipStretch& operator=(ClipStretch&&) noexcept;
    // input.maxBlockFrames: the longest input block, history of prime() included.
    [[nodiscard]] Status prepare(const ProcessSpec& input, std::size_t maximumOutputFrames,
                                 const ClipStretchConfig& = {},
                                 CpuBackend = CpuBackend::automatic) noexcept;
    // Starts, or jumps, at an output frame. history holds the source frames from
    // floor(source at that output frame) - inputLatency(), silent before the source starts, and
    // as many of the next ones as wished. Input goes on from there.
    [[nodiscard]] Status prime(AudioBlock<const T> history, const StretchTimeline&,
                               std::uint64_t outputFirst) noexcept;
    // Takes the next source frames, gives the next output frames. would_block, and nothing
    // changes, when the input does not reach inputNeeded(). Past the end of the source, feed
    // silence. No overlap between the blocks.
    [[nodiscard]] Status process(AudioBlock<const T> input, AudioBlock<T> output,
                                 const StretchTimeline&) noexcept;
    // End of the source frames needed to give the output before outputEnd.
    [[nodiscard]] double inputNeeded(const StretchTimeline&,
                                     std::uint64_t outputEnd) const noexcept;
    // Source frames before the target that prime() needs.
    [[nodiscard]] std::size_t inputLatency() const noexcept;
    // At minimumSpeed or faster, the source up to where the timeline stands outputLatency()
    // frames after the end of an output block is enough for it.
    [[nodiscard]] std::size_t outputLatency() const noexcept;
    // Source frame that the next input starts with, and next output frame.
    [[nodiscard]] std::int64_t nextInputFrame() const noexcept;
    [[nodiscard]] std::uint64_t nextOutputFrame() const noexcept;
    void reset() noexcept;
    [[nodiscard]] CpuBackend backend() const noexcept;

  private:
    struct State;
    std::unique_ptr<State> state_;
};
extern template class ClipStretch<float>;
extern template class ClipStretch<double>;
} // namespace cydsp
