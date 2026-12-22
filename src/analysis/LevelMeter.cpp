#include "cydsp/analysis/LevelMeter.h"
#include "detail/Analysis.h"
#include <algorithm>
#include <cstdint>
#include <vector>
namespace cydsp {
double ChannelLevels::peakDbfs() const noexcept {
    return detail::amplitudeDb(peak);
}
double ChannelLevels::rmsDbfs() const noexcept {
    return detail::amplitudeDb(rms);
}
double ChannelLevels::crestFactorDb() const noexcept {
    return rms > 0 ? 20 * std::log10(peak / rms) : 0;
}
template <Sample T> struct LevelMeter<T>::State {
    ProcessSpec spec;
    std::size_t window = 0, head = 0, filled = 0;
    std::uint64_t clock = 0;
    std::vector<double> history, held, peaks;
    std::vector<detail::SlidingSum> sum, squares;
    std::vector<std::uint64_t> times;
    std::vector<std::size_t> read, count;
    detail::SlidingSum cross;
};
template <Sample T> LevelMeter<T>::LevelMeter() = default;
template <Sample T> LevelMeter<T>::~LevelMeter() = default;
template <Sample T> LevelMeter<T>::LevelMeter(LevelMeter&&) noexcept = default;
template <Sample T> LevelMeter<T>& LevelMeter<T>::operator=(LevelMeter&&) noexcept = default;
template <Sample T>
Status LevelMeter<T>::prepare(const ProcessSpec& spec, std::size_t window) noexcept {
    if (!detail::validAnalysisSpec(spec) || !window || window > (1u << 20))
        return Status::invalid_spec;
    try {
        auto n = std::make_unique<State>();
        n->spec = spec;
        n->window = window;
        n->history.resize(window * spec.channels);
        n->peaks.resize(window * spec.channels);
        n->times.resize(window * spec.channels);
        n->sum.resize(spec.channels);
        n->squares.resize(spec.channels);
        n->held.resize(spec.channels);
        n->read.resize(spec.channels);
        n->count.resize(spec.channels);
        state_.swap(n);
        return Status::ok;
    } catch (...) {
        return Status::allocation_failed;
    }
}
template <Sample T> Status LevelMeter<T>::process(AudioBlock<const T> in) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    auto status = detail::validateAnalysis(s.spec, in);
    if (status != Status::ok)
        return status;
    // Queue indices stay below twice the window: wrap by comparison.
    const auto wrap = [window = s.window](std::size_t at) noexcept {
        return at >= window ? at - window : at;
    };
    for (std::size_t at = 0; at < in.frames();) {
        // Up to the end of the ring, with the running state of each channel in registers.
        const auto frames = std::min(in.frames() - at, s.window - s.head);
        if (in.channels() >= 2) {
            const T *left = in.channel(0).data() + at, *right = in.channel(1).data() + at;
            const double *oldLeft = s.history.data() + s.head, *oldRight = oldLeft + s.window;
            auto cross = s.cross;
            for (std::size_t i = 0; i < frames; ++i)
                cross.add(double(left[i]) * double(right[i]), oldLeft[i] * oldRight[i]);
            s.cross = cross;
        }
        for (std::size_t ch = 0; ch < in.channels(); ++ch) {
            const auto base = ch * s.window;
            const T* input = in.channel(ch).data() + at;
            double *history = s.history.data() + base + s.head, *peaks = s.peaks.data() + base;
            auto* times = s.times.data() + base;
            auto sum = s.sum[ch], squares = s.squares[ch];
            auto held = s.held[ch];
            auto read = s.read[ch], count = s.count[ch];
            for (std::size_t i = 0; i < frames; ++i) {
                const double x = double(input[i]), old = history[i];
                const auto clock = s.clock + i;
                sum.add(x, old);
                squares.add(x * x, old * old);
                history[i] = x;
                const double magnitude = std::abs(x);
                held = std::max(held, magnitude);
                while (count && clock - times[read] >= s.window) {
                    read = wrap(read + 1);
                    --count;
                }
                while (count && peaks[wrap(read + count - 1)] <= magnitude)
                    --count;
                const auto write = wrap(read + count);
                peaks[write] = magnitude;
                times[write] = clock;
                ++count;
            }
            s.sum[ch] = sum;
            s.squares[ch] = squares;
            s.held[ch] = held;
            s.read[ch] = read;
            s.count[ch] = count;
        }
        at += frames;
        s.clock += frames;
        s.filled = std::min(s.filled + frames, s.window);
        s.head += frames;
        if (s.head == s.window) {
            s.head = 0;
            s.cross.restart();
            for (std::size_t ch = 0; ch < in.channels(); ++ch) {
                s.sum[ch].restart();
                s.squares[ch].restart();
            }
        }
    }
    return Status::ok;
}
template <Sample T> void LevelMeter<T>::reset() noexcept {
    if (!state_)
        return;
    auto& s = *state_;
    s.head = s.filled = 0;
    s.clock = 0;
    s.cross = {};
    for (auto* data : {&s.history, &s.held})
        std::fill(data->begin(), data->end(), 0.);
    std::fill(s.sum.begin(), s.sum.end(), detail::SlidingSum{});
    std::fill(s.squares.begin(), s.squares.end(), detail::SlidingSum{});
    std::fill(s.read.begin(), s.read.end(), 0);
    std::fill(s.count.begin(), s.count.end(), 0);
}
template <Sample T> ChannelLevels LevelMeter<T>::levels(std::size_t ch) const noexcept {
    if (!state_ || ch >= state_->spec.channels || !state_->filled)
        return {};
    const auto& s = *state_;
    return {s.peaks[ch * s.window + s.read[ch]],
            std::sqrt(std::max(0., s.squares[ch].value()) / double(s.filled)),
            s.sum[ch].value() / double(s.filled), s.held[ch]};
}
template <Sample T> double LevelMeter<T>::stereoCorrelation() const noexcept {
    if (!state_ || state_->spec.channels < 2)
        return 0;
    const auto& s = *state_;
    const double denominator = std::sqrt(std::max(0., s.squares[0].value())) *
                               std::sqrt(std::max(0., s.squares[1].value()));
    return denominator > 0 ? std::clamp(s.cross.value() / denominator, -1., 1.) : 0;
}
template <Sample T> std::size_t LevelMeter<T>::windowFrames() const noexcept {
    return state_ ? state_->window : 0;
}
template class LevelMeter<float>;
template class LevelMeter<double>;
} // namespace cydsp
