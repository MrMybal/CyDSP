#pragma once
#include "cydsp/synthesis/SampleData.h"
#include <algorithm>
#include <cmath>
namespace cydsp::detail {
// Playhead rule for a sample loop, shared by the grain players and equal to
// SampleData::render(): the end of the loop is crossfaded with its first crossfade frames,
// so the playhead re-enters after them. Without a loop the whole sample repeats.
struct SampleLoop {
    double start = 0, entry = 0, end = 0;
    template <class T>
    explicit SampleLoop(const SampleData<T>& source) noexcept
        : start(double(source.loopEnd() ? source.loopStart() : 0)),
          entry(double(source.loopEnd() ? source.loopStart() + source.loopCrossfade() : 0)),
          end(double(source.loopEnd() ? source.loopEnd() : source.samples().frames())) {}
    // A forward playhead may still cross [start, entry) once, on its first pass.
    [[nodiscard]] double wrap(double position, bool reverse) const noexcept {
        if (position < end && position >= (reverse ? entry : start))
            return position;
        const double span = end - entry, offset = position - entry;
        // Rounding at very large offsets can land on the endpoint.
        return std::clamp(entry + offset - std::floor(offset / span) * span, entry,
                          std::nextafter(end, entry));
    }
};
} // namespace cydsp::detail
