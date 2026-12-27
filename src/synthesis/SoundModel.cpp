// From CyDaw's sound model voice, by the same author, relicensed as MIT.
#include "cydsp/synthesis/SoundModel.h"
#include "cydsp/processors/RealFft.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <limits>
#include <numbers>
#include <utility>
namespace cydsp {
namespace {
constexpr double twoPi = 2 * std::numbers::pi, golden = 0.6180339887498949;
constexpr std::size_t maximumLanes = 4, maximumStages = 4, maximumDips = 3;
constexpr double lowestString = 16;

// ---- Checks
bool within(float value, double low, double high) noexcept {
    return isFinite(value) && double(value) >= low && double(value) <= high;
}
bool allWithin(std::span<const float> values, double low, double high) noexcept {
    return std::all_of(values.begin(), values.end(),
                       [&](float value) { return within(value, low, high); });
}
template <class T> bool rising(std::span<const T> values) noexcept {
    for (std::size_t i = 1; i < values.size(); ++i)
        if (!(values[i] > values[i - 1]))
            return false;
    return true;
}
constexpr double most = 1e6; // Of any amplitude or power.
bool validString(const SoundModelString& s) noexcept {
    if (s.excitationDb.empty())
        return true;
    for (const auto& dip : s.dips)
        if (!within(dip.hz, 1, 1e6) || !within(dip.q, .01, 1000) || !within(dip.db, -120, 0))
            return false;
    return within(s.gain, 0, 1) && within(s.pole, -.9999, .9999) && within(s.zero, -.9999, .9999) &&
           (s.order == 1 || s.order == 2) && within(s.dispersion, -.95, 0) && s.stages >= 0 &&
           s.stages <= int(maximumStages) && s.dips.size() <= maximumDips && s.start >= 0 &&
           s.excitationDb.size() <= 1024 && allWithin(s.excitationDb, -1000, 120) &&
           (s.bodyDb.empty() ? s.bodyEdges.empty() : s.bodyEdges.size() == s.bodyDb.size() + 1) &&
           allWithin(s.bodyEdges, 1e-3, 1e6) && rising<float>(s.bodyEdges) &&
           allWithin(s.bodyDb, -1000, 120);
}
bool validZone(const SoundModelZone& z) noexcept {
    if (z.rootNote < 0 || z.rootNote > 127 || !within(z.f0, 1, 100000) ||
        !within(z.velocity, 0, 1) || !within(z.gain, 0, most) ||
        !within(z.frameSeconds, 1e-5, 10) || z.frames < 1 || z.frames > (1 << 26) ||
        !within(z.inharmonicity, 0, 1) || !within(z.onset, -60, 60) || z.harmonicCount < 0 ||
        z.harmonicCount > 1024 || z.bandCount < 0 || z.bandCount > 4096)
        return false;
    if (!z.keyFrames.empty() && (z.keyFrames.front() != 0 || z.keyFrames.back() != z.frames - 1 ||
                                 !rising<int>(z.keyFrames)))
        return false;
    const auto rows = z.keyFrames.empty() ? std::size_t(z.frames) : z.keyFrames.size(),
               partials = std::size_t(z.harmonicCount), bands = std::size_t(z.bandCount),
               sides = z.stereoFrames.size();
    const auto table = [](const std::vector<float>& values, std::size_t size, double low,
                          double high) {
        return values.size() == size && allWithin(values, low, high);
    };
    if (!table(z.harmonics, rows * partials, 0, most) || !table(z.noise, rows * bands, 0, most) ||
        !table(z.noiseEdges, bands ? bands + 1 : z.noiseEdges.size(), 0, 1e6) ||
        !rising<float>(z.noiseEdges) || !allWithin(z.ratios, 1e-3, 1e4) ||
        !table(z.pitchCents, z.pitchCents.empty() ? 0 : rows, -4800, 4800))
        return false;
    if (sides && (z.stereoFrames.front() < 0 || z.stereoFrames.back() >= z.frames ||
                  !rising<int>(z.stereoFrames)))
        return false;
    const auto left = z.partialLeft.empty() ? 0 : sides * partials,
               noiseLeft = z.noiseLeft.empty() ? 0 : sides * bands;
    if (!table(z.partialLeft, left, 0, most) || !table(z.partialRight, left, 0, most) ||
        !table(z.phaseCos, left ? partials : z.phaseCos.size(), -1.001, 1.001) ||
        !table(z.phaseSin, left ? partials : z.phaseSin.size(), -1.001, 1.001) ||
        !table(z.noiseLeft, noiseLeft, 0, most) || !table(z.noiseRight, noiseLeft, 0, most) ||
        !table(z.noiseCoherence, noiseLeft ? bands : z.noiseCoherence.size(), 0, 1.001))
        return false;
    if (!allWithin(z.headLeft, -most, most) ||
        !table(z.headRight, z.headRight.empty() ? 0 : z.headLeft.size(), -most, most) ||
        !allWithin(z.headPhase, -1e6, 1e6) || !within(z.headRate, 1000, 1e6) || z.headFade < 0 ||
        !allWithin(z.attack, -most, most) || !within(z.attackRate, 1000, 1e6) ||
        !within(z.attackGain, 0, most))
        return false;
    const bool loops = z.loopStart >= 0 && z.loopEnd > z.loopStart && z.loopEnd < z.frames;
    return (loops || (z.loopStart == -1 && z.loopEnd == -1)) && z.release >= -1 &&
           z.release < z.frames && validString(z.string);
}
bool validSettings(const SoundModelSettings& s) noexcept {
    return within(s.harmonics, 0, 2) && within(s.noise, 0, 2) && within(s.attack, 0, 2) &&
           within(s.brightness, -24, 24) && within(s.formant, 0, 1) &&
           within(s.inharmonicity, 0, 4) && within(s.pitchCurve, 0, 2) && within(s.speed, .25, 4) &&
           within(s.releaseSeconds, -1e6, 10) && within(s.noisePitch, 0, 1) &&
           within(s.attackPitch, 0, 1) && within(s.velocityDb, 0, 48) &&
           within(s.velocityBrightness, -12, 12);
}

// ---- Tables
// The two rows around a frame position, and how far between them it is.
struct Span {
    std::size_t lower = 0, upper = 0;
    float weight = 0;
};
Span spanAt(std::span<const int> at, int frames, double position) noexcept {
    if (at.empty()) {
        const auto lower = std::clamp(int(std::floor(position)), 0, frames - 1);
        return {std::size_t(lower), std::size_t(std::min(lower + 1, frames - 1)),
                float(std::clamp(position - lower, 0., 1.))};
    }
    const auto after = std::upper_bound(at.begin(), at.end(), position,
                                        [](double value, int frame) { return value < frame; });
    const auto upper = std::size_t(
        std::clamp<std::ptrdiff_t>(after - at.begin(), 0, std::ptrdiff_t(at.size()) - 1));
    const auto lower = upper ? upper - 1 : 0;
    const auto width = at[upper] - at[lower];
    return {lower, upper,
            width > 0 ? float(std::clamp((position - at[lower]) / width, 0., 1.)) : 0};
}
Span rowAt(const SoundModelZone& z, double position) noexcept {
    return spanAt(z.keyFrames, z.frames, position);
}
Span sideAt(const SoundModelZone& z, double position) noexcept {
    return spanAt(z.stereoFrames, z.frames, position);
}
float cell(const std::vector<float>& table, int columns, const Span& span, int column) noexcept {
    const auto a = table[span.lower * std::size_t(columns) + std::size_t(column)],
               b = table[span.upper * std::size_t(columns) + std::size_t(column)];
    return a + (b - a) * span.weight;
}
double centsAt(const SoundModelZone& z, const Span& span) noexcept {
    return z.pitchCents.empty() ? 0 : double(cell(z.pitchCents, 1, span, 0));
}
bool hasHead(const SoundModelZone& z) noexcept {
    return int(z.headLeft.size()) > 2 * std::max(1, z.headFade);
}
double fadeStartOf(const SoundModelZone& z) noexcept {
    return double(z.headLeft.size()) - double(std::max(1, z.headFade));
}
double harmonicMultiple(double k, double inharmonicity) noexcept {
    return k * std::sqrt(1 + inharmonicity * k * k);
}

// ---- String
// Delays, in samples, at a frequency in radians per sample.
double shelfDelay(double pole, double zero, double omega) noexcept {
    const auto z = std::polar(1., -omega);
    return -std::arg((1 - pole) / (1 - zero) * (1. - zero * z) / (1. - pole * z)) / omega;
}
double allPassDelay(double c, double omega) noexcept {
    const auto z = std::polar(1., -omega);
    return -std::arg((c + z) / (1. + c * z)) / omega;
}
class StringLoop {
  public:
    void prepare(double rate) {
        line_.assign(std::size_t(rate / lowestString) + 8, 0.);
        running_ = false;
    }
    void stop() noexcept {
        running_ = false;
    }
    [[nodiscard]] bool running() const noexcept {
        return running_;
    }
    // One period of harmonics in the line, the whole loop lasting one period.
    void start(const SoundModelString& string, double frequency, double rate, double speed,
               double stiffness, std::span<const double> amplitudes,
               std::span<const double> phases) noexcept {
        frequency = std::clamp(frequency, lowestString, .4 * rate);
        const auto omega = twoPi * frequency / rate;
        dispersion_ = std::clamp(double(string.dispersion) * stiffness, -.95, 0.);
        stages_ = dispersion_ < 0 ? std::size_t(string.stages) : 0;
        pole_ = double(string.pole);
        zero_ = double(string.zero);
        second_ = string.order == 2;
        scale_ = (1 - pole_) / (1 - zero_);
        const auto depth = std::max(.05, speed);
        auto fixed = (second_ ? 2 : 1) * shelfDelay(pole_, zero_, omega) +
                     double(stages_) * allPassDelay(dispersion_, omega);
        cutCount_ = 0;
        for (const auto& dip : string.dips) {
            if (double(dip.hz) >= .45 * rate)
                continue;
            auto& cut = cuts_[cutCount_++];
            cut =
                peaking(double(dip.hz), std::max(double(dip.q), .1), double(dip.db) * depth, rate);
            const auto z = std::polar(1., -std::max(omega, 1e-4));
            fixed -= std::arg((cut.b0 + cut.b1 * z + cut.b2 * z * z) /
                              (1. + cut.a1 * z + cut.a2 * z * z)) /
                     std::max(omega, 1e-4);
        }
        // A whole number of samples, and an all-pass for the rest.
        const auto rest = rate / frequency - fixed;
        length_ = std::size_t(std::clamp(std::floor(rest - .1), 2., double(line_.size())));
        const auto wanted = rest - double(length_);
        auto d = wanted;
        for (int i = 0; i < 3; ++i)
            d = std::clamp(d + wanted - allPassDelay((1 - d) / (1 + d), omega), .05, 1.95);
        fraction_ = (1 - d) / (1 + d);
        gain_ = std::min(.999999, std::pow(double(string.gain), depth));
        std::fill_n(line_.begin(), length_, 0.);
        for (std::size_t k = 0; k < amplitudes.size(); ++k) {
            if (amplitudes[k] <= 0)
                continue;
            const auto step = std::polar(1., twoPi * frequency * double(k + 1) / rate);
            auto phasor = std::polar(1., phases[k]);
            for (std::size_t n = 0; n < length_; ++n) {
                line_[n] += amplitudes[k] * phasor.imag();
                phasor *= step;
            }
        }
        position_ = 0;
        shelf1_ = shelf2_ = in1_ = in2_ = fractionIn_ = fractionOut_ = 0;
        stageIn_ = {};
        stageOut_ = {};
        running_ = true;
    }
    [[nodiscard]] double next() noexcept {
        const auto x = line_[position_];
        shelf1_ = scale_ * (x - zero_ * in1_) + pole_ * shelf1_;
        in1_ = x;
        auto v = gain_ * shelf1_;
        if (second_) {
            shelf2_ = scale_ * (shelf1_ - zero_ * in2_) + pole_ * shelf2_;
            in2_ = shelf1_;
            v = gain_ * shelf2_;
        }
        for (std::size_t i = 0; i < cutCount_; ++i) {
            auto& c = cuts_[i];
            const auto y = c.b0 * v + c.b1 * c.x1 + c.b2 * c.x2 - c.a1 * c.y1 - c.a2 * c.y2;
            c.x2 = std::exchange(c.x1, v);
            c.y2 = std::exchange(c.y1, y);
            v = y;
        }
        for (std::size_t i = 0; i < stages_; ++i) {
            const auto y = dispersion_ * v + stageIn_[i] - dispersion_ * stageOut_[i];
            stageIn_[i] = v;
            stageOut_[i] = y;
            v = y;
        }
        const auto y = fraction_ * v + fractionIn_ - fraction_ * fractionOut_;
        fractionIn_ = v;
        // A sound that has died out does not end in denormal numbers.
        fractionOut_ = std::abs(y) < 1e-30 ? 0 : y;
        line_[position_] = fractionOut_;
        if (++position_ == length_)
            position_ = 0;
        return x;
    }

  private:
    struct Cut {
        double b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    };
    static Cut peaking(double hz, double q, double db, double rate) noexcept {
        const auto a = std::pow(10., db / 40), w = twoPi * std::min(hz, .45 * rate) / rate,
                   alpha = std::sin(w) / (2 * q), a0 = 1 + alpha / a;
        Cut c;
        c.b0 = (1 + alpha * a) / a0;
        c.b1 = c.a1 = -2 * std::cos(w) / a0;
        c.b2 = (1 - alpha * a) / a0;
        c.a2 = (1 - alpha / a) / a0;
        return c;
    }
    std::vector<double> line_;
    std::size_t length_ = 2, position_ = 0, cutCount_ = 0, stages_ = 0;
    double gain_ = 0, pole_ = 0, zero_ = 0, scale_ = 0, dispersion_ = 0, fraction_ = 0;
    double shelf1_ = 0, shelf2_ = 0, in1_ = 0, in2_ = 0, fractionIn_ = 0, fractionOut_ = 0;
    std::array<double, maximumStages> stageIn_{}, stageOut_{};
    std::array<Cut, maximumDips> cuts_{};
    bool second_ = false, running_ = false;
};
// What the body adds at a frequency: straight lines over log frequency between its bands.
double bodyAt(const SoundModelString& s, double hz) noexcept {
    if (s.bodyDb.empty())
        return 0;
    const auto at = std::log(std::max(hz, 1.));
    const auto centre = [&](std::size_t band) {
        return .5 * (std::log(double(s.bodyEdges[band])) + std::log(double(s.bodyEdges[band + 1])));
    };
    if (at <= centre(0))
        return double(s.bodyDb.front());
    for (std::size_t band = 0; band + 1 < s.bodyDb.size(); ++band)
        if (const auto low = centre(band), high = centre(band + 1); at <= high)
            return double(s.bodyDb[band]) + (double(s.bodyDb[band + 1]) - double(s.bodyDb[band])) *
                                                (at - low) / (high - low);
    return double(s.bodyDb.back());
}

// ---- Choice of the zones
struct Choice {
    std::array<std::size_t, maximumLanes> zones{};
    std::array<double, maximumLanes> weights{};
    std::size_t count = 0;
    void add(std::size_t zone, double weight) noexcept {
        if (weight <= 1e-6 || count == maximumLanes)
            return;
        zones[count] = zone;
        weights[count++] = weight;
    }
};
// The recorded pitches around the note and, at each, the velocities around the one played.
Choice choose(std::span<const SoundModelZone> zones, double note, double velocity) noexcept {
    int below = -1, above = -1;
    for (const auto& z : zones) {
        if (z.rootNote <= note && z.rootNote > below)
            below = z.rootNote;
        if (z.rootNote >= note && (above < 0 || z.rootNote < above))
            above = z.rootNote;
    }
    Choice choice;
    const auto layers = [&](int root, double weight) {
        constexpr auto none = std::numeric_limits<std::size_t>::max();
        auto under = none, over = none;
        for (std::size_t i = 0; i < zones.size(); ++i) {
            if (zones[i].rootNote != root)
                continue;
            const auto v = double(zones[i].velocity);
            if (v <= velocity && (under == none || zones[i].velocity > zones[under].velocity))
                under = i;
            if (v >= velocity && (over == none || zones[i].velocity < zones[over].velocity))
                over = i;
        }
        if (under == none || over == none || zones[under].velocity >= zones[over].velocity)
            return choice.add(under != none ? under : over, weight);
        const auto low = double(zones[under].velocity), high = double(zones[over].velocity),
                   share = (velocity - low) / (high - low);
        choice.add(under, weight * (1 - share));
        choice.add(over, weight * share);
    };
    if (below >= 0 && above >= 0 && below != above) {
        const auto width = double(above - below);
        layers(below, (above - note) / width);
        layers(above, (note - below) / width);
    } else
        layers(below >= 0 ? below : above, 1);
    return choice;
}
} // namespace

Status SoundModel::create(std::vector<SoundModelZone> zones,
                          std::shared_ptr<const SoundModel>& result) noexcept {
    if (zones.empty() || !std::all_of(zones.begin(), zones.end(), validZone))
        return Status::invalid_argument;
    try {
        std::shared_ptr<SoundModel> next(new SoundModel);
        for (const auto& zone : zones)
            next->partials_ = std::max(next->partials_, std::size_t(zone.harmonicCount));
        next->zones_ = std::move(zones);
        result = std::move(next);
        return Status::ok;
    } catch (...) {
        return Status::allocation_failed;
    }
}

struct SoundModelVoice::State {
    // One zone in the note, on its own way through its frames.
    struct Lane {
        std::size_t zone = 0;
        double weight = 0, position = 0, direction = 1, fade = 1, fadeRate = 1, attackPosition = 0;
        // Of its frames on the head's time: its attack meets the heaviest zone's.
        double offset = 0;
        bool released = false;
        // From the settings.
        double level = 0, attackStep = 0, noiseShift = 1;
    };
    struct Partial {
        double cos = 1, sin = 0, increment = 0, stepCos = 1, stepSin = 0;
        double fromLeft = 0, fromRight = 0, toLeft = 0, toRight = 0;
        // Of the right side against the left one.
        double turnCos = 1, turnSin = 0;
        double multiple = 1; // Of the fundamental.
    };
    double rate = 0;
    std::size_t maximumPartials = 0, limit = 0;
    const SoundModel* model = nullptr;
    SoundModelSettings settings;
    bool active = false, releaseAsked = false, changed = false;
    double note = 0, velocity = 0, frequency = 0, pitchRatio = 1;
    std::uint64_t played = 0;

    std::array<Lane, maximumLanes> lanes{};
    std::size_t laneCount = 0, heaviest = 0;
    std::vector<Partial> partials;
    std::vector<double> tilts, octaves; // Gains per lane and partial; log2 of the numbers.
    std::vector<double> amplitudes, phases;
    std::size_t partialCount = 0;
    bool wide = false; // The sides differ.

    bool stringed = false;
    StringLoop string;
    double stringGain = 0, stringLeft = 1, stringRight = 1;

    bool headed = false, headMet = false;
    double headPosition = 0, headStep = 0;

    std::size_t size = 0, noiseRead = 0;
    RealFft<float> fft;
    std::vector<float> window, windowed, stream, otherStream, overlap, otherOverlap;
    std::vector<std::complex<float>> spectrum, otherSpectrum, rightSpectrum;
    std::vector<float> density, rightDensity, alike, covered;
    std::uint32_t random = 0, otherRandom = 0;

    std::array<double, controlFrames> left{}, right{};
    std::size_t read = controlFrames;

    [[nodiscard]] const SoundModelZone& zoneOf(const Lane& lane) const noexcept {
        return model->zones()[lane.zone];
    }
    [[nodiscard]] const SoundModelZone& headZone() const noexcept {
        return zoneOf(lanes[heaviest]);
    }
    [[nodiscard]] std::span<Lane> playing() noexcept {
        return {lanes.data(), laneCount};
    }
    void silence() noexcept {
        active = releaseAsked = false;
        string.stop();
        read = controlFrames;
        model = nullptr;
    }
    // What only depends on the settings and the model.
    void refresh() noexcept {
        changed = false;
        bool free = false;
        double stretch = 0;
        for (std::size_t i = 0; i < laneCount; ++i) {
            auto& lane = lanes[i];
            const auto& z = zoneOf(lane);
            const auto harder = velocity - double(z.velocity), ratio = frequency / double(z.f0),
                       tilt = double(settings.brightness) +
                              double(settings.velocityBrightness) * harder;
            lane.level = lane.weight * double(z.gain) *
                         std::pow(10., double(settings.velocityDb) * harder / 20);
            lane.attackStep =
                double(z.attackRate) / rate * std::pow(ratio, double(settings.attackPitch));
            lane.noiseShift = std::pow(ratio, double(settings.noisePitch));
            for (std::size_t k = 0; k < partialCount; ++k)
                tilts[i * maximumPartials + k] =
                    std::exp(tilt * octaves[k] * (std::numbers::ln10 / 20));
            stretch += lane.weight * double(z.inharmonicity) * double(settings.inharmonicity);
            free = free || !z.ratios.empty();
        }
        for (std::size_t k = 0; k < partialCount; ++k) {
            const auto number = double(k + 1);
            auto& partial = partials[k];
            partial.multiple = harmonicMultiple(number, stretch);
            if (!free)
                continue;
            // Among the zones that have this partial.
            double sum = 0, weight = 0;
            for (const auto& lane : playing()) {
                const auto& z = zoneOf(lane);
                if (!z.ratios.empty() && k >= z.ratios.size())
                    continue;
                sum +=
                    lane.weight *
                    (z.ratios.empty() ? harmonicMultiple(number, double(z.inharmonicity) *
                                                                     double(settings.inharmonicity))
                                      : number + (double(z.ratios[k]) - number) *
                                                     double(settings.inharmonicity));
                weight += lane.weight;
            }
            partial.multiple = weight > 0 ? sum / weight : number;
        }
    }
    // The model's share when the head is there: it comes in under its end.
    [[nodiscard]] double shareAt(double head) const noexcept {
        if (!headed)
            return 1;
        const auto& z = headZone();
        return std::clamp((head - fadeStartOf(z)) / double(std::max(1, z.headFade)), 0., 1.);
    }
    // The amplitudes to reach, with the lanes where they are.
    void aim(double share) noexcept {
        for (std::size_t k = 0; k < partialCount; ++k) {
            auto& p = partials[k];
            p.toLeft = p.toRight = p.turnCos = p.turnSin = 0;
        }
        wide = false;
        const auto count = std::min(partialCount, limit);
        double cents = 0;
        for (std::size_t i = 0; i < laneCount; ++i) {
            const auto& lane = lanes[i];
            const auto& z = zoneOf(lane);
            const auto span = rowAt(z, lane.position);
            cents += lane.weight * centsAt(z, span) * double(settings.pitchCurve);
            const auto level = lane.level * lane.fade * share;
            const auto known = std::size_t(z.harmonicCount);
            const bool sides = !z.partialLeft.empty();
            const auto side = sides ? sideAt(z, lane.position) : Span{};
            wide = wide || sides;
            const auto inPlace = z.ratios.empty() ? double(settings.formant) : 0;
            const auto ratio = frequency / double(z.f0);
            const auto amplitudeOf = [&](double number) {
                return number >= 1 && number <= double(known)
                           ? double(cell(z.harmonics, z.harmonicCount, span, int(number) - 1))
                           : 0;
            };
            for (std::size_t k = 0; k < partialCount; ++k) {
                auto& p = partials[k];
                const auto number = double(k + 1);
                double amplitude = 0;
                if (k < count) {
                    amplitude = amplitudeOf(number);
                    if (inPlace > 0) {
                        // What the recording has at this frequency.
                        const auto source = number * ratio, lower = std::floor(source),
                                   t = source - lower;
                        amplitude =
                            amplitude * (1 - inPlace) +
                            (amplitudeOf(lower) * (1 - t) + amplitudeOf(lower + 1) * t) * inPlace;
                    }
                    amplitude *= tilts[i * maximumPartials + k] * level;
                }
                if (sides && k < known) {
                    p.toLeft +=
                        amplitude * double(cell(z.partialLeft, z.harmonicCount, side, int(k)));
                    p.toRight +=
                        amplitude * double(cell(z.partialRight, z.harmonicCount, side, int(k)));
                    p.turnCos += lane.weight * double(z.phaseCos[k]);
                    p.turnSin += lane.weight * double(z.phaseSin[k]);
                } else {
                    p.toLeft += amplitude;
                    p.toRight += amplitude;
                    p.turnCos += lane.weight;
                }
            }
        }
        const auto base = frequency * pitchRatio * std::exp2(cents / 1200);
        for (std::size_t k = 0; k < partialCount; ++k) {
            auto& p = partials[k];
            const auto hz = base * p.multiple;
            const auto audible = std::clamp((.45 * rate - hz) / (.05 * rate), 0., 1.);
            p.toLeft *= audible;
            p.toRight *= audible;
            if (const auto increment = twoPi * hz / rate; increment != p.increment) {
                p.increment = increment;
                p.stepCos = std::cos(increment);
                p.stepSin = std::sin(increment);
            }
            const auto turn = std::hypot(p.turnCos, p.turnSin);
            p.turnCos = turn > 1e-9 ? p.turnCos / turn : 1;
            p.turnSin = turn > 1e-9 ? p.turnSin / turn : 0;
        }
    }
    // The phases that the recording has when the head is there.
    [[nodiscard]] double headPhaseOf(std::size_t k, double head, bool harmonic) const noexcept {
        const auto& z = headZone();
        const auto frame = head / double(z.headRate) / double(z.frameSeconds);
        const auto number = double(k + 1);
        const auto multiple = !harmonic && k < z.ratios.size()
                                  ? double(z.ratios[k])
                                  : harmonicMultiple(number, double(z.inharmonicity));
        const auto hz = multiple * double(z.f0) * std::exp2(centsAt(z, rowAt(z, frame)) / 1200);
        return double(z.headPhase[k]) + twoPi * hz * (head - fadeStartOf(z)) / double(z.headRate);
    }
    void startString(double head) noexcept {
        const auto& lane = lanes[heaviest];
        const auto& z = zoneOf(lane);
        const auto& s = z.string;
        const auto count = std::min(s.excitationDb.size(), maximumPartials);
        const auto hz = frequency * pitchRatio;
        const auto tilt = double(settings.brightness) +
                          double(settings.velocityBrightness) * (velocity - double(z.velocity));
        for (std::size_t k = 0; k < count; ++k) {
            const auto number = double(k + 1), level = double(s.excitationDb[k]);
            amplitudes[k] =
                number * hz >= .45 * rate || level <= -190
                    ? 0
                    : std::pow(10., (level + bodyAt(s, number * hz) + tilt * octaves[k]) / 20);
            phases[k] = headed && k < z.headPhase.size() ? headPhaseOf(k, head, true)
                                                         : twoPi * std::fmod(number * golden, 1.);
        }
        string.start(s, hz, rate, double(settings.speed), double(settings.inharmonicity),
                     {amplitudes.data(), count}, {phases.data(), count});
        stringGain = 0;
        // Each side as loud as its partials there.
        stringLeft = stringRight = 1;
        if (z.partialLeft.empty())
            return;
        const auto side = sideAt(z, double(s.start));
        double toLeft = 0, toRight = 0, weight = 0;
        for (std::size_t k = 0; k < std::min(count, std::size_t(z.harmonicCount)); ++k) {
            const auto power = std::pow(10., std::min(0., double(s.excitationDb[k])) / 10);
            toLeft += power * double(cell(z.partialLeft, z.harmonicCount, side, int(k)));
            toRight += power * double(cell(z.partialRight, z.harmonicCount, side, int(k)));
            weight += power;
        }
        if (weight > 0) {
            stringLeft = toLeft / weight;
            stringRight = toRight / weight;
        }
    }

    // ---- Noise
    // Uniform, of unit variance.
    [[nodiscard]] static float draw(std::uint32_t& state) noexcept {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (float(state >> 8) / 16777215.f * 2 - 1) * std::numbers::sqrt3_v<float>;
    }
    void drawFrom(std::size_t first) noexcept {
        for (auto i = first; i < size; ++i) {
            stream[i] = draw(random);
            otherStream[i] = draw(otherRandom);
        }
    }
    void nextHop() noexcept {
        const auto hop = std::ptrdiff_t(size / 2);
        for (auto* data : {&overlap, &otherOverlap}) {
            std::copy(data->begin() + hop, data->end(), data->begin());
            std::fill(data->begin() + hop, data->end(), 0.f);
        }
        for (auto* data : {&stream, &otherStream})
            std::copy(data->begin() + hop, data->end(), data->begin());
        drawFrom(size / 2);
    }
    // Where a lane will be `ahead` frames from now.
    [[nodiscard]] double positionAhead(const Lane& lane, double ahead) const noexcept {
        const auto& z = zoneOf(lane);
        const auto last = double(z.frames - 1);
        if (headed && !lane.released) {
            const auto& h = headZone();
            const auto head = headPosition + headStep * ahead;
            if (head < double(h.headLeft.size()))
                return std::clamp(head / double(h.headRate) / double(z.frameSeconds) + lane.offset,
                                  0., last);
        }
        const auto step = double(settings.speed) / (double(z.frameSeconds) * rate);
        return std::clamp(lane.position + step * lane.direction * ahead, 0., last);
    }
    void shape(const std::vector<float>& from, std::vector<std::complex<float>>& bins) noexcept {
        for (std::size_t i = 0; i < size; ++i)
            windowed[i] = from[i] * window[i];
        (void)fft.forward(windowed, bins);
    }
    void addTo(std::vector<float>& into, const std::vector<std::complex<float>>& bins) noexcept {
        (void)fft.inverse(bins, windowed);
        for (std::size_t i = 0; i < size; ++i)
            into[i] += windowed[i] * window[i];
    }
    // One frame of white noise given the zones' densities, where they will be `ahead` frames from
    // now.
    void addNoise(double ahead) noexcept {
        for (auto* data : {&density, &rightDensity, &alike, &covered})
            std::fill(data->begin(), data->end(), 0.f);
        const auto share = headed ? shareAt(headPosition + headStep * ahead) : 1;
        bool sides = false;
        for (const auto& lane : playing()) {
            const auto& z = zoneOf(lane);
            if (!z.bandCount)
                continue;
            const auto position = positionAhead(lane, ahead);
            const auto span = rowAt(z, position);
            const bool two = !z.noiseLeft.empty();
            const auto side = two ? sideAt(z, position) : Span{};
            sides = sides || two;
            const auto level = lane.level * lane.fade * std::pow(lane.fadeRate, ahead) * share;
            std::size_t bin = 0;
            for (int band = 0; band < z.bandCount; ++band) {
                const auto low = double(z.noiseEdges[std::size_t(band)]) * lane.noiseShift,
                           high = double(z.noiseEdges[std::size_t(band) + 1]) * lane.noiseShift;
                const auto hz = [&] { return double(bin) * rate / double(size); };
                while (bin <= size / 2 && hz() < low)
                    ++bin;
                const auto power = level * level * double(cell(z.noise, z.bandCount, span, band));
                const auto toLeft =
                    float(power * (two ? double(cell(z.noiseLeft, z.bandCount, side, band)) : 1));
                const auto toRight =
                    float(power * (two ? double(cell(z.noiseRight, z.bandCount, side, band)) : 1));
                const auto same =
                    float(lane.weight * (two ? double(z.noiseCoherence[std::size_t(band)]) : 1));
                for (; bin <= size / 2 && hz() < high; ++bin) {
                    density[bin] += toLeft;
                    rightDensity[bin] += toRight;
                    alike[bin] += same;
                    covered[bin] += float(lane.weight);
                }
            }
        }
        const auto gainOf = [&](float power) {
            return float(std::sqrt(double(power) * rate * .5));
        };
        shape(stream, spectrum);
        if (sides) {
            // The right side: part of the left one's noise, part of its own.
            shape(otherStream, otherSpectrum);
            for (std::size_t bin = 0; bin <= size / 2; ++bin) {
                const auto same =
                    covered[bin] > 0 ? std::clamp(alike[bin] / covered[bin], 0.f, 1.f) : 1.f;
                rightSpectrum[bin] =
                    gainOf(rightDensity[bin]) *
                    (same * spectrum[bin] + std::sqrt(1 - same * same) * otherSpectrum[bin]);
            }
        }
        for (std::size_t bin = 0; bin <= size / 2; ++bin)
            spectrum[bin] *= gainOf(density[bin]);
        if (sides) {
            addTo(overlap, spectrum);
            addTo(otherOverlap, rightSpectrum);
        } else {
            (void)fft.inverse(spectrum, windowed);
            for (std::size_t i = 0; i < size; ++i) {
                const auto value = windowed[i] * window[i];
                overlap[i] += value;
                otherOverlap[i] += value;
            }
        }
    }

    // ---- Note
    void begin(const SoundModel& played_, const SoundModelSettings& settings_, double note_,
               double velocity_) noexcept {
        silence();
        const auto choice = choose(played_.zones(), note_, velocity_);
        model = &played_;
        settings = settings_;
        note = note_;
        velocity = velocity_;
        frequency = 440 * std::exp2((note - 69) / 12);
        pitchRatio = 1;
        played = 0;
        laneCount = choice.count;
        heaviest = partialCount = 0;
        for (std::size_t i = 0; i < laneCount; ++i) {
            lanes[i] = {};
            lanes[i].zone = choice.zones[i];
            lanes[i].weight = choice.weights[i];
            partialCount = std::max(partialCount, std::size_t(zoneOf(lanes[i]).harmonicCount));
            if (lanes[i].weight > lanes[heaviest].weight)
                heaviest = i;
        }
        partialCount = std::min(partialCount, maximumPartials);
        const auto& main = headZone();
        for (auto& lane : playing()) {
            const auto& z = zoneOf(lane);
            lane.offset = lane.position = double(z.onset - main.onset) / double(z.frameSeconds);
        }
        stringed = !main.string.excitationDb.empty();
        stringGain = headPosition = headStep = 0;
        headMet = false;
        headed = hasHead(main);
        if (headed)
            headStep = double(main.headRate) / rate *
                       std::pow(frequency / double(main.f0), double(settings.attackPitch));
        refresh();
        for (std::size_t k = 0; k < partialCount; ++k) {
            const auto phase = twoPi * std::fmod(double(k + 1) * golden, 1.);
            partials[k].cos = std::cos(phase);
            partials[k].sin = std::sin(phase);
        }
        aim(shareAt(0));
        for (std::size_t k = 0; k < partialCount; ++k) {
            partials[k].fromLeft = partials[k].toLeft;
            partials[k].fromRight = partials[k].toRight;
        }
        // A noise frame centred on the start and the next one: the first hop is whole.
        drawFrom(0);
        std::fill(overlap.begin(), overlap.end(), 0.f);
        std::fill(otherOverlap.begin(), otherOverlap.end(), 0.f);
        addNoise(0);
        nextHop();
        addNoise(double(size / 2));
        noiseRead = 0;
        active = true;
    }
    // Moves a lane over the block and adds its attack. True once it has nothing left to play.
    [[nodiscard]] bool advance(Lane& lane, bool keyUp, bool heading) noexcept {
        const auto& z = zoneOf(lane);
        const auto last = double(z.frames - 1);
        const bool loops = z.loopEnd > z.loopStart;
        if (keyUp && !lane.released) {
            lane.released = true;
            const bool recorded = loops && z.release >= 0;
            if (recorded) {
                lane.position = double(z.release);
                lane.direction = 1;
            }
            const auto chosen = double(settings.releaseSeconds);
            const auto seconds = chosen >= 0 ? std::max(.005, chosen) : recorded ? 0 : .3;
            lane.fadeRate = seconds > 0 ? std::exp(std::log(1e-3) / (seconds * rate)) : 1;
        }
        const auto step = double(settings.speed) / (double(z.frameSeconds) * rate);
        const auto attackLast = headed || z.attack.empty() ? -1. : double(z.attack.size()) - 1;
        const auto attackGain = double(settings.attack) * double(z.attackGain) * lane.level;
        const auto& h = headZone();
        for (std::size_t i = 0; i < controlFrames; ++i) {
            if (attackGain > 0 && lane.attackPosition < attackLast) {
                const auto lower = std::size_t(lane.attackPosition);
                const auto a = double(z.attack[lower]), b = double(z.attack[lower + 1]);
                const auto value =
                    attackGain * lane.fade * (a + (b - a) * (lane.attackPosition - double(lower)));
                left[i] += value;
                right[i] += value;
            }
            lane.attackPosition += lane.attackStep;
            lane.fade *= lane.fadeRate;
            const auto head = headPosition + headStep * double(i + 1);
            if (heading && !lane.released && head < double(h.headLeft.size())) {
                lane.position = std::min(
                    head / double(h.headRate) / double(z.frameSeconds) + lane.offset, last);
                continue;
            }
            auto next = lane.position + step * lane.direction;
            if (!lane.released && loops) {
                if (lane.direction > 0 && next >= double(z.loopEnd)) {
                    next = 2 * double(z.loopEnd) - next;
                    lane.direction = -1;
                } else if (lane.direction < 0 && next <= double(z.loopStart)) {
                    next = 2 * double(z.loopStart) - next;
                    lane.direction = 1;
                }
            }
            lane.position = std::min(next, last);
        }
        return ((lane.released || !loops) && lane.position >= last &&
                lane.attackPosition >= attackLast) ||
               lane.fade < 1e-4;
    }
    [[nodiscard]] double level() const noexcept {
        double sum = 0;
        for (std::size_t i = 0; i < laneCount; ++i)
            sum += lanes[i].level;
        return sum;
    }
    void addHead() noexcept {
        const auto& z = headZone();
        const auto gain = level() * lanes[heaviest].fade * double(settings.attack);
        const auto& a = z.headLeft;
        const auto& b = z.headRight.empty() ? z.headLeft : z.headRight;
        for (std::size_t i = 0; i < controlFrames && gain > 0; ++i) {
            const auto head = headPosition + headStep * double(i);
            if (head >= double(a.size()) - 1)
                break;
            const auto lower = std::size_t(head);
            const auto t = head - double(lower), now = gain * (1 - shareAt(head));
            left[i] += now * (double(a[lower]) + (double(a[lower + 1]) - double(a[lower])) * t);
            right[i] += now * (double(b[lower]) + (double(b[lower + 1]) - double(b[lower])) * t);
        }
    }
    void addString(double headStart) noexcept {
        if (!string.running() && (!headed || headMet))
            startString(headStart);
        if (!string.running())
            return;
        const auto target =
            double(settings.harmonics) * level() * lanes[heaviest].fade * shareAt(headPosition);
        for (std::size_t i = 0; i < controlFrames; ++i) {
            const auto value = string.next() * (stringGain + (target - stringGain) * double(i) /
                                                                 double(controlFrames));
            left[i] += value * stringLeft;
            right[i] += value * stringRight;
        }
        stringGain = target;
    }
    void addPartials() noexcept {
        aim(shareAt(headPosition));
        std::array<double, controlFrames> sumLeft{}, sumRight{};
        constexpr std::size_t lanesOf = 4;
        for (std::size_t k = 0; k < partialCount; ++k) {
            auto& p = partials[k];
            // By powers of the step: its square, its fourth power.
            const auto twiceCos = p.stepCos * p.stepCos - p.stepSin * p.stepSin,
                       twiceSin = 2 * p.stepCos * p.stepSin,
                       fourCos = twiceCos * twiceCos - twiceSin * twiceSin,
                       fourSin = 2 * twiceCos * twiceSin;
            if (settings.harmonics > 0 &&
                std::max({p.fromLeft, p.toLeft, p.fromRight, p.toRight}) > 1e-7) {
                // Four frames at a time, each on its own phasor.
                std::array<double, lanesOf> c{p.cos}, s{p.sin};
                for (std::size_t j = 1; j < lanesOf; ++j) {
                    c[j] = c[j - 1] * p.stepCos - s[j - 1] * p.stepSin;
                    s[j] = s[j - 1] * p.stepCos + c[j - 1] * p.stepSin;
                }
                const auto riseLeft = (p.toLeft - p.fromLeft) / double(controlFrames),
                           riseRight = (p.toRight - p.fromRight) / double(controlFrames);
                std::array<double, lanesOf> nowLeft, nowRight;
                for (std::size_t j = 0; j < lanesOf; ++j) {
                    nowLeft[j] = p.fromLeft + riseLeft * double(j);
                    nowRight[j] = p.fromRight + riseRight * double(j);
                }
                for (std::size_t i = 0; i < controlFrames; i += lanesOf) {
                    for (std::size_t j = 0; j < lanesOf; ++j)
                        sumLeft[i + j] += nowLeft[j] * s[j];
                    if (wide)
                        for (std::size_t j = 0; j < lanesOf; ++j)
                            sumRight[i + j] += nowRight[j] * (s[j] * p.turnCos + c[j] * p.turnSin);
                    for (std::size_t j = 0; j < lanesOf; ++j) {
                        const auto turned = c[j] * fourCos - s[j] * fourSin;
                        s[j] = s[j] * fourCos + c[j] * fourSin;
                        c[j] = turned;
                        nowLeft[j] += riseLeft * double(lanesOf);
                        nowRight[j] += riseRight * double(lanesOf);
                    }
                }
                p.cos = c[0];
                p.sin = s[0];
            } else {
                // Silent, its phase goes on.
                const auto angle = p.increment * double(controlFrames), ca = std::cos(angle),
                           sa = std::sin(angle), turned = p.cos * ca - p.sin * sa;
                p.sin = p.sin * ca + p.cos * sa;
                p.cos = turned;
            }
            const auto norm = 1.5 - .5 * (p.cos * p.cos + p.sin * p.sin);
            p.cos *= norm;
            p.sin *= norm;
            p.fromLeft = p.toLeft;
            p.fromRight = p.toRight;
        }
        // Without a head, a 2 ms onset.
        for (std::size_t i = 0; i < controlFrames; ++i) {
            const auto gain = double(settings.harmonics) *
                              (headed ? 1 : std::min(1., double(played + i) / (.002 * rate)));
            left[i] += gain * sumLeft[i];
            right[i] += gain * (wide ? sumRight : sumLeft)[i];
        }
    }
    void renderBlock() noexcept {
        left = right = {};
        read = 0;
        if (changed)
            refresh();
        const bool keyUp = std::exchange(releaseAsked, false);
        const auto headStart = headPosition,
                   headLength = headed ? double(headZone().headLeft.size()) : 0;
        const bool heading = headed && headStart < headLength;
        // The model comes in within this block: at the recording's phases.
        if (heading && !headMet &&
            headStart + headStep * double(controlFrames) >= fadeStartOf(headZone())) {
            for (std::size_t k = 0; k < std::min(partialCount, headZone().headPhase.size()); ++k) {
                const auto phase = headPhaseOf(k, headStart, false);
                partials[k].cos = std::cos(phase);
                partials[k].sin = std::sin(phase);
            }
            headMet = true;
        }
        bool finished = true;
        for (auto& lane : playing())
            finished = advance(lane, keyUp, heading) && finished;
        if (heading) {
            addHead();
            headPosition = headStart + headStep * double(controlFrames);
            finished = finished && headPosition >= headLength;
        }
        if (stringed)
            addString(headStart);
        else if (partialCount)
            addPartials();
        for (std::size_t i = 0; i < controlFrames; ++i) {
            if (noiseRead == size / 2) {
                nextHop();
                // The lanes are already at the end of this block.
                addNoise(double(size / 2 + i) - double(controlFrames));
                noiseRead = 0;
            }
            left[i] += double(settings.noise) * double(overlap[noiseRead]);
            right[i] += double(settings.noise) * double(otherOverlap[noiseRead]);
            ++noiseRead;
        }
        played += controlFrames;
        if (finished)
            active = false;
    }
};
SoundModelVoice::SoundModelVoice() = default;
SoundModelVoice::~SoundModelVoice() = default;
SoundModelVoice::SoundModelVoice(SoundModelVoice&&) noexcept = default;
SoundModelVoice& SoundModelVoice::operator=(SoundModelVoice&&) noexcept = default;
Status SoundModelVoice::prepare(double sampleRate, const SoundModelVoiceConfig& config,
                                CpuBackend backend) noexcept {
    if (!(sampleRate >= 8000 && sampleRate <= 768000))
        return Status::invalid_spec;
    if (!config.maximumPartials || config.maximumPartials > 1024)
        return Status::invalid_argument;
    try {
        auto next = std::make_unique<State>();
        auto& s = *next;
        s.rate = sampleRate;
        s.maximumPartials = s.limit = config.maximumPartials;
        s.partials.resize(config.maximumPartials);
        s.tilts.resize(config.maximumPartials * maximumLanes);
        s.amplitudes.resize(config.maximumPartials);
        s.phases.resize(config.maximumPartials);
        for (std::size_t k = 0; k < config.maximumPartials; ++k)
            s.octaves.push_back(std::log2(double(k + 1)));
        // Noise frames of about 21 ms.
        s.size = std::size_t(1) << std::llround(std::log2(.0213 * sampleRate));
        if (const auto status = s.fft.prepare(s.size, backend); status != Status::ok)
            return status;
        for (std::size_t i = 0; i < s.size; ++i)
            s.window.push_back(
                float(std::sqrt(.5 - .5 * std::cos(twoPi * double(i) / double(s.size)))));
        for (auto* data : {&s.windowed, &s.stream, &s.otherStream, &s.overlap, &s.otherOverlap})
            data->resize(s.size);
        for (auto* data : {&s.spectrum, &s.otherSpectrum, &s.rightSpectrum})
            data->resize(s.fft.bins());
        for (auto* data : {&s.density, &s.rightDensity, &s.alike, &s.covered})
            data->resize(s.fft.bins());
        // Never zero, which would stay zero.
        s.random = 0x9e3779b9u ^ (config.seed * 0x2545f491u);
        s.otherRandom = 0x85ebca6bu ^ (config.seed * 0x9e3779b1u);
        s.random += s.random == 0;
        s.otherRandom += s.otherRandom == 0;
        s.string.prepare(sampleRate);
        state_ = std::move(next);
        return Status::ok;
    } catch (...) {
        return Status::allocation_failed;
    }
}
Status SoundModelVoice::start(const SoundModel& model, const SoundModelSettings& settings,
                              double note, double velocity) noexcept {
    if (!state_)
        return Status::not_prepared;
    if (!validSettings(settings) || !(note >= 0 && note <= 127) ||
        !(velocity >= 0 && velocity <= 1))
        return Status::invalid_argument;
    state_->begin(model, settings, note, velocity);
    return Status::ok;
}
void SoundModelVoice::release() noexcept {
    if (active())
        state_->releaseAsked = true;
}
Status SoundModelVoice::setSettings(const SoundModelSettings& settings) noexcept {
    if (!state_)
        return Status::not_prepared;
    if (!validSettings(settings))
        return Status::invalid_argument;
    state_->settings = settings;
    state_->changed = true;
    return Status::ok;
}
void SoundModelVoice::setModel(const SoundModel& model) noexcept {
    if (!active())
        return;
    auto& s = *state_;
    for (const auto& lane : s.playing())
        if (lane.zone >= model.zones().size())
            return s.silence();
    s.model = &model;
    s.changed = true;
    s.headed = s.headed && hasHead(s.headZone());
    s.stringed = s.stringed && !s.headZone().string.excitationDb.empty();
}
Status SoundModelVoice::setPitchRatio(double ratio) noexcept {
    if (!state_)
        return Status::not_prepared;
    if (!(ratio >= 1. / 16 && ratio <= 16))
        return Status::invalid_argument;
    state_->pitchRatio = ratio;
    return Status::ok;
}
void SoundModelVoice::setPartialLimit(std::size_t limit) noexcept {
    if (state_)
        state_->limit = limit;
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status SoundModelVoice::render(AudioBlock<T> output) noexcept {
    if (!state_)
        return Status::not_prepared;
    if (!output.isValid())
        return Status::invalid_argument;
    if (!output.channels() || output.channels() > 2)
        return Status::channel_mismatch;
    auto& s = *state_;
    for (std::size_t done = 0; done < output.frames();) {
        if (s.read == controlFrames) {
            if (!s.active) {
                for (std::size_t ch = 0; ch < output.channels(); ++ch)
                    std::ranges::fill(output.channel(ch).subspan(done), T{});
                break;
            }
            s.renderBlock();
        }
        const auto count = std::min(output.frames() - done, controlFrames - s.read);
        const auto first = output.channel(0).subspan(done, count);
        if (output.channels() == 1)
            for (std::size_t i = 0; i < count; ++i)
                first[i] = T(.5 * (s.left[s.read + i] + s.right[s.read + i]));
        else {
            const auto second = output.channel(1).subspan(done, count);
            for (std::size_t i = 0; i < count; ++i) {
                first[i] = T(s.left[s.read + i]);
                second[i] = T(s.right[s.read + i]);
            }
        }
        s.read += count;
        done += count;
    }
    return Status::ok;
}
bool SoundModelVoice::active() const noexcept {
    return state_ && (state_->active || state_->read < controlFrames);
}
void SoundModelVoice::reset() noexcept {
    if (state_)
        state_->silence();
}
template Status SoundModelVoice::render(AudioBlock<float>) noexcept;
template Status SoundModelVoice::render(AudioBlock<double>) noexcept;
} // namespace cydsp
