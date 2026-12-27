// The method comes from CyDaw's track analysis, by the same author, relicensed as MIT.
#include "cydsp/analysis/SoundAnalyzer.h"
#include "cydsp/core/AudioBuffer.h"
#include "cydsp/math/VectorOps.h"
#include "cydsp/processors/RealFft.h"
#include "detail/Analysis.h"
#include "detail/VectorTable.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>
#include <tuple>
#include <utility>
#include <vector>
namespace cydsp {
template <Sample T>
    requires(!std::is_const_v<T>)
struct SoundAnalyzer<T>::State {
    static constexpr std::size_t phases = 96, tunings = 10, sub = 32, around = 3;
    ProcessSpec spec;
    SoundAnalyzerConfig config;
    std::uint64_t maximumFrames = 0, frames = 0;
    VectorOps ops;
    VectorOps floats;
    // The last frames given, up to `filled`, after silence: a sound may begin with an attack.
    AudioBuffer<T> recent;
    std::size_t kept = 0, filled = 0;

    // The rise of the spectrum, every hop.
    std::size_t size = 0, hop = 0, usedBins = 0, bassBins = 0;
    RealFft<T> fft;
    std::vector<T> window, windowed;
    std::vector<std::complex<T>> spectrum;
    std::vector<double> power;
    std::vector<float> now, before;
    double magnitudeScale = 1;
    std::vector<float> rises, basses; // One per hop.
    std::vector<SoundAttack> found;

    // Notes, over longer windows.
    std::size_t noteSize = 0, noteHop = 0;
    RealFft<T> noteFft;
    std::vector<T> noteWindow, noteWindowed;
    std::vector<std::complex<T>> noteSpectrum;
    std::vector<double> notePower;
    std::array<double, 12 * tunings> notes{};

    // analyze()
    std::vector<float> novelty;
    std::vector<double> energy, alike;
    std::size_t longestLag = 0;

    void gather(RealFft<T>& transform, std::span<const T> shape, std::span<T> work,
                std::span<std::complex<T>> bins, std::span<double> total,
                std::size_t end) noexcept {
        std::fill(total.begin(), total.end(), 0.);
        for (std::size_t ch = 0; ch < spec.channels; ++ch) {
            detail::VectorAccess::kernels<T>(ops).multiply(recent.block().channel(ch).data() +
                                                               (end - work.size()),
                                                           shape.data(), work.data(), work.size());
            (void)transform.forward(work, bins);
            for (std::size_t i = 0; i < total.size(); ++i) {
                const auto re = double(bins[i].real()), im = double(bins[i].imag());
                total[i] += re * re + im * im;
            }
        }
    }
    // A hop is complete, ending at `filled`.
    void measureRise() noexcept {
        gather(fft, window, windowed, spectrum, power, filled);
        for (std::size_t i = 0; i < usedBins; ++i)
            now[i] = std::log1p(float(magnitudeScale * std::sqrt(power[i])));
        // Against the loudest neighbour a hop before: held notes and vibrato rise by nothing.
        float rise = 0, low = 0;
        for (std::size_t i = 1; i + 1 < usedBins; ++i) {
            const auto more =
                std::max(0.f, now[i] - std::max({before[i - 1], before[i], before[i + 1]}));
            rise += more;
            if (i <= bassBins)
                low += more;
        }
        before.swap(now);
        rises.push_back(rise / float(usedBins));
        basses.push_back(low / float(bassBins));
        if (rises.size() > around)
            pick(rises.size() - 1 - around);
    }
    // Is the rise at a hop an attack?
    void pick(std::size_t at) noexcept {
        const auto value = rises[at];
        for (std::size_t i = at > around ? at - around : 0; i <= at + around; ++i)
            if (rises[i] > value || (rises[i] == value && i < at))
                return;
        float mean = 0;
        const auto from = at > 16 ? at - 16 : 0;
        for (auto i = from; i <= at + around; ++i)
            mean += rises[i];
        mean /= float(at + around + 1 - from);
        // Steady noise stays under 0.05 for a mean of 0.03, held notes under 0.005.
        if (value < .02f + 1.5f * mean)
            return;
        // In the second half of the window of that hop, where the sound itself starts.
        const auto end = std::int64_t((at + 1) * hop);
        const auto frame = startNear(end - std::int64_t(size / 2 + hop), end);
        const auto closest = std::uint64_t(.04 * spec.sampleRate);
        const SoundAttack attack{frame, value, basses[at]};
        if (!found.empty() && frame < found.back().frame + closest) {
            if (value > found.back().strength)
                found.back() = attack;
        } else if (found.size() < found.capacity())
            found.push_back(attack);
    }
    [[nodiscard]] double change(std::size_t at) const noexcept {
        double sum = 0;
        for (std::size_t ch = 0; ch < spec.channels; ++ch) {
            const auto* data = recent.block().channel(ch).data();
            sum += std::abs(double(data[at]) - double(data[at - 1]));
        }
        return sum;
    }
    // Between two frames of the sound: the first one that moves, where the movement grows most.
    [[nodiscard]] std::uint64_t startNear(std::int64_t first, std::int64_t last) const noexcept {
        const auto origin = std::int64_t(frames) - std::int64_t(filled); // Of `recent`.
        const auto begin = std::size_t(first - origin), end = std::size_t(last - origin);
        std::array<double, 4> levels{};
        double grows = -1;
        std::size_t place = begin;
        for (auto at = begin - 4 * sub; at + sub <= end; at += sub) {
            double level = 0;
            for (std::size_t i = 0; i < sub; ++i)
                level += change(at + i);
            const auto usual = .25 * (levels[0] + levels[1] + levels[2] + levels[3]);
            if (at >= begin && level - usual > grows) {
                grows = level - usual;
                place = at;
            }
            std::rotate(levels.begin(), levels.begin() + 1, levels.end());
            levels[3] = level;
        }
        // It may have begun up to two groups before.
        const auto largest = [&](std::size_t from, std::size_t count) {
            double peak = 0;
            for (std::size_t i = 0; i < count; ++i)
                peak = std::max(peak, change(from + i));
            return peak;
        };
        const auto peak = largest(place, sub), quiet = largest(place - 4 * sub, 2 * sub);
        const auto wanted = std::min(peak, std::max(.2 * peak, 2 * quiet));
        place -= 2 * sub;
        while (change(place) < wanted)
            ++place;
        return std::uint64_t(std::max<std::int64_t>(0, std::int64_t(place) + origin));
    }
    void listenToNotes() noexcept {
        gather(noteFft, noteWindow, noteWindowed, noteSpectrum, notePower, filled);
        const auto width = spec.sampleRate / double(noteSize);
        const auto lowest = std::size_t(std::ceil(55 / width)),
                   highest = std::min(notePower.size() - 2, std::size_t(2000 / width));
        std::array<double, 12 * tunings> heard{};
        double total = 0;
        for (auto i = lowest; i <= highest; ++i) {
            if (notePower[i] <= notePower[i - 1] || notePower[i] < notePower[i + 1])
                continue;
            // The top of the peak, between bins.
            const auto a = std::log(notePower[i - 1] + 1e-30), b = std::log(notePower[i] + 1e-30),
                       c = std::log(notePower[i + 1] + 1e-30), curve = a - 2 * b + c;
            const auto shift = curve < 0 ? std::clamp(.5 * (a - c) / curve, -.5, .5) : 0;
            const auto semitones =
                12 * std::log2((double(i) + shift) * width / 261.6255653005986) + 1200;
            const auto place = std::size_t(std::llround(semitones * tunings)) % heard.size();
            heard[place] += notePower[i];
            total += notePower[i];
        }
        // Almost silent.
        if (total < 1e-7 * double(noteSize) * double(noteSize) * .1)
            return;
        // Every moment counts the same, its loudest notes a little less than their power.
        total = 0;
        for (auto& note : heard)
            total += note = std::sqrt(note);
        for (std::size_t i = 0; i < notes.size(); ++i)
            notes[i] += heard[i] / total;
    }

    // ---- Tempo
    // How alike the rises are to themselves a lag later, 0 to 1, between lags too.
    [[nodiscard]] double alikeAt(double lag) const noexcept {
        const auto i = std::size_t(lag);
        if (i + 1 > longestLag)
            return -1;
        const auto t = lag - double(i);
        return alike[i] * (1 - t) + alike[i + 1] * t;
    }
    // Over up to four beats; -1 when the sound is too short to tell.
    [[nodiscard]] double steadiness(double beat, std::size_t usable) const noexcept {
        constexpr std::array<double, 4> weights{1, .5, .33, .25};
        double sum = 0, total = 0;
        for (std::size_t k = 0; k < 4; ++k) {
            const auto lag = beat * double(k + 1);
            if (lag + 1 > double(usable))
                break;
            sum += weights[k] * alikeAt(lag);
            total += weights[k];
        }
        return total > 0 ? sum / total : -1;
    }
    struct Phase {
        double frame = 0, peak = 0, mean = 0;
    };
    // Where in the beat the attacks gather.
    [[nodiscard]] Phase gatherAttacks(double period, bool bass) const noexcept {
        std::array<double, phases> bins{}, smooth{};
        double total = 0;
        for (const auto& attack : found) {
            const auto weight = double(bass ? attack.bass : attack.strength);
            const auto place = std::fmod(double(attack.frame), period) / period * double(phases);
            const auto i = std::min(phases - 1, std::size_t(place));
            const auto t = place - double(i);
            bins[i] += weight * (1 - t);
            bins[(i + 1) % phases] += weight * t;
            total += weight;
        }
        std::size_t best = 0;
        for (std::size_t i = 0; i < phases; ++i) {
            smooth[i] =
                .25 * bins[(i + phases - 1) % phases] + .5 * bins[i] + .25 * bins[(i + 1) % phases];
            if (smooth[i] > smooth[best])
                best = i;
        }
        const auto a = smooth[(best + phases - 1) % phases], b = smooth[best],
                   c = smooth[(best + 1) % phases], curve = a - 2 * b + c;
        const auto shift = curve < 0 ? std::clamp(.5 * (a - c) / curve, -.5, .5) : 0;
        return {(double(best) + shift) / double(phases) * period, b, total / double(phases)};
    }
    // The line through the attacks near the grid. False when they are too few.
    [[nodiscard]] bool fit(double& period, double& phase, bool bass, double within) const noexcept {
        double n = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
        double first = 1e300, last = -1e300;
        for (const auto& attack : found) {
            const auto beat = std::round((double(attack.frame) - phase) / period);
            const auto off = double(attack.frame) - phase - beat * period;
            const auto weight = double(bass ? attack.bass : attack.strength);
            if (std::abs(off) > within * period || weight <= 0)
                continue;
            n += weight;
            sx += weight * beat;
            sy += weight * off;
            sxx += weight * beat * beat;
            sxy += weight * beat * off;
            first = std::min(first, beat);
            last = std::max(last, beat);
        }
        const auto spread = n * sxx - sx * sx;
        if (last - first < 2 || spread <= 0)
            return false;
        const auto slope = (n * sxy - sx * sy) / spread;
        phase += (sy - slope * sx) / n;
        period += slope;
        return true;
    }
    [[nodiscard]] bool findTempo(SoundAnalysis& result, const std::atomic<bool>* cancel) noexcept {
        const auto stopped = [&] { return cancel && cancel->load(std::memory_order_relaxed); };
        const auto n = rises.size();
        const auto rate = spec.sampleRate / double(hop);
        if (n < 32 || found.size() < 3)
            return true;
        // What stands out of the rises around, a little blurred: a beat falls between two hops as
        // often as on one.
        const auto reach = std::size_t(rate * .25);
        double sum = 0;
        for (std::size_t i = 0; i < std::min(n, reach); ++i)
            sum += double(rises[i]);
        for (std::size_t i = 0; i < n; ++i) {
            if (i + reach < n)
                sum += double(rises[i + reach]);
            if (i > reach)
                sum -= double(rises[i - reach - 1]);
            const auto wide = std::min(n, i + reach + 1) - (i > reach ? i - reach : 0);
            energy[i] = std::max(0., double(rises[i]) - 1.2 * sum / double(wide));
        }
        for (std::size_t i = 0; i < n; ++i) {
            constexpr std::array<double, 5> blur{1 / 9., 2 / 9., 3 / 9., 2 / 9., 1 / 9.};
            double value = 0;
            for (std::size_t k = 0; k < 5; ++k)
                if (i + k >= 2 && i + k - 2 < n)
                    value += blur[k] * energy[i + k - 2];
            novelty[i] = float(value);
        }
        energy[0] = 0;
        for (std::size_t i = 0; i < n; ++i)
            energy[i + 1] = energy[i] + double(novelty[i]) * double(novelty[i]);
        if (energy[n] <= 0)
            return true;
        // Lags that leave at least a third of the sound to compare.
        const auto usable = std::min(longestLag, n * 2 / 3);
        const auto& k = detail::VectorAccess::kernels<float>(floats);
        std::fill(alike.begin(), alike.end(), 0.);
        for (std::size_t lag = 1; lag <= usable; ++lag) {
            if (stopped())
                return false;
            const auto scale = std::sqrt(energy[n - lag] * (energy[n] - energy[lag]));
            if (scale > 1e-9 * energy[n])
                alike[lag] = double(k.dot(novelty.data(), novelty.data() + lag, n - lag)) / scale;
        }
        // Of equal ones, rather those near 120 a minute.
        const auto beatOf = [&](double bpm) { return 60 * rate / bpm; };
        double bpm = 0, best = 0;
        for (auto candidate = config.minimumBpm * .985; candidate <= config.maximumBpm * 1.015;
             candidate *= 1.0005) {
            const auto octaves = std::log2(candidate / 120);
            const auto score =
                steadiness(beatOf(candidate), usable) * std::exp(-.125 * octaves * octaves);
            if (score > best) {
                best = score;
                bpm = candidate;
            }
        }
        if (bpm <= 0)
            return true;
        // Beats that all come back at the same strength are beats, not every other one of them.
        const auto fastest = config.maximumBpm * 1.015;
        const auto nearest = [&](double wanted) {
            double at = wanted, most = -1;
            for (double c = wanted * .985; c <= wanted * 1.015; c *= 1.0005)
                if (const auto s = steadiness(beatOf(c), usable); s > most) {
                    most = s;
                    at = c;
                }
            return std::pair{at, most};
        };
        for (const double times : {3., 2.})
            while (bpm * times <= fastest) {
                const auto [at, strength] = nearest(bpm * times);
                if (strength < .93 * steadiness(beatOf(bpm), usable))
                    break;
                bpm = at;
            }
        const auto confidence = std::clamp(steadiness(beatOf(bpm), usable), 0., 1.);
        // Finer: the tempo close by whose beats gather the attacks best, over the whole sound.
        const auto length = double(frames);
        auto period = 60 * spec.sampleRate / bpm;
        const auto beats = std::max(4., length / period);
        const auto widest = std::max(.0025, 1. / (8 * std::min(beats, 32.)));
        auto chosen = period;
        double gathered = -1;
        for (auto change = -widest; change <= widest; change += 1. / (24 * beats)) {
            if (stopped())
                return false;
            const auto phase = gatherAttacks(period * (1 + change), false);
            if (phase.peak > gathered) {
                gathered = phase.peak;
                chosen = period * (1 + change);
            }
        }
        period = chosen;
        // The beats are where the bass hits, when it does, not the hats between.
        auto phase = gatherAttacks(period, false);
        const auto low = gatherAttacks(period, true);
        const bool bass = low.peak > 4 * low.mean && low.mean > .3 * phase.mean;
        if (bass)
            phase = low;
        if (phase.peak < 2.5 * phase.mean || confidence < .25)
            return true;
        auto start = phase.frame;
        for (const double within : {.1, .05, .05})
            if (!fit(period, start, bass, within))
                break;
        bpm = 60 * spec.sampleRate / period;
        // Most music is made at a whole tempo: that one when the sound cannot tell them apart.
        const auto whole = std::round(bpm);
        if (std::abs(whole / bpm - 1) * length < .015 * spec.sampleRate) {
            const auto middle = std::round(length / 2 / period);
            start += middle * (period - 60 * spec.sampleRate / whole);
            bpm = whole;
            period = 60 * spec.sampleRate / whole;
        }
        if (bpm < config.minimumBpm * .98 || bpm > config.maximumBpm * 1.02)
            return true;
        start = std::fmod(start, period);
        // An attack a few frames after the start of the sound is its first beat.
        if (start < -.02 * period)
            start += period;
        if (start > .98 * period)
            start -= period;
        result.bpm = bpm;
        result.firstBeat = std::max(0., start);
        result.confidence = confidence;
        result.halfConfidence = std::clamp(steadiness(beatOf(bpm / 2), usable), 0., 1.);
        result.doubleConfidence = std::clamp(steadiness(beatOf(bpm * 2), usable), 0., 1.);
        return true;
    }

    // ---- Key
    void findKey(SoundAnalysis& result) const noexcept {
        // The tuning is where the notes stand between two semitones.
        std::array<double, tunings> offsets{};
        double all = 0;
        for (std::size_t i = 0; i < notes.size(); ++i) {
            offsets[i % tunings] += notes[i];
            all += notes[i];
        }
        if (all <= 0)
            return;
        double re = 0, im = 0;
        for (std::size_t i = 0; i < tunings; ++i) {
            const auto angle = 2 * std::numbers::pi * double(i) / double(tunings);
            re += offsets[i] * std::cos(angle);
            im += offsets[i] * std::sin(angle);
        }
        const bool tuned = std::hypot(re, im) > .15 * all;
        const auto offset = tuned ? std::atan2(im, re) / (2 * std::numbers::pi) : 0; // Semitones.
        std::array<double, 12> chroma{};
        for (std::size_t i = 0; i < notes.size(); ++i) {
            const auto semitone = std::llround(double(i) / double(tunings) - offset + 12);
            chroma[std::size_t(semitone) % 12] += notes[i] / all;
        }
        // Krumhansl and Kessler's.
        static constexpr std::array<std::array<double, 12>, 2> profiles{
            {{6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88},
             {6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17}}};
        double spread = 0;
        for (const auto value : chroma)
            spread += (value - 1 / 12.) * (value - 1 / 12.);
        // Noise has every note.
        if (std::sqrt(spread / 12) < .25 / 12)
            return;
        double best = 0;
        for (std::size_t mode = 0; mode < 2; ++mode) {
            double mean = 0, square = 0;
            for (const auto value : profiles[mode])
                mean += value / 12;
            for (const auto value : profiles[mode])
                square += (value - mean) * (value - mean);
            for (unsigned tonic = 0; tonic < 12; ++tonic) {
                double cross = 0;
                for (std::size_t i = 0; i < 12; ++i)
                    cross += (chroma[(i + tonic) % 12] - 1 / 12.) * (profiles[mode][i] - mean);
                const auto like = cross / std::sqrt(spread * square);
                if (like > best) {
                    best = like;
                    result.keyPitchClass = tonic;
                    result.keyMinor = mode == 1;
                }
            }
        }
        result.hasKey = best > .5;
        if (!result.hasKey) {
            result.keyPitchClass = 0;
            result.keyMinor = false;
            return;
        }
        result.keyConfidence = std::min(1., best);
        result.tuningCents = 100 * offset;
    }
    void restart() noexcept {
        frames = 0;
        filled = kept;
        for (std::size_t ch = 0; ch < spec.channels; ++ch)
            ops.fill(recent.block().channel(ch), T{});
        std::fill(before.begin(), before.end(), 0.f);
        rises.clear();
        basses.clear();
        found.clear();
        notes = {};
    }
};
template <Sample T>
    requires(!std::is_const_v<T>)
SoundAnalyzer<T>::SoundAnalyzer() = default;
template <Sample T>
    requires(!std::is_const_v<T>)
SoundAnalyzer<T>::~SoundAnalyzer() = default;
template <Sample T>
    requires(!std::is_const_v<T>)
SoundAnalyzer<T>::SoundAnalyzer(SoundAnalyzer&&) noexcept = default;
template <Sample T>
    requires(!std::is_const_v<T>)
SoundAnalyzer<T>& SoundAnalyzer<T>::operator=(SoundAnalyzer&&) noexcept = default;
template <Sample T>
    requires(!std::is_const_v<T>)
Status SoundAnalyzer<T>::prepare(const ProcessSpec& spec, std::uint64_t maximumFrames,
                                 const SoundAnalyzerConfig& config, CpuBackend backend) noexcept {
    if (!detail::validAnalysisSpec(spec) || !maximumFrames || maximumFrames > (1ull << 40))
        return Status::invalid_spec;
    if (!(config.minimumBpm >= 20 && config.maximumBpm <= 400) ||
        !(config.maximumBpm >= 2.8 * config.minimumBpm))
        return Status::invalid_argument;
    try {
        auto next = std::make_unique<State>();
        auto& s = *next;
        s.spec = spec;
        s.config = config;
        s.maximumFrames = maximumFrames;
        for (auto* ops : {&s.ops, &s.floats})
            if (const auto status = VectorOps::create(backend, *ops); status != Status::ok)
                return status;
        // About 45 ms, and 0.7 s to tell low notes apart.
        const auto powerNear = [&](double seconds) {
            return std::size_t(1) << std::size_t(
                       std::llround(std::log2(seconds * spec.sampleRate)));
        };
        s.size = powerNear(.045);
        s.hop = s.size / 8;
        s.noteSize = powerNear(.7);
        s.noteHop = s.noteSize / 2;
        for (auto [fft, window, work, bins, size] :
             {std::tuple{&s.fft, &s.window, &s.windowed, &s.spectrum, s.size},
              std::tuple{&s.noteFft, &s.noteWindow, &s.noteWindowed, &s.noteSpectrum,
                         s.noteSize}}) {
            if (const auto status = fft->prepare(size, backend); status != Status::ok)
                return status;
            window->resize(size);
            work->resize(size);
            bins->resize(fft->bins());
            for (std::size_t i = 0; i < size; ++i)
                (*window)[i] =
                    T(.5 - .5 * std::cos(2 * std::numbers::pi * double(i) / double(size)));
        }
        const auto width = spec.sampleRate / double(s.size);
        s.usedBins = std::min(s.fft.bins(), std::size_t(10000 / width) + 2);
        s.bassBins = std::max<std::size_t>(2, std::size_t(200 / width));
        s.power.resize(s.usedBins);
        s.now.resize(s.usedBins);
        s.before.resize(s.usedBins);
        s.notePower.resize(s.noteFft.bins());
        // A full-scale sine is 1000: -60 dB counts for a tenth of it.
        s.magnitudeScale = 1000 * 4 / double(s.size);
        const auto hops = std::size_t(maximumFrames / s.hop) + 2;
        s.rises.reserve(hops);
        s.basses.reserve(hops);
        s.novelty.resize(hops);
        s.energy.resize(hops + 1);
        s.found.reserve(std::size_t(double(maximumFrames) / (.04 * spec.sampleRate)) + 2);
        s.longestLag =
            std::size_t(4 * 60 * spec.sampleRate / double(s.hop) / (config.minimumBpm * .985)) + 2;
        s.alike.resize(s.longestLag + 2);
        s.kept = s.noteSize;
        const auto status = s.recent.resize(spec.channels, 3 * s.kept);
        if (status != Status::ok)
            return status;
        s.restart();
        state_ = std::move(next);
        return Status::ok;
    } catch (...) {
        return Status::allocation_failed;
    }
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status SoundAnalyzer<T>::process(AudioBlock<const T> input) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    if (const auto status = detail::validateAnalysis<T>(s.spec, input); status != Status::ok)
        return status;
    if (input.frames() > s.maximumFrames - s.frames)
        return Status::block_too_large;
    for (std::size_t done = 0; done < input.frames();) {
        const auto count = std::min(input.frames() - done, s.hop - std::size_t(s.frames % s.hop));
        if (s.filled + count > s.recent.block().frames()) {
            for (std::size_t ch = 0; ch < s.spec.channels; ++ch) {
                auto* data = s.recent.block().channel(ch).data();
                std::copy(data + (s.filled - s.kept), data + s.filled, data);
            }
            s.filled = s.kept;
        }
        for (std::size_t ch = 0; ch < s.spec.channels; ++ch)
            std::copy_n(input.channel(ch).data() + done, count,
                        s.recent.block().channel(ch).data() + s.filled);
        s.filled += count;
        s.frames += count;
        done += count;
        if (s.frames % s.hop == 0)
            s.measureRise();
        if (s.frames % s.noteHop == 0)
            s.listenToNotes();
    }
    return Status::ok;
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status SoundAnalyzer<T>::analyze(SoundAnalysis& result, const std::atomic<bool>* cancel) noexcept {
    if (!state_)
        return Status::not_prepared;
    SoundAnalysis next;
    next.frames = state_->frames;
    if ((cancel && cancel->load(std::memory_order_relaxed)) || !state_->findTempo(next, cancel))
        return Status::would_block;
    state_->findKey(next);
    result = next;
    return Status::ok;
}
template <Sample T>
    requires(!std::is_const_v<T>)
std::span<const SoundAttack> SoundAnalyzer<T>::attacks() const noexcept {
    return state_ ? std::span<const SoundAttack>(state_->found) : std::span<const SoundAttack>{};
}
template <Sample T>
    requires(!std::is_const_v<T>)
void SoundAnalyzer<T>::reset() noexcept {
    if (state_)
        state_->restart();
}
template <Sample T>
    requires(!std::is_const_v<T>)
CpuBackend SoundAnalyzer<T>::backend() const noexcept {
    return state_ ? state_->ops.backend() : CpuBackend::scalar;
}
template class SoundAnalyzer<float>;
template class SoundAnalyzer<double>;
} // namespace cydsp
