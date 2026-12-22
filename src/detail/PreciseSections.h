#pragma once
#include "cydsp/processors/Biquad.h"
#include <array>
#include <cstddef>
#include <span>
namespace cydsp::detail {
// Second-order sections whose coefficients and state stay in double precision for every
// sample type. Narrow notches and low crossovers place their poles so close to the unit
// circle that rounding the coefficients to float moves the response by several decibels.
struct SectionMemory {
    double z1 = 0, z2 = 0;
};
inline double runSection(double x, const BiquadCoefficients& c, SectionMemory& z) noexcept {
    const double y = c.b0 * x + z.z1;
    z.z1 = c.b1 * x - c.a1 * y + z.z2;
    z.z2 = c.b2 * x - c.a2 * y;
    return y;
}
// Exact in-place operation is allowed. Running every section for one frame before the next
// frame overlaps their recurrences, which a section-by-section block pass cannot do.
template <class T>
void runSections(const T* input, T* output, std::size_t frames,
                 std::span<const BiquadCoefficients> sections, SectionMemory* memory) noexcept {
    for (std::size_t i = 0; i < frames; ++i) {
        double value = input[i];
        for (std::size_t k = 0; k < sections.size(); ++k)
            value = runSection(value, sections[k], memory[k]);
        output[i] = T(value);
    }
}
} // namespace cydsp::detail
