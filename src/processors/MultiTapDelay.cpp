#include "cydsp/processors/MultiTapDelay.h"
#include "cydsp/math/VectorOps.h"
#include "detail/Analysis.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
namespace cydsp {
namespace {
constexpr std::size_t tileFrames = 64;
// A tap reads up to three samples around its integer delay. That many extra samples plus one
// tile are mirrored after the ring, so every tap reads one contiguous window.
constexpr std::size_t reach = 3, mirrorFrames = tileFrames + reach;
} // namespace
template <Sample T> struct MultiTapDelay<T>::State {
    ProcessSpec spec;
    std::size_t outputs = 0, maximum = 0, total = 0, remaining = 0, oldCount = 0, count = 0;
    std::size_t capacity = 0, head = 0;
    std::vector<T> ring; // one line of capacity + mirrorFrames samples per input channel
    VectorOps ops;
    std::vector<DelayTap> from, to;
    void write(AudioBlock<const T> in, std::size_t offset, std::size_t frames) noexcept {
        for (std::size_t ch = 0; ch < in.channels(); ++ch) {
            const T* source = in.channel(ch).data() + offset;
            T* line = ring.data() + ch * (capacity + mirrorFrames);
            for (std::size_t i = 0; i < frames; ++i) {
                const auto position = head + i < capacity ? head + i : head + i - capacity;
                line[position] = source[i];
                if (position < mirrorFrames)
                    line[position + capacity] = source[i];
            }
        }
    }
    // Same interpolation and accumulation order per frame as reading the taps one by one.
    template <class Weight>
    void render(const DelayTap& tap, T* out, std::size_t count, Weight weight) const noexcept {
        static constexpr std::array<T, tileFrames> future{};
        const auto whole = std::size_t(tap.delayFrames);
        const double t = tap.delayFrames - double(whole), gain = tap.gain;
        const auto start = head + capacity - whole - 2;
        const T* d = ring.data() + tap.inputChannel * (capacity + mirrorFrames) +
                     (start >= capacity ? start - capacity : start);
        const T *c = d + 1, *b = d + 2, *a = whole ? d + 3 : future.data();
        const auto add = [&](auto value) noexcept {
            for (std::size_t i = 0; i < count; ++i)
                out[i] += T(weight(double(T(value(i))) * gain, i));
        };
        switch (tap.interpolation) {
        case HistoryInterpolation::nearest: {
            const T* nearest = t >= .5 ? c : b;
            add([=](std::size_t i) { return double(nearest[i]); });
            break;
        }
        case HistoryInterpolation::linear:
            add([=](std::size_t i) {
                const double newer = b[i], older = c[i];
                return newer + (older - newer) * t;
            });
            break;
        case HistoryInterpolation::lagrange3: {
            const double wa = -t * (t - 1) * (t - 2) / 6, wb = (t + 1) * (t - 1) * (t - 2) / 2,
                         wc = -(t + 1) * t * (t - 2) / 2, wd = (t + 1) * t * (t - 1) / 6;
            add([=](std::size_t i) {
                return wa * double(a[i]) + wb * double(b[i]) + wc * double(c[i]) +
                       wd * double(d[i]);
            });
            break;
        }
        case HistoryInterpolation::catmullRom:
            add([=](std::size_t i) {
                const double p = a[i], q = b[i], r = c[i], s = d[i];
                return q +
                       .5 * t *
                           (r - p + t * (2 * p - 5 * q + 4 * r - s + t * (3 * (q - r) + s - p)));
            });
            break;
        }
    }
};
template <Sample T> MultiTapDelay<T>::MultiTapDelay() = default;
template <Sample T> MultiTapDelay<T>::~MultiTapDelay() = default;
template <Sample T> MultiTapDelay<T>::MultiTapDelay(MultiTapDelay&&) noexcept = default;
template <Sample T>
MultiTapDelay<T>& MultiTapDelay<T>::operator=(MultiTapDelay&&) noexcept = default;
template <Sample T>
Status MultiTapDelay<T>::prepare(const ProcessSpec& spec, std::size_t outputs, std::size_t maximum,
                                 std::size_t taps, CpuBackend backend) noexcept {
    if (!detail::validAnalysisSpec(spec) || !outputs || outputs > 64 || maximum > (1u << 24) - 4 ||
        (maximum + 4) * spec.channels > (1u << 27) || !taps || taps > 4096)
        return Status::invalid_spec;
    try {
        auto n = std::make_unique<State>();
        n->spec = spec;
        n->outputs = outputs;
        n->maximum = maximum;
        n->from.resize(taps);
        n->to.resize(taps);
        auto s = VectorOps::create(backend, n->ops);
        if (s != Status::ok)
            return s;
        n->capacity = maximum + 4 + tileFrames;
        n->ring.resize(spec.channels * (n->capacity + mirrorFrames));
        state_.swap(n);
        return Status::ok;
    } catch (...) {
        return Status::allocation_failed;
    }
}
template <Sample T>
Status MultiTapDelay<T>::setTaps(std::span<const DelayTap> taps, std::size_t transition) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    if (taps.size() > s.to.size() || transition > (1u << 30))
        return Status::invalid_argument;
    for (const auto& t : taps)
        if (t.inputChannel >= s.spec.channels || t.outputChannel >= s.outputs ||
            !isFinite(t.delayFrames) || t.delayFrames < 0 || t.delayFrames > double(s.maximum) ||
            !isFinite(t.gain) || std::abs(t.gain) > 64 ||
            unsigned(t.interpolation) > unsigned(HistoryInterpolation::catmullRom))
            return Status::invalid_argument;
    if (s.remaining)
        return Status::transition_in_progress;
    std::copy_n(s.to.begin(), s.count, s.from.begin());
    s.oldCount = s.count;
    std::copy(taps.begin(), taps.end(), s.to.begin());
    s.count = taps.size();
    s.total = s.remaining = transition;
    return Status::ok;
}
template <Sample T>
Status MultiTapDelay<T>::process(AudioBlock<const T> in, AudioBlock<T> out) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    auto status = detail::validateAnalysis(s.spec, in);
    if (status != Status::ok)
        return status;
    if (!out.isValid() || out.frames() != in.frames())
        return Status::invalid_argument;
    if (out.channels() != s.outputs)
        return Status::channel_mismatch;
    status = validateDisjointBlocks(in, out);
    if (status != Status::ok)
        return status;
    for (std::size_t ch = 0; ch < out.channels(); ++ch)
        s.ops.fill(out.channel(ch), T{});
    std::array<double, tileFrames> mix;
    for (std::size_t offset = 0; offset < in.frames();) {
        auto count = std::min(tileFrames, in.frames() - offset);
        if (s.remaining)
            count = std::min(count, s.remaining);
        s.write(in, offset, count);
        const auto target = [&](const DelayTap& tap) noexcept {
            return out.channel(tap.outputChannel).data() + offset;
        };
        if (s.remaining) {
            for (std::size_t i = 0; i < count; ++i)
                mix[i] = double(s.total - s.remaining + i + 1) / double(s.total);
            for (std::size_t j = 0; j < s.oldCount; ++j)
                s.render(s.from[j], target(s.from[j]), count,
                         [&](double v, std::size_t i) { return v * (1 - mix[i]); });
            for (std::size_t j = 0; j < s.count; ++j)
                s.render(s.to[j], target(s.to[j]), count,
                         [&](double v, std::size_t i) { return v * mix[i]; });
            s.remaining -= count;
        } else
            for (std::size_t j = 0; j < s.count; ++j)
                s.render(s.to[j], target(s.to[j]), count, [](double v, std::size_t) { return v; });
        s.head += count;
        if (s.head >= s.capacity)
            s.head -= s.capacity;
        offset += count;
    }
    return Status::ok;
}
template <Sample T> void MultiTapDelay<T>::reset() noexcept {
    if (state_) {
        std::fill(state_->ring.begin(), state_->ring.end(), T{});
        state_->head = 0;
        state_->remaining = 0;
    }
}
template <Sample T> std::size_t MultiTapDelay<T>::transitionRemainingFrames() const noexcept {
    return state_ ? state_->remaining : 0;
}
template <Sample T> std::size_t MultiTapDelay<T>::tailFrames() const noexcept {
    return state_ ? state_->maximum + 2 : 0;
}
template class MultiTapDelay<float>;
template class MultiTapDelay<double>;
} // namespace cydsp
