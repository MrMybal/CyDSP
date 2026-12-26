#pragma once
#include "cydsp/processors/PhaseWaveforms.h"
namespace cydsp::detail {
// The public correction, left to the compiler to inline or not. The oscillators that select
// their waveform at every sample are faster with a call: expanded in each case, it takes
// registers from the waveforms that need no correction.
inline double polyBlep(double phase, double increment) noexcept {
    return cydsp::polyBlep(phase, increment);
}
} // namespace cydsp::detail
