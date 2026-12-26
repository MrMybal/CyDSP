#pragma once
#include "cydsp/processors/Biquad.h"
#include "detail/KernelLinkage.h"
namespace cydsp::detail {
template <class T>
CYDSP_KERNEL_LINKAGE constexpr bool roundBiquad(const BiquadCoefficients& value,
                                                BiquadCoefficients& result) noexcept {
    PreparedBiquad<T> next;
    if (next.setCoefficients(value) != Status::ok)
        return false;
    result = next.coefficients();
    return true;
}
// Same operations as BiquadCell::next, kept here because the wide-ISA files compile this copy:
// it needs their local linkage, which a public inline function cannot have.
template <class T> struct BiquadSample {
    T output, z1, z2;
};
template <class T>
CYDSP_KERNEL_LINKAGE constexpr BiquadSample<T> biquadSample(T x, T z1, T z2, T b0, T b1, T b2, T a1,
                                                            T a2) noexcept {
    const T y = b0 * x + z1;
    return {y, b1 * x - a1 * y + z2, b2 * x - a2 * y};
}
// Frame-major samples; coefficients and state use one contiguous array per field.
template <class T>
CYDSP_KERNEL_LINKAGE constexpr void scalarBiquadVoice(T* data, std::size_t voices,
                                                      std::size_t frames, const T* c, T* states,
                                                      std::size_t voice) noexcept {
    const auto b0 = c[voice], b1 = c[voices + voice], b2 = c[2 * voices + voice],
               a1 = c[3 * voices + voice], a2 = c[4 * voices + voice];
    auto z1 = states[voice], z2 = states[voices + voice];
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const auto sample = biquadSample(data[frame * voices + voice], z1, z2, b0, b1, b2, a1, a2);
        data[frame * voices + voice] = sample.output;
        z1 = sample.z1;
        z2 = sample.z2;
    }
    states[voice] = z1;
    states[voices + voice] = z2;
}
template <class T>
CYDSP_KERNEL_LINKAGE constexpr void
scalarBiquadBank(T* data, std::size_t voices, std::size_t frames, const T* c, T* states) noexcept {
    for (std::size_t voice = 0; voice < voices; ++voice)
        scalarBiquadVoice(data, voices, frames, c, states, voice);
}
} // namespace cydsp::detail
