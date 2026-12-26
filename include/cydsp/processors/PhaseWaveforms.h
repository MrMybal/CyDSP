#pragma once
#include "cydsp/core/Types.h"
#include <cmath>
#include <cstdint>
#include <numbers>
namespace cydsp {
// Waveforms for a caller that owns its phase: no state, same arguments, same value.
// Phase is in cycles and may take any value; a non-finite phase counts as 0. Increment is the
// frequency over the sample rate, in cycles per sample, within [0, 0.5]; outside, the result
// is 0. The caller advances, restarts and modulates the phase. Output is nominally in [-1, 1].
[[nodiscard]] CYDSP_ALWAYS_INLINE constexpr double wrapPhase(double phase) noexcept {
    if (phase >= 0 && phase < 1)
        return phase;
    // From 2^52 cycles on, a double has no fractional part left.
    if (!(phase > -0x1.0p52 && phase < 0x1.0p52))
        return 0;
    double wrapped = phase - static_cast<double>(static_cast<std::int64_t>(phase));
    if (wrapped < 0)
        wrapped += 1;
    // A tiny negative phase rounds to 1, the start of the next cycle.
    return wrapped < 1 ? wrapped : 0;
}
[[nodiscard]] constexpr bool isPhaseIncrement(double increment) noexcept {
    return increment >= 0 && increment <= 0.5;
}
// Two-sample residual of a full-scale wrap at phase 0: subtract it from 2 * phase - 1.
// Requires a wrapped phase and a valid increment; an increment of 0 returns 0.
[[nodiscard]] CYDSP_ALWAYS_INLINE double polyBlep(double phase, double increment) noexcept {
    if (increment <= 0)
        return 0;
    if (phase < increment) {
        const double x = phase / increment;
        return x + x - x * x - 1;
    }
    if (phase > 1 - increment) {
        const double x = (phase - 1) / increment;
        return x * x + x + x + 1;
    }
    return 0;
}
[[nodiscard]] CYDSP_ALWAYS_INLINE double sineAtPhase(double phase) noexcept {
    return std::sin(2 * std::numbers::pi * wrapPhase(phase));
}
// -1 at phase 0, +1 at phase 0.5. Not band-limited: its harmonics fall as 1/k^2.
[[nodiscard]] CYDSP_ALWAYS_INLINE double triangleAtPhase(double phase) noexcept {
    return 1 - 4 * std::abs(wrapPhase(phase) - 0.5);
}
// Rises from -1 to +1 over the cycle, with a PolyBLEP correction around the wrap. This form
// checks nothing: for a loop that keeps its phase in [0, 1[ and checked its increment once.
[[nodiscard]] CYDSP_ALWAYS_INLINE double wrappedSaw(double phase, double increment) noexcept {
    return 2 * phase - 1 - polyBlep(phase, increment);
}
// The same saw for any arguments.
[[nodiscard]] CYDSP_ALWAYS_INLINE double sawAtPhase(double phase, double increment) noexcept {
    return isPhaseIncrement(increment) ? wrappedSaw(wrapPhase(phase), increment) : 0;
}
// High for `width` cycles from phase 0, then low, with zero mean: the two levels are
// 2 - 2 * width and -2 * width. Width is clamped to [0, 1]; NaN gives 0.
[[nodiscard]] CYDSP_ALWAYS_INLINE double centeredPulseAtPhase(double phase, double increment,
                                                              double width) noexcept {
    if (!isPhaseIncrement(increment) || width != width)
        return 0;
    double shifted = phase - (width < 0 ? 0 : width > 1 ? 1 : width);
    if (shifted < 0)
        shifted += 1;
    return wrappedSaw(wrapPhase(shifted), increment) - wrappedSaw(wrapPhase(phase), increment);
}
// The same pulse between -1 and +1; its mean is 2 * width - 1.
[[nodiscard]] CYDSP_ALWAYS_INLINE double pulseAtPhase(double phase, double increment,
                                                      double width) noexcept {
    if (!isPhaseIncrement(increment) || width != width)
        return 0;
    return centeredPulseAtPhase(phase, increment, width) + (2 * (width < 0   ? 0
                                                                 : width > 1 ? 1
                                                                             : width) -
                                                            1);
}
} // namespace cydsp
