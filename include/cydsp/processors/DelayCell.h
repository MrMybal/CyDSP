#pragma once
#include "cydsp/core/CircularHistory.h"
#include "cydsp/core/ProcessorState.h"
#include "cydsp/math/Interpolation.h"
#include <bit>
#include <limits>
#include <span>
// Usable with the installed headers alone, without linking the library.
namespace cydsp {
// What a delay holds, apart from its samples, which saveState writes in a buffer of the caller.
struct DelayState {
    StateFormat format;
    std::uint64_t frames = 0;
};
// One channel of delay on a memory of the caller, for loops that need each output before the
// next input. push and the reads check nothing. Age 0 is the last sample pushed, as in
// CircularHistory, and the values are the same at the same ages.
// In a hot loop, work on a local copy of the cell: the copy uses the same memory.
template <Sample T>
    requires(!std::is_const_v<T>)
class DelayCell {
  public:
    static constexpr StateFormat stateFormat{StateKind::delay, statePrecision<T>, 1};
    // Memory to allocate for reads up to this age, whatever the interpolation; 0 if too large.
    [[nodiscard]] static constexpr std::size_t memoryFrames(std::size_t maximumAge) noexcept {
        return maximumAge > (std::size_t{1} << 30) ? 0 : std::bit_ceil(maximumAge + 3);
    }
    // The memory outlives the cell and its copies. Its size is a power of two, 4 at least. It is
    // cleared. A refused memory leaves the cell unchanged.
    [[nodiscard]] constexpr Status attach(std::span<T> memory) noexcept {
        if (memory.data() == nullptr || memory.size() < 4 || !std::has_single_bit(memory.size()))
            return Status::invalid_argument;
        memory_ = memory.data();
        mask_ = memory.size() - 1;
        reset();
        return Status::ok;
    }
    [[nodiscard]] constexpr std::size_t capacity() const noexcept {
        return memory_ ? mask_ + 1 : 0;
    }
    // Everything below needs an attached memory.
    CYDSP_ALWAYS_INLINE constexpr void push(T input) noexcept {
        head_ = (head_ + 1) & mask_;
        memory_[head_] = input;
    }
    // Age below capacity().
    [[nodiscard]] CYDSP_ALWAYS_INLINE constexpr T read(std::size_t age) const noexcept {
        return memory_[(head_ - age) & mask_];
    }
    // Age from 0 to capacity() - 2.
    [[nodiscard]] CYDSP_ALWAYS_INLINE constexpr T readLinear(double age) const noexcept {
        const auto whole = static_cast<std::size_t>(age);
        return static_cast<T>(interpolateLinear(double(read(whole)), double(read(whole + 1)),
                                                age - static_cast<double>(whole)));
    }
    // Four samples: ages from 1 to capacity() - 3.
    [[nodiscard]] CYDSP_ALWAYS_INLINE constexpr T readCubic(double age) const noexcept {
        const auto whole = static_cast<std::size_t>(age);
        return static_cast<T>(interpolateCatmullRom(
            double(read(whole - 1)), double(read(whole)), double(read(whole + 1)),
            double(read(whole + 2)), age - static_cast<double>(whole)));
    }
    [[nodiscard]] CYDSP_ALWAYS_INLINE constexpr T readLagrange(double age) const noexcept {
        const auto whole = static_cast<std::size_t>(age);
        return static_cast<T>(interpolateLagrange(double(read(whole - 1)), double(read(whole)),
                                                  double(read(whole + 1)), double(read(whole + 2)),
                                                  age - static_cast<double>(whole)));
    }
    // Clears the whole memory.
    constexpr void reset() noexcept {
        for (std::size_t i = 0; i < capacity(); ++i)
            memory_[i] = T{};
        head_ = 0;
    }
    // Owner only, between samples. samples receives capacity() frames, the last pushed first.
    [[nodiscard]] constexpr Status saveState(DelayState& state,
                                             std::span<T> samples) const noexcept {
        if (!memory_)
            return Status::not_prepared;
        if (samples.size() != capacity())
            return Status::invalid_argument;
        for (std::size_t age = 0; age < samples.size(); ++age)
            samples[age] = read(age);
        state = {stateFormat, samples.size()};
        return Status::ok;
    }
    // Into a memory as large or larger; the older samples it lacks are silent. A refused state
    // leaves the cell unchanged.
    [[nodiscard]] constexpr Status restoreState(const DelayState& state,
                                                std::span<const T> samples) noexcept {
        if (!memory_)
            return Status::not_prepared;
        const auto status = checkStateFormat(state.format, stateFormat);
        if (status != Status::ok)
            return status;
        if (state.frames != samples.size() || samples.size() > capacity())
            return Status::invalid_argument;
        for (const auto sample : samples)
            if (!isFinite(sample))
                return Status::invalid_argument;
        reset();
        for (std::size_t age = 0; age < samples.size(); ++age)
            memory_[(head_ - age) & mask_] = samples[age];
        return Status::ok;
    }

  private:
    T* memory_ = nullptr;
    std::size_t mask_ = 0, head_ = 0;
};
// Schroeder all-pass whose delay may move at every sample; feedback strictly inside ]-1, 1[.
// With a whole delay the values are those of a Diffuser stage. Between samples, the
// interpolation takes away some of the highest frequencies: linear more than cubic.
template <Sample T>
    requires(!std::is_const_v<T>)
class AllPassCell {
  public:
    // For delays up to maximumDelay frames.
    [[nodiscard]] static constexpr std::size_t memoryFrames(std::size_t maximumDelay) noexcept {
        return DelayCell<T>::memoryFrames(maximumDelay);
    }
    [[nodiscard]] constexpr Status attach(std::span<T> memory) noexcept {
        return line_.attach(memory);
    }
    // Delay from 1 to capacity().
    [[nodiscard]] CYDSP_ALWAYS_INLINE constexpr T next(T input, std::size_t delay,
                                                       double feedback) noexcept {
        return through(input, line_.read(delay - 1), feedback);
    }
    // Delay from 1 to capacity() - 1.
    [[nodiscard]] CYDSP_ALWAYS_INLINE constexpr T nextLinear(T input, double delay,
                                                             double feedback) noexcept {
        return through(input, line_.readLinear(delay - 1), feedback);
    }
    // Delay from 2 to capacity() - 2.
    [[nodiscard]] CYDSP_ALWAYS_INLINE constexpr T nextCubic(T input, double delay,
                                                            double feedback) noexcept {
        return through(input, line_.readCubic(delay - 1), feedback);
    }
    // Its only memory: save and restore the all-pass through it.
    [[nodiscard]] constexpr DelayCell<T>& line() noexcept {
        return line_;
    }
    [[nodiscard]] constexpr const DelayCell<T>& line() const noexcept {
        return line_;
    }
    constexpr void reset() noexcept {
        line_.reset();
    }

  private:
    CYDSP_ALWAYS_INLINE constexpr T through(T input, T stored, double feedback) noexcept {
        const double value = double(input), output = double(stored) - feedback * value;
        line_.push(static_cast<T>(value + feedback * output));
        return static_cast<T>(output);
    }
    DelayCell<T> line_;
};
} // namespace cydsp
