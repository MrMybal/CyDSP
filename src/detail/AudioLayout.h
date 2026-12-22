#pragma once
#include "cydsp/core/AudioBlock.h"
namespace cydsp::detail {
template <class T>
constexpr void interleaveUnchecked(AudioBlock<const T> input, std::span<T> output) noexcept {
    if (input.channels() == 2) { // Plain pointers let compilers vectorize the common case.
        const T *left = input.channel(0).data(), *right = input.channel(1).data();
        T* flat = output.data();
        for (std::size_t frame = 0; frame < input.frames(); ++frame) {
            flat[2 * frame] = left[frame];
            flat[2 * frame + 1] = right[frame];
        }
        return;
    }
    for (std::size_t frame = 0; frame < input.frames(); ++frame)
        for (std::size_t ch = 0; ch < input.channels(); ++ch)
            output[frame * input.channels() + ch] = input.channel(ch)[frame];
}
template <class T>
constexpr void deinterleaveUnchecked(std::span<const T> input, AudioBlock<T> output) noexcept {
    const auto channels = output.channels();
    for (std::size_t ch = 0; ch < channels; ++ch) {
        const T* flat = input.data() + ch;
        T* planar = output.channel(ch).data();
        for (std::size_t frame = 0; frame < output.frames(); ++frame)
            planar[frame] = flat[frame * channels];
    }
}
} // namespace cydsp::detail
