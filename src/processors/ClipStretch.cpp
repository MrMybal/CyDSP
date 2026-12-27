// The two algorithms come from CyDaw's time stretcher, by the same author, relicensed as MIT.
#include "cydsp/processors/ClipStretch.h"
#include "cydsp/core/AudioBuffer.h"
#include "cydsp/processors/RealFft.h"
#include "detail/Analysis.h"
#include "detail/MovingSinc.h"
#include "detail/VectorTable.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <complex>
#include <numbers>
#include <utility>
namespace cydsp {
namespace {
constexpr double farthest = 0x1p52;
std::int64_t floorDivide(std::int64_t value, std::int64_t by) noexcept {
    return value / by - (value % by != 0 && value < 0 ? 1 : 0);
}
} // namespace
Status StretchAnchors::prepare(std::span<const StretchAnchor> anchors) noexcept {
    if (anchors.size() < 2)
        return Status::invalid_argument;
    for (std::size_t i = 0; i < anchors.size(); ++i) {
        const auto& a = anchors[i];
        for (const auto value : {a.outputFrame, a.sourceFrame, a.pitchSemitones})
            if (!isFinite(value) || std::abs(value) > farthest)
                return Status::invalid_argument;
        if (i && (a.outputFrame <= anchors[i - 1].outputFrame ||
                  a.sourceFrame < anchors[i - 1].sourceFrame))
            return Status::invalid_argument;
    }
    try {
        anchors_.assign(anchors.begin(), anchors.end());
        return Status::ok;
    } catch (...) {
        return Status::allocation_failed;
    }
}
StretchPoint StretchAnchors::at(double frame) const noexcept {
    if (anchors_.empty())
        return {};
    const auto after = std::upper_bound(
        anchors_.begin(), anchors_.end(), frame,
        [](double value, const StretchAnchor& anchor) { return value < anchor.outputFrame; });
    const auto index = std::clamp<std::ptrdiff_t>(after - anchors_.begin() - 1, 0,
                                                  std::ptrdiff_t(anchors_.size()) - 2);
    const auto &a = anchors_[std::size_t(index)], &b = anchors_[std::size_t(index) + 1];
    const auto t = (frame - a.outputFrame) / (b.outputFrame - a.outputFrame);
    return {a.sourceFrame + (b.sourceFrame - a.sourceFrame) * t,
            a.pitchSemitones + (b.pitchSemitones - a.pitchSemitones) * std::clamp(t, 0., 1.)};
}
StretchTimeline StretchAnchors::timeline() const noexcept {
    return {this, [](const void* context, double frame) noexcept {
                return static_cast<const StretchAnchors*>(context)->at(frame);
            }};
}
// The stretched sound is made first, at the pitch of the source and lasting pitch times longer
// than the output; the output reads it through a sinc, faster or slower as the pitch asks.
// `x` below counts its frames, 0 at the output frame that prime() was given.
template <Sample T>
    requires(!std::is_const_v<T>)
struct ClipStretch<T>::State {
    // The pitch and the way through the source are read every knot, on a grid that starts with
    // prime(): the output does not depend on the block sizes.
    static constexpr std::size_t knotFrames = 64;
    struct Knot {
        double x = 0, source = 0, ratio = 1;
    };
    struct Slice {
        std::int64_t source = 0, at = 0;
    };
    ProcessSpec spec;
    ClipStretchConfig config;
    std::size_t maximumOutput = 0, past = 0, latency = 0, lookahead = 0, sourceLookahead = 0,
                retained = 0;
    double slowestRatio = 1, fastestRatio = 1, horizon = 0;
    VectorOps ops;
    detail::MovingSinc<T> sinc;
    std::vector<T> weights;
    std::int64_t lead = 0; // Frames of stretched sound made before x = 0.

    bool primed = false;
    std::uint64_t outputOrigin = 0, output = 0; // output counts from outputOrigin.
    // The last source frames given, at their position modulo the size.
    AudioBuffer<T> source;
    std::size_t sourceMask = 0;
    std::int64_t sourceBegin = 0, sourceEnd = 0;
    std::vector<Knot> knots; // A ring too, knot i at i modulo the size.
    std::size_t knotEnd = 0, knotCursor = 0;
    // The stretched sound from frame `base`, final before `complete`.
    AudioBuffer<T> stretched;
    std::int64_t base = 0, complete = 0;
    std::array<T, 64> lastHeard{}, fadeFrom{};
    std::size_t fadeLeft = 0;

    // texture
    std::size_t window = 0, hop = 0;
    RealFft<T> fft;
    std::vector<T> shape, samples;
    std::vector<std::complex<T>> spectrum, turns;
    std::vector<std::uint16_t> chosenTurns;
    double textureGain = 1;
    std::int64_t nextWindow = 0;
    std::uint32_t random = 0;
    double earliestCentre = 0;

    // beats
    std::size_t shortest = 0, firstShortest = 0, longest = 0, held = 0, heldLimit = 0, preroll = 0,
                fadeOut = 0, across = 0, alignWindow = 0, alignReach = 0;
    std::vector<T> scan, scanChannel;
    std::vector<double> scanEnergy;
    Slice current, previous, next;
    bool crossfading = false, contiguous = false, firstSlice = false;
    double likeness = 0, nextLikeness = 0; // Of the slices on both sides of a cut, 0 to 1.
    bool nextFound = false, nextPlaced = false, nextIsAttack = false;
    double nextCut = 0;

    [[nodiscard]] const detail::Kernels<T>& kernels() const noexcept {
        return detail::VectorAccess::kernels<T>(ops);
    }
    [[nodiscard]] bool beats() const noexcept {
        return config.mode == ClipStretchMode::beats;
    }
    [[nodiscard]] static double cutoff(double ratio) noexcept {
        return .97 / std::max(1., ratio);
    }

    // ---- Source and timeline
    void store(AudioBlock<const T> block) noexcept {
        const auto size = sourceMask + 1;
        for (std::size_t ch = 0; ch < spec.channels; ++ch) {
            const auto* in = block.channel(ch).data();
            auto* ring = source.block().channel(ch).data();
            for (std::size_t done = 0; done < block.frames();) {
                const auto at = std::size_t(sourceEnd + std::int64_t(done)) & sourceMask;
                const auto count = std::min(block.frames() - done, size - at);
                kernels().copy(in + done, ring + at, count);
                done += count;
            }
        }
        sourceEnd += std::int64_t(block.frames());
        sourceBegin = std::max(sourceBegin, sourceEnd - std::int64_t(size));
    }
    // Silence where the source is not known.
    void load(std::size_t channel, std::int64_t first, T* into, std::size_t count) const noexcept {
        const auto last = first + std::int64_t(count);
        const auto from = std::clamp(sourceBegin, first, last),
                   to = std::clamp(sourceEnd, from, last);
        std::fill(into, into + (from - first), T{});
        std::fill(into + (to - first), into + count, T{});
        const auto* ring = source.block().channel(channel).data();
        for (auto done = from; done < to;) {
            const auto at = std::size_t(done) & sourceMask;
            const auto piece = std::min(std::size_t(to - done), sourceMask + 1 - at);
            kernels().copy(ring + at, into + (done - first), piece);
            done += std::int64_t(piece);
        }
    }
    [[nodiscard]] Knot& knot(std::uint64_t index) noexcept {
        return knots[std::size_t(index) & (knots.size() - 1)];
    }
    [[nodiscard]] StretchPoint point(const StretchTimeline& timeline, double frame) const noexcept {
        return timeline.at(timeline.context, double(outputOrigin) + frame);
    }
    [[nodiscard]] bool pushKnot(const StretchTimeline& timeline) noexcept {
        const auto read = point(timeline, double(knotEnd * knotFrames));
        if (!isFinite(read.sourceFrame) || std::abs(read.sourceFrame) > farthest ||
            !isFinite(read.pitchSemitones) ||
            std::abs(read.pitchSemitones) > config.maximumPitchSemitones)
            return false;
        Knot added{0, read.sourceFrame, std::exp2(read.pitchSemitones / 12)};
        if (knotEnd) {
            const auto& before = knot(knotEnd - 1);
            if (added.source < before.source)
                return false;
            added.x = before.x + double(knotFrames) * .5 * (before.ratio + added.ratio);
        }
        knot(knotEnd++) = added;
        return true;
    }
    // Knots for `frames` more output frames and the horizon after them.
    [[nodiscard]] bool extendKnots(const StretchTimeline& timeline, std::size_t frames) noexcept {
        const auto last = (output + frames + knotFrames - 1) / knotFrames;
        while (knotEnd <= last)
            if (!pushKnot(timeline))
                return false;
        const auto end = knot(last).x + horizon;
        while (knot(knotEnd - 1).x < end)
            if (!pushKnot(timeline))
                return false;
        return true;
    }
    // The knot before x, for positions that never go back and that the output has not passed. The
    // ring no longer holds the knots before the output.
    [[nodiscard]] std::size_t knotBefore(double x) noexcept {
        knotCursor = std::max(knotCursor, std::size_t(output / knotFrames));
        while (knotCursor + 2 < knotEnd && knot(knotCursor + 1).x <= x)
            ++knotCursor;
        return knotCursor;
    }
    // The source frame at x; before 0, the first speed goes on.
    [[nodiscard]] double sourceAt(const StretchTimeline& timeline, double x) noexcept {
        if (x < 0)
            return point(timeline, x / knot(0).ratio).sourceFrame;
        const auto index = knotBefore(x);
        const auto &a = knot(index), &b = knot(index + 1);
        const auto part = std::min(1., (x - a.x) / (b.x - a.x));
        return point(timeline, (double(index) + part) * double(knotFrames)).sourceFrame;
    }
    // The first x after `from` where the source reaches a frame, if the knots go that far.
    [[nodiscard]] bool landing(const StretchTimeline& timeline, double frame, double from,
                               double& x) noexcept {
        auto index = knotBefore(std::max(0., from));
        while (index + 1 < knotEnd && knot(index + 1).source < frame)
            ++index;
        if (index + 1 >= knotEnd)
            return false;
        double low = 0, high = 1;
        for (int i = 0; i < 24; ++i) {
            const auto middle = .5 * (low + high);
            const auto reached = point(timeline, (double(index) + middle) * double(knotFrames));
            (reached.sourceFrame < frame ? low : high) = middle;
        }
        const auto &a = knot(index), &b = knot(index + 1);
        x = a.x + (b.x - a.x) * high;
        return true;
    }

    // ---- Texture
    void addWindow(const StretchTimeline& timeline) noexcept {
        const auto centre = nextWindow * std::int64_t(hop), half = std::int64_t(window / 2);
        const auto middle = std::max(earliestCentre, sourceAt(timeline, double(centre)));
        const auto first = std::int64_t(std::llround(middle)) - half;
        // The same turn for every channel keeps their phase differences.
        for (std::size_t bin = 0; bin <= window / 2; ++bin) {
            random ^= random << 13;
            random ^= random >> 17;
            random ^= random << 5;
            chosenTurns[bin] = std::uint16_t(random >> 8 & (turns.size() - 1));
        }
        const auto gain = T(textureGain);
        for (std::size_t ch = 0; ch < spec.channels; ++ch) {
            load(ch, first, samples.data(), window);
            kernels().multiply(samples.data(), shape.data(), samples.data(), window);
            (void)fft.forward(samples, spectrum);
            for (std::size_t bin = 1; bin < window / 2; ++bin) {
                const auto a = spectrum[bin], b = turns[chosenTurns[bin]];
                spectrum[bin] = {a.real() * b.real() - a.imag() * b.imag(),
                                 a.real() * b.imag() + a.imag() * b.real()};
            }
            for (const auto bin : {std::size_t{0}, window / 2})
                if (chosenTurns[bin] & 1)
                    spectrum[bin] = -spectrum[bin];
            (void)fft.inverse(spectrum, samples);
            kernels().multiply(samples.data(), shape.data(), samples.data(), window);
            kernels().addScaled(samples.data(),
                                stretched.block().channel(ch).data() + (centre - half - base),
                                window, gain);
        }
        ++nextWindow;
        complete = nextWindow * std::int64_t(hop) - half;
    }

    // ---- Beats
    // Every channel added up; or, when they cancel each other out, the odd ones taken away.
    void mix(std::int64_t first, std::size_t count, T* into, int& opposed) noexcept {
        const auto channels = spec.channels;
        if (opposed < 0) {
            double energy = 0, summed = 0;
            std::fill(into, into + count, T{});
            for (std::size_t ch = 0; ch < channels; ++ch) {
                load(ch, first, scanChannel.data(), count);
                energy += double(kernels().dot(scanChannel.data(), scanChannel.data(), count));
                kernels().addScaled(scanChannel.data(), into, count, T{1});
            }
            summed = double(kernels().dot(into, into, count));
            opposed = channels > 1 && summed < .1 * energy;
            if (!opposed)
                return;
        }
        std::fill(into, into + count, T{});
        for (std::size_t ch = 0; ch < channels; ++ch) {
            load(ch, first, scanChannel.data(), count);
            kernels().addScaled(scanChannel.data(), into, count, opposed && ch % 2 ? T{-1} : T{1});
        }
    }
    // The next attack after the current slice starts; or a mere cut, when none comes soon.
    void findNext() noexcept {
        constexpr std::size_t frame = 128, before = 4;
        const auto earliest = current.source + std::int64_t(firstSlice ? firstShortest : shortest);
        const auto latest = current.source + std::int64_t(longest);
        const auto start = earliest - std::int64_t(before * frame);
        const auto frames = std::size_t(latest - start) / frame + 1;
        int opposed = -1;
        mix(start, frames * frame, scan.data(), opposed);
        for (std::size_t f = 0; f < frames; ++f) {
            const auto* data = scan.data() + f * frame;
            double sum = 0;
            for (std::size_t i = 1; i < frame; ++i) {
                const auto change = double(data[i]) - double(data[i - 1]);
                sum += change * change;
            }
            scanEnergy[f] = sum;
        }
        nextFound = true;
        nextPlaced = false;
        nextIsAttack = false;
        nextCut = double(current.source + std::int64_t(held));
        for (auto f = before; f < frames; ++f) {
            const auto quiet = .25 * (scanEnergy[f - 1] + scanEnergy[f - 2] + scanEnergy[f - 3] +
                                      scanEnergy[f - 4]);
            if (scanEnergy[f] <= 4 * quiet + 1e-5)
                continue;
            // Its first sample past a tenth of the peak.
            const auto* data = scan.data() + f * frame;
            T peak{};
            for (std::size_t i = 0; i < frame; ++i)
                peak = std::max(peak, std::abs(data[i]));
            std::size_t first = 0;
            while (first + 1 < frame && std::abs(data[first]) < peak * T(.1))
                ++first;
            nextIsAttack = true;
            nextCut = double(std::max(earliest + std::int64_t(preroll),
                                      start + std::int64_t(f * frame + first)));
            return;
        }
    }
    // Where, near `nominal`, the source best goes on from the sound at `continuing`.
    [[nodiscard]] std::int64_t aligned(std::int64_t continuing, std::int64_t nominal) noexcept {
        nextLikeness = 0;
        int opposed = -1;
        auto* going = scan.data();
        auto* around = scan.data() + alignWindow;
        const auto width = alignWindow + 2 * alignReach;
        mix(continuing, alignWindow, going, opposed);
        const auto energy = double(kernels().dot(going, going, alignWindow));
        if (energy < 1e-9)
            return nominal;
        const auto first = nominal - std::int64_t(alignReach);
        mix(first, width, around, opposed);
        double power = double(kernels().dot(around, around, alignWindow)), best = -1e30;
        std::size_t chosen = alignReach;
        for (std::size_t shift = 0; shift <= 2 * alignReach; ++shift) {
            const auto alike = double(kernels().dot(going, around + shift, alignWindow)) /
                               std::sqrt(energy * std::max(1e-12, power));
            // Of equal places, the nearest: a held note keeps its time.
            const auto away = std::abs(double(shift) - double(alignReach)) / double(alignReach);
            if (alike - .01 * away > best) {
                best = alike - .01 * away;
                nextLikeness = std::clamp(alike, 0., 1.);
                chosen = shift;
            }
            if (shift < 2 * alignReach)
                power += double(around[shift + alignWindow]) * double(around[shift + alignWindow]) -
                         double(around[shift]) * double(around[shift]);
        }
        return first + std::int64_t(chosen);
    }
    void placeNext(const StretchTimeline& timeline) noexcept {
        double x = 0;
        auto found = landing(timeline, nextCut, double(complete), x);
        if (nextIsAttack) {
            if (!found)
                return;
            // The attack itself lands there, a little of what leads to it before.
            next.source = std::int64_t(nextCut) - std::int64_t(preroll);
            next.at = std::max(std::int64_t(std::llround(x)) - std::int64_t(preroll),
                               std::max(complete, current.at + 1));
        } else {
            // A held sound slowed down: the slice plays on, though not for ever.
            const auto limit = double(current.at + std::int64_t(heldLimit));
            if (!found || x > limit) {
                if (knot(knotEnd - 1).x < limit)
                    return;
                x = std::max(limit, double(complete));
                nextCut = sourceAt(timeline, x);
            }
            next.at = std::max(std::int64_t(std::llround(x)), std::max(complete, current.at + 1));
            next.source =
                aligned(current.source + (next.at - current.at), std::int64_t(std::floor(nextCut)));
        }
        nextPlaced = true;
    }
    void laySlices(const StretchTimeline& timeline, std::int64_t until) noexcept {
        while (complete < until) {
            if (!nextFound)
                findNext();
            if (!nextPlaced)
                placeNext(timeline);
            if (nextPlaced && complete >= next.at) {
                previous = current;
                // At its own speed the sound goes on untouched.
                contiguous = next.source - current.source == next.at - current.at;
                crossfading = !nextIsAttack && !contiguous;
                current = next;
                likeness = nextLikeness;
                nextFound = nextPlaced = firstSlice = false;
                continue;
            }
            const auto first = complete;
            const auto last = nextPlaced ? std::min(until, next.at) : until;
            // Before an attack, a slice slowed down stops with its own sound, faded out.
            const auto own = nextIsAttack ? current.at + std::int64_t(nextCut) -
                                                std::int64_t(preroll) - current.source
                                          : std::int64_t(1) << 62;
            const auto end = nextPlaced ? std::min(own, next.at) : own;
            const auto fades = nextIsAttack && !(nextPlaced && next.at == own);
            const auto played = std::clamp(end, first, last);
            const auto count = std::size_t(played - first);
            for (std::size_t ch = 0; ch < spec.channels; ++ch) {
                auto* into = stretched.block().channel(ch).data() + (first - base);
                load(ch, current.source + (first - current.at), into, count);
                if (!contiguous && !crossfading)
                    for (auto at = first;
                         at < std::min(played, current.at + std::int64_t(preroll) / 2); ++at)
                        into[at - first] *= T(at - current.at + 1) / T(preroll / 2 + 1);
                if (crossfading)
                    crossfade(ch, first, played, into);
                if (fades)
                    for (auto at = std::max(first, end - std::int64_t(fadeOut)); at < played; ++at)
                        into[at - first] *= T(end - at) / T(fadeOut + 1);
                std::fill(into + count, into + (last - first), T{});
            }
            complete = last;
        }
    }
    // The slice before goes on under this one's start. The gains keep the level of two sounds as
    // alike as these: added up when they are the same, in power when they have nothing in common.
    void crossfade(std::size_t channel, std::int64_t first, std::int64_t last, T* into) noexcept {
        const auto length = std::min(std::int64_t(across),
                                     nextPlaced ? next.at - current.at : std::int64_t(across));
        const auto end = std::min(last, current.at + length);
        if (first >= end)
            return;
        load(channel, previous.source + (first - previous.at), scanChannel.data(),
             std::size_t(end - first));
        for (auto at = first; at < end; ++at) {
            const auto angle = double(at - current.at) / double(length) * (std::numbers::pi / 2);
            const auto in = std::sin(angle), out = std::cos(angle),
                       level = 1 / std::sqrt(1 + 2 * likeness * in * out);
            auto& value = into[at - first];
            value = T(level *
                      (in * double(value) + out * double(scanChannel[std::size_t(at - first)])));
        }
    }

    // ---- Output
    void makeStretched(const StretchTimeline& timeline, std::int64_t from,
                       std::int64_t until) noexcept {
        const auto capacity = std::int64_t(stretched.block().frames());
        if (until + std::int64_t(window) + std::int64_t(hop) - base > capacity) {
            const auto drop = std::min(from, complete) - base;
            for (std::size_t ch = 0; ch < spec.channels; ++ch) {
                auto* data = stretched.block().channel(ch).data();
                std::copy(data + drop, data + capacity, data);
                std::fill(data + (capacity - drop), data + capacity, T{});
            }
            base += drop;
        }
        if (beats())
            laySlices(timeline, until);
        else
            while (complete < until)
                addWindow(timeline);
    }
    void render(const StretchTimeline& timeline, AudioBlock<T> out) noexcept {
        const auto& k = kernels();
        for (std::size_t done = 0; done < out.frames();) {
            const auto index = output / knotFrames, offset = output % knotFrames;
            const auto count = std::min(knotFrames - std::size_t(offset), out.frames() - done);
            const auto &a = knot(index), &b = knot(index + 1);
            const auto step = (b.x - a.x) / double(knotFrames);
            const auto first = a.x + step * double(offset);
            const auto whole = std::int64_t(std::floor(first));
            const auto reach = std::int64_t(weights.size() / 2) + 1;
            makeStretched(timeline, whole - reach,
                          std::int64_t(std::floor(a.x + step * double(offset + count))) + reach);
            if (step == 1 && first == double(whole))
                for (std::size_t ch = 0; ch < spec.channels; ++ch)
                    k.copy(stretched.block().channel(ch).data() + (whole - base),
                           out.channel(ch).data() + done, count);
            else {
                const auto from = cutoff(a.ratio),
                           change = (cutoff(b.ratio) - from) / double(knotFrames);
                for (std::size_t i = 0; i < count; ++i) {
                    const auto along = double(offset + i);
                    // Without `base`, whose moves depend on the blocks.
                    const auto range =
                        sinc.weights(a.x + step * along, from + change * along, weights.data());
                    for (std::size_t ch = 0; ch < spec.channels; ++ch)
                        out.channel(ch)[done + i] =
                            k.dot(stretched.block().channel(ch).data() + (range.first - base),
                                  weights.data(), range.count);
                }
            }
            done += count;
            output += count;
        }
        if (fadeLeft) {
            const auto count = std::min(fadeLeft, out.frames());
            for (std::size_t i = 0; i < count; ++i) {
                const auto old = T(fadeLeft - i) / T(config.transitionFrames + 1);
                for (std::size_t ch = 0; ch < spec.channels; ++ch) {
                    auto& value = out.channel(ch)[i];
                    value = value * (1 - old) + fadeFrom[ch] * old;
                }
            }
            fadeLeft -= count;
        }
        if (out.frames())
            for (std::size_t ch = 0; ch < spec.channels; ++ch)
                lastHeard[ch] = out.channel(ch)[out.frames() - 1];
    }
    // The oldest source frame still of use.
    [[nodiscard]] std::int64_t oldest() noexcept {
        if (beats())
            return std::min(current.source, crossfading ? previous.source + (complete - previous.at)
                                                        : current.source) -
                   1024;
        const auto centre = double(nextWindow * std::int64_t(hop));
        const auto from = centre < 0 ? earliestCentre : knot(knotBefore(centre)).source;
        return std::int64_t(std::floor(std::max(earliestCentre, from))) - std::int64_t(window / 2) -
               1;
    }
};
template <Sample T>
    requires(!std::is_const_v<T>)
ClipStretch<T>::ClipStretch() = default;
template <Sample T>
    requires(!std::is_const_v<T>)
ClipStretch<T>::~ClipStretch() = default;
template <Sample T>
    requires(!std::is_const_v<T>)
ClipStretch<T>::ClipStretch(ClipStretch&&) noexcept = default;
template <Sample T>
    requires(!std::is_const_v<T>)
ClipStretch<T>& ClipStretch<T>::operator=(ClipStretch&&) noexcept = default;
template <Sample T>
    requires(!std::is_const_v<T>)
Status ClipStretch<T>::prepare(const ProcessSpec& spec, std::size_t maximumOutput,
                               const ClipStretchConfig& config, CpuBackend backend) noexcept {
    if (!spec.isValid() || spec.sampleRate < 8000 || spec.sampleRate > 768000 ||
        spec.channels > 64 || spec.maxBlockFrames > (std::size_t{1} << 26) || !maximumOutput ||
        maximumOutput > 65536)
        return Status::invalid_spec;
    if (unsigned(config.mode) > unsigned(ClipStretchMode::texture) ||
        !(config.minimumSpeed >= 1. / 64 && config.minimumSpeed <= config.maximumSpeed &&
          config.maximumSpeed <= 64) ||
        !(config.maximumPitchSemitones >= 0 && config.maximumPitchSemitones <= 48) ||
        config.transitionFrames > 65536)
        return Status::invalid_argument;
    try {
        auto next = std::make_unique<State>();
        auto& s = *next;
        auto status = VectorOps::create(backend, s.ops);
        if (status != Status::ok)
            return status;
        s.spec = spec;
        s.config = config;
        s.maximumOutput = maximumOutput;
        s.fastestRatio = std::exp2(config.maximumPitchSemitones / 12);
        s.slowestRatio = 1 / s.fastestRatio;
        const auto frames = [&](double seconds) {
            return std::size_t(std::ceil(seconds * spec.sampleRate));
        };
        s.sinc.prepare();
        const auto slowestCutoff = State::cutoff(s.fastestRatio);
        s.weights.resize(detail::MovingSinc<T>::maximumWeights(slowestCutoff) + 1);
        const auto reach = s.weights.size() / 2 + 1;
        s.lead = std::int64_t(reach) + 2;
        double decided = 0; // Stretched frames that a decision needs ahead.
        if (s.beats()) {
            s.shortest = frames(.04);
            s.longest = frames(.5);
            s.held = frames(.1);
            s.heldLimit = frames(.4);
            s.preroll = std::max<std::size_t>(4, frames(.001));
            s.fadeOut = std::max<std::size_t>(16, frames(.004));
            s.across = s.alignWindow = frames(.01);
            s.alignReach = frames(.012);
            s.firstShortest = std::size_t(s.lead) + frames(.005);
            const auto scanned = s.longest + 5 * 128;
            s.scan.resize(std::max(scanned, 2 * s.alignWindow + 2 * s.alignReach));
            s.scanChannel.resize(s.scan.size());
            s.scanEnergy.resize(scanned / 128 + 1);
            decided = double(s.across + s.preroll + 2);
            s.sourceLookahead = s.longest + s.alignReach + 5 * 128;
            s.past = std::size_t(s.lead) + 1024;
            s.retained = s.sourceLookahead + 2048;
        } else {
            s.window = 512;
            while (s.window < 32768 && double(s.window) < spec.sampleRate * .17)
                s.window *= 2;
            s.hop = s.window / 4;
            status = s.fft.prepare(s.window, backend);
            if (status != Status::ok)
                return status;
            s.shape.resize(s.window);
            s.samples.resize(s.window);
            s.spectrum.resize(s.fft.bins());
            s.chosenTurns.resize(s.fft.bins());
            s.turns.resize(1024);
            double sum = 0;
            for (std::size_t i = 0; i < s.window; ++i) {
                const auto value =
                    .5 - .5 * std::cos(2 * std::numbers::pi * double(i) / double(s.window));
                s.shape[i] = T(value);
                sum += value * value;
            }
            for (std::size_t i = 0; i < s.turns.size(); ++i) {
                const auto angle = 2 * std::numbers::pi * double(i) / double(s.turns.size());
                s.turns[i] = {T(std::cos(angle)), T(std::sin(angle))};
            }
            // Windows with unrelated phases add up in power.
            s.textureGain = std::sqrt(double(s.window) * double(s.hop)) / sum;
            decided = double(s.window / 2 + s.hop);
            s.sourceLookahead = s.window / 2 + 2;
            s.past = s.window;
            s.retained = 2 * s.window;
        }
        s.horizon = double(reach) + decided + 2;
        s.lookahead = std::size_t(std::ceil(s.horizon / s.slowestRatio)) + 2 * State::knotFrames;
        s.latency = s.lookahead +
                    std::size_t(std::ceil(double(s.sourceLookahead + 2) / config.minimumSpeed));
        const auto kept = double(s.retained + s.past + s.sourceLookahead + spec.maxBlockFrames) +
                          double(s.latency + maximumOutput) * config.maximumSpeed;
        if (kept * double(spec.channels) > double(std::size_t{1} << 28))
            return Status::invalid_spec;
        const auto size = std::bit_ceil(std::size_t(kept));
        s.sourceMask = size - 1;
        status = s.source.resize(spec.channels, size);
        if (status != Status::ok)
            return status;
        s.knots.resize(std::bit_ceil((s.lookahead + maximumOutput) / State::knotFrames + 8));
        // Read again after each knot: room for the sound around it, twice, so that sliding it to
        // the front is rare.
        const auto held = 2 * reach + 2 * s.window + 2 * s.hop +
                          std::size_t(std::ceil(double(State::knotFrames) * s.fastestRatio)) + 64;
        status = s.stretched.resize(spec.channels, 2 * held + 2048);
        if (status != Status::ok)
            return status;
        state_ = std::move(next);
        return Status::ok;
    } catch (...) {
        return Status::allocation_failed;
    }
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status ClipStretch<T>::prime(AudioBlock<const T> history, const StretchTimeline& timeline,
                             std::uint64_t outputFirst) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    if (!history.isValid() || !timeline.at || double(outputFirst) > farthest ||
        history.frames() < s.past)
        return Status::invalid_argument;
    if (history.channels() != s.spec.channels)
        return Status::channel_mismatch;
    if (history.frames() > s.spec.maxBlockFrames)
        return Status::block_too_large;
    for (std::size_t ch = 0; ch < history.channels(); ++ch)
        if (!detail::boundedSamples(history.channel(ch)))
            return Status::invalid_argument;
    const auto start = timeline.at(timeline.context, double(outputFirst));
    if (!isFinite(start.sourceFrame) || std::abs(start.sourceFrame) > farthest ||
        !isFinite(start.pitchSemitones) ||
        std::abs(start.pitchSemitones) > s.config.maximumPitchSemitones)
        return Status::invalid_argument;
    const auto target = std::int64_t(std::floor(start.sourceFrame));
    s.outputOrigin = outputFirst;
    s.output = 0;
    s.knotEnd = s.knotCursor = 0;
    (void)s.pushKnot(timeline);
    s.sourceBegin = s.sourceEnd = target - std::int64_t(s.past);
    s.store(history);
    for (std::size_t ch = 0; ch < s.spec.channels; ++ch)
        s.ops.fill(s.stretched.block().channel(ch), T{});
    if (s.beats()) {
        s.current = {target - s.lead, -s.lead};
        s.nextFound = s.nextPlaced = s.crossfading = false;
        s.contiguous = s.firstSlice = true;
        s.base = s.complete = -s.lead;
    } else {
        const auto half = std::int64_t(s.window / 2);
        s.nextWindow = floorDivide(-s.lead - half, std::int64_t(s.hop)) + 1;
        s.base = s.complete = s.nextWindow * std::int64_t(s.hop) - half;
        s.earliestCentre = double(target - half);
        s.random = 0x9e3779b9u;
    }
    // A sound that starts there needs no fade.
    bool sounding = false;
    for (std::size_t ch = 0; ch < s.spec.channels; ++ch) {
        s.fadeFrom[ch] = s.primed ? s.lastHeard[ch] : T{};
        sounding = sounding || s.fadeFrom[ch] != T{};
        for (const auto sample : history.channel(ch).subspan(s.past - 32, 32))
            sounding = sounding || sample != T{};
    }
    s.fadeLeft = sounding ? s.config.transitionFrames : 0;
    s.primed = true;
    return Status::ok;
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status ClipStretch<T>::process(AudioBlock<const T> input, AudioBlock<T> output,
                               const StretchTimeline& timeline) noexcept {
    if (!state_ || !state_->primed)
        return Status::not_prepared;
    auto& s = *state_;
    if (!input.isValid() || !output.isValid() || !timeline.at)
        return Status::invalid_argument;
    if (input.channels() != s.spec.channels || output.channels() != s.spec.channels)
        return Status::channel_mismatch;
    if (input.frames() > s.spec.maxBlockFrames || output.frames() > s.maximumOutput)
        return Status::block_too_large;
    const auto overlap = validateDisjointBlocks<T>(input, output);
    if (overlap != Status::ok)
        return overlap;
    for (std::size_t ch = 0; ch < input.channels(); ++ch)
        if (!detail::boundedSamples(input.channel(ch)))
            return Status::invalid_argument;
    const auto knots = s.knotEnd, cursor = s.knotCursor;
    const auto refuse = [&](Status status) {
        s.knotEnd = knots;
        s.knotCursor = cursor;
        return status;
    };
    if (!s.extendKnots(timeline, output.frames()))
        return refuse(Status::invalid_argument);
    const auto end = s.sourceEnd + std::int64_t(input.frames());
    if (end - std::int64_t(s.sourceMask + 1) > s.oldest())
        return refuse(Status::block_too_large);
    const auto needed = inputNeeded(timeline, nextOutputFrame() + output.frames());
    if (!isFinite(needed))
        return refuse(Status::invalid_argument);
    if (double(end) < needed)
        return refuse(Status::would_block);
    s.store(input);
    s.render(timeline, output);
    return Status::ok;
}
template <Sample T>
    requires(!std::is_const_v<T>)
double ClipStretch<T>::inputNeeded(const StretchTimeline& timeline,
                                   std::uint64_t outputEnd) const noexcept {
    if (!state_ || !timeline.at)
        return 0;
    const auto at = timeline.at(timeline.context, double(outputEnd) + double(state_->lookahead));
    return std::floor(at.sourceFrame) + double(state_->sourceLookahead);
}
template <Sample T>
    requires(!std::is_const_v<T>)
std::size_t ClipStretch<T>::inputLatency() const noexcept {
    return state_ ? state_->past : 0;
}
template <Sample T>
    requires(!std::is_const_v<T>)
std::size_t ClipStretch<T>::outputLatency() const noexcept {
    return state_ ? state_->latency : 0;
}
template <Sample T>
    requires(!std::is_const_v<T>)
std::int64_t ClipStretch<T>::nextInputFrame() const noexcept {
    return state_ ? state_->sourceEnd : 0;
}
template <Sample T>
    requires(!std::is_const_v<T>)
std::uint64_t ClipStretch<T>::nextOutputFrame() const noexcept {
    return state_ ? state_->outputOrigin + state_->output : 0;
}
template <Sample T>
    requires(!std::is_const_v<T>)
void ClipStretch<T>::reset() noexcept {
    if (state_)
        state_->primed = false;
}
template <Sample T>
    requires(!std::is_const_v<T>)
CpuBackend ClipStretch<T>::backend() const noexcept {
    return state_ ? state_->ops.backend() : CpuBackend::scalar;
}
template class ClipStretch<float>;
template class ClipStretch<double>;
} // namespace cydsp
