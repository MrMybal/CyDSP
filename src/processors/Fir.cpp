#include "cydsp/processors/Fir.h"
#include "detail/CheckedSize.h"
#include "detail/VectorTable.h"
#include <algorithm>
#include <new>
#include <stdexcept>
namespace cydsp {
namespace {
constexpr std::size_t tileFrames = 64, groupFrames = 16;
} // namespace
template <Sample T>
    requires(!std::is_const_v<T>)
void Fir<T>::swap(Fir& other) noexcept {
    std::swap(spec_, other.spec_);
    std::swap(ops_, other.ops_);
    coefficients_.swap(other.coefficients_);
    history_.swap(other.history_);
    std::swap(line_, other.line_);
    std::swap(write_, other.write_);
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status Fir<T>::prepare(const ProcessSpec& spec, std::span<const T> coefficients,
                       CpuBackend backend) noexcept {
    if (!spec.isValid())
        return Status::invalid_spec;
    if (coefficients.empty() || coefficients.size() > 65536)
        return Status::invalid_argument;
    for (const auto value : coefficients)
        if (!isFinite(value))
            return Status::invalid_argument;
    std::size_t historySize{};
    const auto line = 2 * coefficients.size() + tileFrames;
    if (!detail::checkedMultiply(line, spec.channels, historySize))
        return Status::invalid_spec;
    Fir next;
    const auto status = VectorOps::create(backend, next.ops_);
    if (status != Status::ok)
        return status;
    try {
        next.coefficients_.assign(coefficients.rbegin(), coefficients.rend());
        next.history_.resize(historySize);
    } catch (const std::bad_alloc&) {
        return Status::allocation_failed;
    } catch (const std::length_error&) {
        return Status::invalid_spec;
    }
    next.spec_ = spec;
    next.line_ = line;
    next.write_ = coefficients.size() - 1;
    swap(next);
    return Status::ok;
}
template <Sample T>
    requires(!std::is_const_v<T>)
void Fir<T>::reset() noexcept {
    std::fill(history_.begin(), history_.end(), T{});
    write_ = coefficients_.empty() ? 0 : coefficients_.size() - 1;
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status Fir<T>::process(AudioBlock<const T> input, AudioBlock<T> output) noexcept {
    const auto count = taps();
    if (!count)
        return Status::not_prepared;
    const auto status = validateProcessBlocks(spec_, input, output);
    if (status != Status::ok)
        return status;
    const auto& kernels = detail::VectorAccess::kernels<T>(ops_);
    const auto past = count - 1;
    for (std::size_t offset = 0; offset < input.frames();) {
        const auto frames = std::min(tileFrames, input.frames() - offset);
        if (write_ + frames > line_) {
            for (std::size_t ch = 0; ch < spec_.channels; ++ch) {
                auto* line = history_.data() + ch * line_;
                std::copy(line + write_ - past, line + write_, line);
            }
            write_ = past;
        }
        const auto grouped = kernels.firHead ? frames - frames % groupFrames : 0;
        for (std::size_t ch = 0; ch < spec_.channels; ++ch) {
            auto* line = history_.data() + ch * line_;
            const T* source = input.channel(ch).data() + offset;
            T* destination = output.channel(ch).data() + offset;
            // The tile is captured before any output: input and output may be the same.
            kernels.copy(source, line + write_, frames);
            const T* window = line + write_ - past;
            if (grouped) {
                kernels.fill(destination, grouped, T{});
                kernels.firHead(window, coefficients_.data(), destination, grouped, count);
            }
            for (std::size_t i = grouped; i < frames; ++i)
                destination[i] = kernels.dot(window + i, coefficients_.data(), count);
        }
        write_ += frames;
        offset += frames;
    }
    return Status::ok;
}
template class Fir<float>;
template class Fir<double>;
} // namespace cydsp
