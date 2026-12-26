#include "cydsp/processors/Biquad.h"
#include "detail/Insight.h"
#include <algorithm>
#include <new>
#include <stdexcept>
namespace cydsp {
template <Sample T>
    requires(!std::is_const_v<T>)
Status Biquad<T>::prepare(const ProcessSpec& spec) noexcept {
    CYDSP_INSIGHT_SCOPE("CyDSP.Biquad.prepare");
    if (!spec.isValid())
        return Status::invalid_spec;
    try {
        std::vector<BiquadCell<T>> next(spec.channels);
        cells_.swap(next);
        spec_ = spec;
        prepared_ = true;
        return Status::ok;
    } catch (const std::bad_alloc&) {
        return Status::allocation_failed;
    } catch (const std::length_error&) {
        return Status::invalid_spec;
    }
}
template <Sample T>
    requires(!std::is_const_v<T>)
void Biquad<T>::reset() noexcept {
    CYDSP_INSIGHT_SCOPE("CyDSP.Biquad.reset");
    std::fill(cells_.begin(), cells_.end(), BiquadCell<T>{});
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status Biquad<T>::setCoefficients(const BiquadCoefficients& value) noexcept {
    return coefficients_.setCoefficients(value);
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status Biquad<T>::process(AudioBlock<const T> input, AudioBlock<T> output) noexcept {
    CYDSP_INSIGHT_SCOPE("CyDSP.Biquad.process");
    if (!prepared_)
        return Status::not_prepared;
    const auto status = validateProcessBlocks(spec_, input, output);
    if (status != Status::ok)
        return status;
    // Local copies stay in registers: the output could otherwise alias them.
    const auto coefficients = coefficients_;
    for (std::size_t ch = 0; ch < spec_.channels; ++ch) {
        auto cell = cells_[ch];
        auto source = input.channel(ch);
        auto destination = output.channel(ch);
        for (std::size_t i = 0; i < source.size(); ++i)
            destination[i] = cell.next(coefficients, source[i]);
        cells_[ch] = cell;
    }
    return Status::ok;
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status Biquad<T>::saveState(std::size_t channel, BiquadState& state) const noexcept {
    if (!prepared_)
        return Status::not_prepared;
    if (channel >= cells_.size())
        return Status::channel_mismatch;
    state = cells_[channel].saveState();
    return Status::ok;
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status Biquad<T>::restoreState(std::size_t channel, const BiquadState& state) noexcept {
    if (!prepared_)
        return Status::not_prepared;
    if (channel >= cells_.size())
        return Status::channel_mismatch;
    return cells_[channel].restoreState(state);
}
template class Biquad<float>;
template class Biquad<double>;
} // namespace cydsp
