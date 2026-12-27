#pragma once
#include "cydsp/core/AudioBlock.h"
#include "cydsp/core/Cpu.h"
#include <cstdint>
#include <memory>
namespace cydsp {
// Gives any frames of a sound, in any order: what a disk cache or a decoded file looks like to a
// player. Called from process(): it must not block or allocate. It fills the whole block, with
// silence outside the sound. When it fails, the player plays silence there.
template <Sample T> struct WindowReader {
    void* context = nullptr;
    Status (*read)(void* context, std::int64_t firstFrame, AudioBlock<T> into) noexcept = nullptr;
};
struct VariableSpeedConfig {
    // maximumSpeed * maximumSourceRate / output rate: at most 64.
    double maximumSourceRate = 192000, maximumSpeed = 8;
    // Crossfade at jumps, loop ends, stops and changes of reading; 0: 3 ms.
    std::size_t transitionFrames = 0;
};
// Plays a sound at any speed, forwards or backwards, as a turntable does, or with its pitch kept.
// The speed goes from one block's to the next one's across the block. At speed 1, at the rate of
// the source and from a whole frame, the output is the source, sample for sample.
template <Sample T>
    requires(!std::is_const_v<T>)
class VariableSpeedPlayer {
  public:
    // Forwards between these speeds the pitch can be kept; elsewhere it follows the speed.
    static constexpr double slowestKept = 0.3, fastestKept = 3;
    VariableSpeedPlayer();
    ~VariableSpeedPlayer();
    VariableSpeedPlayer(VariableSpeedPlayer&&) noexcept;
    VariableSpeedPlayer& operator=(VariableSpeedPlayer&&) noexcept;
    [[nodiscard]] Status prepare(const ProcessSpec& output, const VariableSpeedConfig& = {},
                                 CpuBackend = CpuBackend::automatic) noexcept;
    // The calls below neither allocate nor block. Positions are frames of the source.

    // Another sound, from its start, without loop. What was heard fades out. An empty reader, as
    // before the first call: silence.
    [[nodiscard]] Status setSource(const WindowReader<T>&, double sourceRate) noexcept;
    // Goes elsewhere, keeping its speed. Asked for during a crossfade, a move waits for its end,
    // and then plays what it would have reached by then.
    [[nodiscard]] Status jump(double frame) noexcept;
    // Goes there, at once at this speed.
    [[nodiscard]] Status start(double frame, double speed) noexcept;
    // Stops there exactly.
    [[nodiscard]] Status stop(double frame) noexcept;
    // Played over and over, 16 frames at least; crossing an end, either way, goes to the other.
    [[nodiscard]] Status setLoop(double first, double end) noexcept;
    void clearLoop() noexcept;
    // The first block after prepare(), setSource() or reset() is at its speed from its first
    // frame. Speed 0 is silent. A failure of the reader is returned once the block is complete.
    [[nodiscard]] Status process(double speed, bool keepPitch, AudioBlock<T> output) noexcept;
    // The source frame that the next output frame plays.
    [[nodiscard]] double position() const noexcept;
    [[nodiscard]] double speed() const noexcept;
    // Silence at once, same source, position and loop.
    void reset() noexcept;
    [[nodiscard]] CpuBackend backend() const noexcept;

  private:
    struct State;
    std::unique_ptr<State> state_;
};
extern template class VariableSpeedPlayer<float>;
extern template class VariableSpeedPlayer<double>;
} // namespace cydsp
