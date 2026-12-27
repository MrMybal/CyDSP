#pragma once
#include "cydsp/core/Types.h"
// Curves through equally spaced samples a, b, c, d, read between b (t = 0) and c (t = 1).
// CircularHistory and DelayCell run the same functions, hence give the same values.
namespace cydsp {
[[nodiscard]] CYDSP_ALWAYS_INLINE constexpr double interpolateLinear(double b, double c,
                                                                     double t) noexcept {
    return b + (c - b) * t;
}
[[nodiscard]] CYDSP_ALWAYS_INLINE constexpr double
interpolateLagrange(double a, double b, double c, double d, double t) noexcept {
    return -a * t * (t - 1) * (t - 2) / 6 + b * (t + 1) * (t - 1) * (t - 2) / 2 -
           c * (t + 1) * t * (t - 2) / 2 + d * (t + 1) * t * (t - 1) / 6;
}
[[nodiscard]] CYDSP_ALWAYS_INLINE constexpr double
interpolateCatmullRom(double a, double b, double c, double d, double t) noexcept {
    return b + .5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
}
} // namespace cydsp
