#pragma once
#include "cydsp/core/AudioBlock.h"
#include "cydsp/core/ProcessorState.h"
#include <limits>
#include <utility>
#include <vector>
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
[[nodiscard]] Status designBiquad(BiquadType, double sampleRate, double frequency, double q,
                                  BiquadCoefficients& result) noexcept;
// EQ designs: finite gain in [-120,120] dB. Shelf slope is in (0,1].
[[nodiscard]] Status designPeakingBiquad(double sampleRate, double frequency, double q,
                                         double gainDb, BiquadCoefficients&) noexcept;
[[nodiscard]] Status designShelfBiquad(bool highShelf, double sampleRate, double frequency,
                                       double slope, double gainDb, BiquadCoefficients&) noexcept;
// Cache the frequency/Q part of a bell for gain automation and shared channel designs.
class PeakingBiquadDesigner {
  public:
    [[nodiscard]] Status prepare(double sampleRate, double frequencyHz, double q) noexcept;
    [[nodiscard]] Status design(double gainDb, BiquadCoefficients&) const noexcept;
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
// Coefficients validated and rounded to T once, then shared by any number of cells. Starts as
// the identity. A refused set leaves the previous one in place.
template <Sample T>
    requires(!std::is_const_v<T>)
class PreparedBiquad {
  public:
    // Stability is checked again after rounding to T.
    [[nodiscard]] constexpr Status setCoefficients(const BiquadCoefficients& value) noexcept {
        if (!value.isStable())
            return Status::invalid_argument;
        constexpr auto maximum = static_cast<double>(std::numeric_limits<T>::max());
        for (const auto coefficient : {value.b0, value.b1, value.b2, value.a1, value.a2})
            if (coefficient < -maximum || coefficient > maximum)
                return Status::invalid_argument;
        PreparedBiquad next;
        next.b0_ = static_cast<T>(value.b0);
        next.b1_ = static_cast<T>(value.b1);
        next.b2_ = static_cast<T>(value.b2);
        next.a1_ = static_cast<T>(value.a1);
        next.a2_ = static_cast<T>(value.a2);
        if (!next.coefficients().isStable())
            return Status::invalid_argument;
        *this = next;
        return Status::ok;
    }
    // The rounded values in use.
    [[nodiscard]] constexpr BiquadCoefficients coefficients() const noexcept {
        return {b0_, b1_, b2_, a1_, a2_};
    }

  private:
    template <Sample U>
        requires(!std::is_const_v<U>)
    friend class BiquadCell;
    T b0_ = 1, b1_ = 0, b2_ = 0, a1_ = 0, a2_ = 0;
};
// The two memories of a transposed direct form II. They continue a signal exactly with the same
// coefficients; with others, the effect is that of a coefficient change at this sample.
struct BiquadState {
    StateFormat format;
    double z1 = 0, z2 = 0;
};
// Memory of one channel or one voice, for loops that need each output before the next input.
// next() is nine arithmetic operations: no check, no block, no allocation. Biquad::process runs
// the same function. In a hot loop, work on a local copy of the cell and of its coefficients.
template <Sample T>
    requires(!std::is_const_v<T>)
class BiquadCell {
  public:
    static constexpr StateFormat stateFormat{StateKind::biquad, statePrecision<T>, 1};
    [[nodiscard]] CYDSP_ALWAYS_INLINE constexpr T next(const PreparedBiquad<T>& c,
                                                       T input) noexcept {
        const T output = c.b0_ * input + z1_;
        z1_ = c.b1_ * input - c.a1_ * output + z2_;
        z2_ = c.b2_ * input - c.a2_ * output;
        return output;
    }
    constexpr void reset() noexcept {
        z1_ = z2_ = 0;
    }
    // Owner only, between samples. A refused state leaves the cell unchanged.
    [[nodiscard]] constexpr BiquadState saveState() const noexcept {
        return {stateFormat, z1_, z2_};
    }
    [[nodiscard]] constexpr Status restoreState(const BiquadState& state) noexcept {
        const auto status = checkStateFormat(state.format, stateFormat);
        if (status != Status::ok)
            return status;
        constexpr auto maximum = static_cast<double>(std::numeric_limits<T>::max());
        for (const auto value : {state.z1, state.z2})
            if (!(value >= -maximum && value <= maximum))
                return Status::invalid_argument;
        z1_ = static_cast<T>(state.z1);
        z2_ = static_cast<T>(state.z2);
        return Status::ok;
    }

  private:
    T z1_ = 0, z2_ = 0;
};
template <Sample T>
    requires(!std::is_const_v<T>)
class Biquad {
  public:
    Biquad() = default;
    Biquad(const Biquad&) = delete;
    Biquad& operator=(const Biquad&) = delete;
    Biquad(Biquad&& other) noexcept {
        swap(other);
    }
    Biquad& operator=(Biquad&& other) noexcept {
        if (this != &other) {
            Biquad next(std::move(other));
            swap(next);
        }
        return *this;
    }
    [[nodiscard]] Status prepare(const ProcessSpec&) noexcept;
    void reset() noexcept;
    // Processing owner only, between blocks. No implicit parameter smoothing.
    [[nodiscard]] Status setCoefficients(const BiquadCoefficients&) noexcept;
    [[nodiscard]] Status process(AudioBlock<const T>, AudioBlock<T>) noexcept;
    // Processing owner only, between blocks: moves one channel to or from a BiquadCell or
    // another Biquad of the same precision. A refused state leaves the channel unchanged.
    [[nodiscard]] Status saveState(std::size_t channel, BiquadState&) const noexcept;
    [[nodiscard]] Status restoreState(std::size_t channel, const BiquadState&) noexcept;

  private:
    void swap(Biquad& other) noexcept {
        cells_.swap(other.cells_);
        std::swap(spec_, other.spec_);
        std::swap(coefficients_, other.coefficients_);
        std::swap(prepared_, other.prepared_);
    }
    std::vector<BiquadCell<T>> cells_;
    ProcessSpec spec_{};
    PreparedBiquad<T> coefficients_;
    bool prepared_ = false;
};
extern template class Biquad<float>;
extern template class Biquad<double>;
} // namespace cydsp
