#pragma once
// RBJ equations adapted from DSPFilters, Copyright (c) 2009 by Vinnie Falco.
// MIT license: third_party/licenses/DSPFilters.txt; pinned source: third_party/manifest.json.
// CyDSP adds normalized types, argument checks and transactional coefficient publication.
#include "cydsp/core/Types.h"
#include "cydsp/math/InlineExp.h"
#include <cmath>
#include <numbers>
// Everything here is usable with the installed headers alone, without linking the library. The
// functions are forced inline: the coefficients of the library do not depend on the
// floating-point options of a client.
namespace cydsp {
enum class BiquadType { lowPass, highPass, bandPass, notch, allPass };
// a0 normalized to 1; feedback is -a1*y[n-1] - a2*y[n-2].
struct BiquadCoefficients {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    [[nodiscard]] constexpr bool isStable() const noexcept {
        return isFinite(b0) && isFinite(b1) && isFinite(b2) && isFinite(a1) && isFinite(a2) &&
               a2 > -1 && a2 < 1 && 1 + a1 + a2 > 0 && 1 - a1 + a2 > 0;
    }
};
// Q above 0, frequency below half the rate. Refused arguments leave the result unchanged.
[[nodiscard]] CYDSP_ALWAYS_INLINE Status designBiquad(BiquadType type, double sampleRate,
                                                      double frequency, double q,
                                                      BiquadCoefficients& result) noexcept {
    if (!isFinite(sampleRate) || sampleRate <= 0 || !isFinite(frequency) || frequency <= 0 ||
        frequency >= sampleRate * 0.5 || !isFinite(q) || q <= 0)
        return Status::invalid_argument;
    const double angle = 2 * std::numbers::pi * (frequency / sampleRate);
    const double cs = std::cos(angle), alpha = std::sin(angle) / (2 * q), a0 = 1 + alpha;
    BiquadCoefficients next{};
    switch (type) {
    case BiquadType::lowPass:
        next.b0 = (1 - cs) * 0.5;
        next.b1 = 1 - cs;
        next.b2 = next.b0;
        break;
    case BiquadType::highPass:
        next.b0 = (1 + cs) * 0.5;
        next.b1 = -(1 + cs);
        next.b2 = next.b0;
        break;
    case BiquadType::bandPass:
        next.b0 = alpha;
        next.b1 = 0;
        next.b2 = -alpha;
        break;
    case BiquadType::notch:
        next.b0 = 1;
        next.b1 = -2 * cs;
        next.b2 = 1;
        break;
    case BiquadType::allPass:
        next.b0 = 1 - alpha;
        next.b1 = -2 * cs;
        next.b2 = 1 + alpha;
        break;
    default:
        return Status::invalid_argument;
    }
    next.b0 /= a0;
    next.b1 /= a0;
    next.b2 /= a0;
    next.a1 = -2 * cs / a0;
    next.a2 = (1 - alpha) / a0;
    if (!next.isStable())
        return Status::invalid_argument;
    result = next;
    return Status::ok;
}
namespace detail {
CYDSP_ALWAYS_INLINE bool validEq(double sampleRate, double frequency, double shape,
                                 double gain) noexcept {
    return isFinite(sampleRate) && sampleRate > 0 && isFinite(frequency) && frequency > 0 &&
           frequency < sampleRate * 0.5 && isFinite(shape) && shape > 0 && isFinite(gain) &&
           gain >= -120 && gain <= 120;
}
CYDSP_ALWAYS_INLINE Status publishEq(double a0, BiquadCoefficients next,
                                     BiquadCoefficients& result) noexcept {
    if (!isFinite(a0) || a0 <= 0)
        return Status::invalid_argument;
    const double inverse = 1 / a0;
    next.b0 *= inverse;
    next.b1 *= inverse;
    next.b2 *= inverse;
    next.a1 *= inverse;
    next.a2 *= inverse;
    if (!next.isStable())
        return Status::invalid_argument;
    result = next;
    return Status::ok;
}
} // namespace detail
// EQ designs: finite gain in [-120,120] dB. Shelf slope is in (0,1].
[[nodiscard]] CYDSP_ALWAYS_INLINE Status designPeakingBiquad(double sampleRate, double frequency,
                                                             double q, double gain,
                                                             BiquadCoefficients& result) noexcept {
    if (!detail::validEq(sampleRate, frequency, q, gain))
        return Status::invalid_argument;
    const auto angle = 2 * std::numbers::pi * (frequency / sampleRate), cs = std::cos(angle),
               alpha = std::sin(angle) / (2 * q),
               a = detail::inlineExp(gain * (std::numbers::ln10 / 40));
    return detail::publishEq(
        1 + alpha / a, {1 + alpha * a, -2 * cs, 1 - alpha * a, -2 * cs, 1 - alpha / a}, result);
}
namespace detail {
// A shelf from its amplitude, cosine and 2 * sqrt(amplitude) * alpha.
CYDSP_ALWAYS_INLINE Status designShelf(bool high, double a, double cs, double sq,
                                       BiquadCoefficients& result) noexcept {
    if (high)
        return publishEq((a + 1) - (a - 1) * cs + sq,
                         {a * ((a + 1) + (a - 1) * cs + sq), -2 * a * ((a - 1) + (a + 1) * cs),
                          a * ((a + 1) + (a - 1) * cs - sq), 2 * ((a - 1) - (a + 1) * cs),
                          (a + 1) - (a - 1) * cs - sq},
                         result);
    return publishEq((a + 1) + (a - 1) * cs + sq,
                     {a * ((a + 1) - (a - 1) * cs + sq), 2 * a * ((a - 1) - (a + 1) * cs),
                      a * ((a + 1) - (a - 1) * cs - sq), -2 * ((a - 1) + (a + 1) * cs),
                      (a + 1) + (a - 1) * cs - sq},
                     result);
}
} // namespace detail
[[nodiscard]] CYDSP_ALWAYS_INLINE Status designShelfBiquad(bool high, double sampleRate,
                                                           double frequency, double slope,
                                                           double gain,
                                                           BiquadCoefficients& result) noexcept {
    if (!detail::validEq(sampleRate, frequency, slope, gain) || slope > 1)
        return Status::invalid_argument;
    const auto a = detail::inlineExp(gain * (std::numbers::ln10 / 40)),
               angle = 2 * std::numbers::pi * (frequency / sampleRate), cs = std::cos(angle);
    const auto alpha = std::sin(angle) * 0.5 * std::sqrt((a + 1 / a) * (1 / slope - 1) + 2),
               sq = 2 * std::sqrt(a) * alpha;
    return detail::designShelf(high, a, cs, sq, result);
}
// The same shelves set by Q: a slope of 1 is Q = 1 / sqrt(2). Above, the response rises beside the
// frequency, where the shelf always has half its gain in decibels.
[[nodiscard]] CYDSP_ALWAYS_INLINE Status
designResonantShelfBiquad(bool high, double sampleRate, double frequency, double q, double gain,
                          BiquadCoefficients& result) noexcept {
    if (!detail::validEq(sampleRate, frequency, q, gain))
        return Status::invalid_argument;
    const auto a = detail::inlineExp(gain * (std::numbers::ln10 / 40)),
               angle = 2 * std::numbers::pi * (frequency / sampleRate);
    return detail::designShelf(high, a, std::cos(angle), std::sqrt(a) * std::sin(angle) / q,
                               result);
}
// Cache the frequency/Q part of a bell for gain automation and shared channel designs.
class PeakingBiquadDesigner {
  public:
    [[nodiscard]] CYDSP_ALWAYS_INLINE Status prepare(double sampleRate, double frequencyHz,
                                                     double q) noexcept;
    [[nodiscard]] CYDSP_ALWAYS_INLINE Status design(double gainDb,
                                                    BiquadCoefficients&) const noexcept;
    template <Sample T>
    [[nodiscard]] Status designFor(double gainDb, BiquadCoefficients& output) const noexcept {
        BiquadCoefficients next;
        const auto status = design(gainDb, next);
        if (status != Status::ok)
            return status;
        const BiquadCoefficients rounded{T(next.b0), T(next.b1), T(next.b2), T(next.a1),
                                         T(next.a2)};
        if (!rounded.isStable())
            return Status::invalid_argument;
        output = rounded;
        return Status::ok;
    }

  private:
    double cosine_ = 1, alpha_ = 0;
    bool prepared_ = false;
};
CYDSP_ALWAYS_INLINE Status PeakingBiquadDesigner::prepare(double sampleRate, double frequency,
                                                          double q) noexcept {
    if (!detail::validEq(sampleRate, frequency, q, 0))
        return Status::invalid_argument;
    const auto angle = 2 * std::numbers::pi * (frequency / sampleRate);
    const auto cosine = std::cos(angle), alpha = std::sin(angle) / (2 * q);
    if (!isFinite(alpha))
        return Status::invalid_argument;
    cosine_ = cosine;
    alpha_ = alpha;
    prepared_ = true;
    return Status::ok;
}
CYDSP_ALWAYS_INLINE Status
PeakingBiquadDesigner::design(double gain, BiquadCoefficients& result) const noexcept {
    if (!prepared_)
        return Status::not_prepared;
    if (!isFinite(gain) || gain < -120 || gain > 120)
        return Status::invalid_argument;
    const auto a = detail::inlineExp(gain * (std::numbers::ln10 / 40));
    return detail::publishEq(
        1 + alpha_ / a,
        {1 + alpha_ * a, -2 * cosine_, 1 - alpha_ * a, -2 * cosine_, 1 - alpha_ / a}, result);
}
} // namespace cydsp
