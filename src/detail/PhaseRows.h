#pragma once
#include "cydsp/math/VectorOps.h"
#include "detail/VectorTable.h"
#include <cstddef>
#include <span>
#include <vector>
namespace cydsp::detail {
// One output frame of a polyphase table whose coefficients are interpolated between two
// adjacent rows. A dot product is linear in its coefficients, so one or two channels read
// both rows and blend the two sums; more channels share one interpolated row.
template <class T, class Window, class Output>
void readPhaseRows(const VectorOps& ops, const double* lower, std::size_t taps, double blend,
                   std::vector<double>& row, std::size_t channels, Window window,
                   Output output) noexcept {
    const auto* upper = lower + taps;
    const auto& kernels = VectorAccess::kernels<double>(ops);
    const bool shared = channels > 2;
    if (shared) {
        kernels.scale(lower, row.data(), taps, 1 - blend);
        kernels.addScaled(upper, row.data(), taps, blend);
    }
    for (std::size_t ch = 0; ch < channels; ++ch) {
        const std::span<const T> samples{window(ch), taps};
        double value = 0;
        if (shared)
            (void)ops.dot(samples, std::span<const double>(row).first(taps), value);
        else {
            double next = 0;
            (void)ops.dot(samples, std::span<const double>{lower, taps}, value);
            (void)ops.dot(samples, std::span<const double>{upper, taps}, next);
            value += (next - value) * blend;
        }
        output(ch, static_cast<T>(value));
    }
}
} // namespace cydsp::detail
