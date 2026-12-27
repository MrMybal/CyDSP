#pragma once
#include "cydsp/core/Types.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>
namespace cydsp::detail {
// Weights of a windowed sinc centred at any position, whose cutoff may move at every sample.
// With a cutoff of 1 the weights of a whole position are exactly one and zeros.
template <Sample T> class MovingSinc {
  public:
    static constexpr std::size_t crossings = 16, resolution = 512;
    // Throws std::bad_alloc.
    void prepare() {
        std::vector<T> next(crossings * resolution + 2);
        for (std::size_t i = 0; i < crossings * resolution; ++i) {
            const auto distance = double(i) / resolution;
            if (i % resolution == 0) {
                next[i] = i ? T{} : T{1};
                continue;
            }
            const auto angle = std::numbers::pi * distance, edge = angle / crossings;
            next[i] =
                T(std::sin(angle) / angle * (.42 + .5 * std::cos(edge) + .08 * std::cos(2 * edge)));
        }
        table_.swap(next);
    }
    // Frames needed on each side of a position, and weights written at most.
    [[nodiscard]] static std::size_t reach(double minimumCutoff) noexcept {
        return std::size_t(std::ceil(double(crossings) / minimumCutoff)) + 1;
    }
    [[nodiscard]] static std::size_t maximumWeights(double minimumCutoff) noexcept {
        return 2 * reach(minimumCutoff) + 1;
    }
    struct Range {
        std::int64_t first;
        std::size_t count;
    };
    // Their sum is one: a constant is read as it is.
    [[nodiscard]] Range weights(double position, double cutoff, T* into) const noexcept {
        const auto half = double(crossings) / cutoff;
        const auto first = std::int64_t(std::ceil(position - half)),
                   last = std::int64_t(std::floor(position + half));
        double sum = 0;
        std::size_t count = 0;
        for (auto n = first; n <= last; ++n) {
            const auto at = std::min(std::abs(position - double(n)) * cutoff * double(resolution),
                                     double(crossings * resolution));
            const auto index = std::size_t(at);
            const auto value =
                double(table_[index]) +
                (double(table_[index + 1]) - double(table_[index])) * (at - double(index));
            into[count++] = T(value);
            sum += value;
        }
        const auto scale = T(1 / sum);
        for (std::size_t i = 0; i < count; ++i)
            into[i] *= scale;
        return {first, count};
    }

  private:
    std::vector<T> table_;
};
} // namespace cydsp::detail
