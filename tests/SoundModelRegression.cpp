// Sound models: CyDaw's own values, partials, noises and sides measured, loops, releases, heads,
// strings, quality, live changes, refused tables, allocations.
#include "SoundModelTestTools.h"
#include "data/soundmodel/CyDawReference.inc"
#include <algorithm>
#include <complex>
#include <cydsp/CyDSP.h>
#include <functional>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>
void runRealtimeAudit(void (*function)(void*) noexcept, void* context);
namespace {
using namespace cydsp;
using namespace soundmodeltest;
using Model = std::shared_ptr<const SoundModel>;
constexpr double rate = 48000, tau = 2 * std::numbers::pi;
void require(bool value, const std::string& message) {
    if (!value)
        throw std::runtime_error("sound model: " + message);
}
void check(Status status, const char* message) {
    require(status == Status::ok, std::string(message) + ", status " + std::to_string(int(status)));
}
Model created(std::vector<SoundModelZone> zones) {
    Model result;
    check(SoundModel::create(std::move(zones), result), "create");
    return result;
}
struct Sides {
    std::vector<double> left, right;
};
SoundModelVoice prepared(double sampleRate = rate, const SoundModelVoiceConfig& config = {}) {
    SoundModelVoice voice;
    check(voice.prepare(sampleRate, config), "prepare");
    return voice;
}
template <class T = double>
void play(SoundModelVoice& voice, Sides& heard, std::size_t frames, std::size_t block = 512) {
    std::vector<T> left(block), right(block);
    while (frames) {
        const auto count = std::min(frames, block);
        std::array<T*, 2> out{left.data(), right.data()};
        check(voice.render(AudioBlock<T>(out.data(), 2, count)), "render");
        for (std::size_t i = 0; i < count; ++i) {
            heard.left.push_back(double(left[i]));
            heard.right.push_back(double(right[i]));
        }
        frames -= count;
    }
}
void sameAsCyDaw(CpuBackend backend) {
    std::size_t index = 0;
    for (const auto& n : referenceNotes()) {
        const auto model_ = created(model(n.model));
        SoundModelVoice voice;
        check(voice.prepare(n.sampleRate, {}, backend), "prepare");
        check(voice.start(*model_, n.settings, n.note, n.velocity), "start");
        check(voice.setPitchRatio(n.pitchRatio), "pitch ratio");
        Sides heard;
        play(voice, heard, referenceRelease);
        voice.release();
        play(voice, heard, referenceFrames - referenceRelease);
        for (std::size_t i = 0; i < 32; ++i) {
            const auto at = i * referenceStep;
            const auto gap = std::max(std::abs(heard.left[at] - cydawReference[index][i][0]),
                                      std::abs(heard.right[at] - cydawReference[index][i][1]));
            require(gap < 3e-6, "note " + std::to_string(index) + ", frame " + std::to_string(at) +
                                    ": " + std::to_string(gap) + " away from CyDaw");
        }
        ++index;
    }
}
// The amplitude and the phase of a sine in a sound.
std::complex<double> sineAt(const std::vector<double>& x, std::size_t first, std::size_t count,
                            double hz, double sampleRate = rate) {
    std::complex<double> sum = 0;
    double weight = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const double w = .5 - .5 * std::cos(tau * (double(i) + .5) / double(count));
        sum += w * x[first + i] * std::polar(1., -tau * hz * double(first + i) / sampleRate);
        weight += w;
    }
    return 2. * sum / weight;
}
SoundModelZone steady(int partials, double level, double density = 0) {
    SoundModelZone z;
    z.rootNote = 57;
    z.f0 = 220;
    z.velocity = .5f;
    z.frames = 400;
    z.harmonicCount = partials;
    z.harmonics.assign(std::size_t(400 * partials), float(level));
    if (density > 0) {
        z.bandCount = 1;
        z.noiseEdges = {2000, 6000};
        z.noise.assign(400, float(density));
    }
    return z;
}
void partialsAndNoise() {
    auto zone = steady(12, .05);
    zone.inharmonicity = 3e-4f;
    const auto stiff = created({zone});
    zone.inharmonicity = 0;
    zone.ratios = {1, 2.76f, 5.4f, 8.93f, 13.3f, 18.6f, 20, 21, 22, 23, 24, 25};
    const auto bar = created({zone});
    for (const double note_ : {57., 62.5}) {
        const auto f0 = 220 * std::exp2((note_ - 57) / 12);
        for (const auto& [model_, free] : {std::pair{stiff, false}, std::pair{bar, true}}) {
            auto voice = prepared();
            check(voice.start(*model_, {}, note_, .5), "start");
            Sides heard;
            play(voice, heard, 40000);
            for (int k = 1; k <= 12; ++k) {
                const auto multiple = free ? double(zone.ratios[std::size_t(k - 1)])
                                           : k * std::sqrt(1 + 3e-4 * k * k);
                const auto level = std::abs(sineAt(heard.left, 5000, 30000, f0 * multiple));
                require(std::abs(level / .05 - 1) < .002,
                        "partial " + std::to_string(k) + ": " + std::to_string(level));
            }
            require(heard.left == heard.right, "both sides the same");
        }
    }
    // 16 dB between velocities 1/3 apart, for 48 over the whole range.
    SoundModelSettings loud;
    loud.velocityDb = 48;
    loud.velocityBrightness = 0;
    std::array<double, 2> levels{};
    for (const int i : {0, 1}) {
        auto voice = prepared();
        check(voice.start(*stiff, loud, 57, .5 + i / 3.), "start");
        Sides heard;
        play(voice, heard, 20000);
        levels[std::size_t(i)] = std::abs(sineAt(heard.left, 5000, 10000, 220));
    }
    require(std::abs(20 * std::log10(levels[1] / levels[0]) - 16) < .02, "velocity");
    // A density of 1e-6 over 4 kHz: a power of 0.004.
    const auto noisy = created({steady(0, 0, 1e-6)});
    std::array<std::vector<double>, 2> noises;
    for (const std::uint32_t seed : {0u, 7u}) {
        auto voice = prepared(rate, {96, seed});
        check(voice.start(*noisy, {}, 57, .5), "start");
        Sides heard;
        play(voice, heard, 150000);
        double power = 0;
        for (const auto value : heard.left)
            power += value * value;
        power /= double(heard.left.size());
        require(std::abs(power / .004 - 1) < .05, "noise power " + std::to_string(power));
        noises[seed != 0] = heard.left;
    }
    double together = 0;
    for (std::size_t i = 0; i < noises[0].size(); ++i)
        together += noises[0][i] * noises[1][i];
    require(std::abs(together / double(noises[0].size())) < .0002, "seeds give other noises");
}
void sides() {
    auto zone = steady(3, .1);
    zone.stereoFrames = {0};
    zone.partialLeft = {1.2f, .5f, 1};
    zone.partialRight = {.75f, 1.32f, 1};
    zone.phaseCos = {0, -1, 1};
    zone.phaseSin = {1, 0, 0};
    zone.noiseLeft = {};
    auto voice = prepared();
    const auto model_ = created({zone});
    check(voice.start(*model_, {}, 57, .5), "start");
    Sides heard;
    play(voice, heard, 30000);
    const std::array<double, 3> turns{tau / 4, tau / 2, 0};
    for (std::size_t k = 0; k < 3; ++k) {
        const auto left = sineAt(heard.left, 4000, 24000, 220. * double(k + 1)),
                   right = sineAt(heard.right, 4000, 24000, 220. * double(k + 1));
        require(std::abs(std::abs(left) - .1 * double(zone.partialLeft[k])) < 1e-4 &&
                    std::abs(std::abs(right) - .1 * double(zone.partialRight[k])) < 1e-4,
                "level of each side");
        require(std::abs(std::arg(right / left * std::polar(1., -turns[k]))) < .002,
                "phase between the sides");
    }
    // In mono, their mean.
    auto mono = prepared();
    check(mono.start(*model_, {}, 57, .5), "start");
    std::vector<float> one(30000);
    float* data = one.data();
    check(mono.render(AudioBlock<float>(&data, 1, one.size())), "mono");
    for (std::size_t i = 0; i < one.size(); ++i)
        require(one[i] == float(.5 * (heard.left[i] + heard.right[i])), "mono is the mean");
}
void timeline() {
    // Without a loop, four seconds of frames, then nothing.
    auto zone = steady(1, .1);
    const auto once = created({zone});
    auto voice = prepared();
    check(voice.start(*once, {}, 57, .5), "start");
    Sides heard;
    play(voice, heard, std::size_t(3.9 * rate));
    require(voice.active(), "still playing");
    play(voice, heard, std::size_t(.2 * rate));
    require(!voice.active() && heard.left.back() == 0, "ends with its frames");
    // Looped, as long as the key is down; then the release asked for.
    zone.loopStart = 100;
    zone.loopEnd = 200;
    const auto looped = created({zone});
    SoundModelSettings settings;
    settings.releaseSeconds = .1f;
    check(voice.start(*looped, settings, 57, .5), "start");
    heard = {};
    play(voice, heard, std::size_t(9 * rate));
    require(voice.active() &&
                std::abs(std::abs(sineAt(heard.left, 400000, 20000, 220)) - .1) < 1e-4,
            "held by its loop");
    voice.release();
    heard = {};
    play(voice, heard, std::size_t(.2 * rate));
    double after = 0;
    for (std::size_t i = std::size_t(.1 * rate); i < heard.left.size(); ++i)
        after = std::max(after, std::abs(heard.left[i]));
    require(after < 1.2e-4 && !voice.active(), "released: -60 dB in the time asked for");
    // A head at the recorded pitch and rate is played as it is.
    addHead(zone, 3000);
    zone.headRate = 48000;
    const auto headed = created({zone});
    check(voice.start(*headed, {}, 57, .5), "start");
    heard = {};
    play(voice, heard, 2300);
    for (std::size_t i = 0; i < heard.left.size(); ++i)
        require(std::abs(heard.left[i] - double(zone.headLeft[i])) < 1e-7 &&
                    std::abs(heard.right[i] - double(zone.headRight[i])) < 1e-7,
                "the head is the recording");
}
void strings() {
    const auto model_ = created(model(1));
    for (const double note_ : {40., 52., 71.3}) {
        auto voice = prepared();
        SoundModelSettings settings;
        settings.noise = 0;
        check(voice.start(*model_, settings, note_, .7), "start");
        Sides heard;
        play(voice, heard, 48000);
        // The pitch, by the phase of its fundamental a tenth of a second later.
        const auto hz = 440 * std::exp2((note_ - 69) / 12);
        const auto a = sineAt(heard.left, 4000, 9600, hz), b = sineAt(heard.left, 8800, 9600, hz);
        const auto cents = 1200 * std::log2(1 + std::arg(b / a) / tau / .1 / hz);
        require(std::abs(cents) < 1.5, "string off by " + std::to_string(cents) + " cents");
        // Each turn loses the gain, the shelf twice and the two dips, a tenth of a second long.
        const auto z = std::polar(1., -tau * hz / rate);
        const auto shelf = std::abs((.7 / .9) * (1. - .1 * z) / (1. - .3 * z));
        auto turn = .996 * shelf * shelf;
        for (const auto& [centre, q, db] :
             {std::array{420., 2., -1.}, std::array{1900., 3., -.5}}) {
            const auto w = tau * centre / rate, a0 = std::sin(w) / (2 * q),
                       amount = std::pow(10., db / 40);
            const auto b1 = -2 * std::cos(w);
            turn *= std::abs((1 + a0 * amount + b1 * z + (1 - a0 * amount) * z * z) /
                             (1 + a0 / amount + b1 * z + (1 - a0 / amount) * z * z));
        }
        const auto lost = 20 * std::log10(std::abs(b / a)), wanted = 2 * hz * std::log10(turn);
        require(std::abs(lost / wanted - 1) < .02,
                "a string loses " + std::to_string(lost) + " dB, not " + std::to_string(wanted));
    }
}
void quality() {
    const auto model_ = created({steady(40, .01)});
    for (const bool live : {false, true}) {
        auto voice = prepared(rate, {live ? 96u : 10u});
        if (live)
            voice.setPartialLimit(10);
        check(voice.start(*model_, {}, 45, .5), "start");
        Sides heard;
        play(voice, heard, 20000);
        const auto level = [&](int k) {
            return std::abs(sineAt(heard.left, 5000, 12000, 110. * k));
        };
        require(std::abs(level(10) - .01) < 1e-4 && level(11) < 1e-5, "ten partials");
        if (!live)
            continue;
        voice.setPartialLimit(40);
        heard = {};
        play(voice, heard, 20000);
        require(std::abs(level(11) - .01) < 1e-4 && std::abs(level(40) - .01) < 1e-4,
                "all of them again");
    }
}
void liveChanges() {
    const auto model_ = created(model(0)), again = created(model(0)),
               single = created({note(48, .5f, 9, 1)});
    // The same whatever the blocks, in float as in double.
    std::vector<Sides> heard(3);
    for (std::size_t i = 0; i < 3; ++i) {
        auto voice = prepared();
        check(voice.start(*model_, {}, 54, .8), "start");
        for (int part = 0; part < 2; ++part) {
            if (i < 2)
                play(voice, heard[i], 9600, i ? 37 : 512);
            else
                play<float>(voice, heard[i], 9600, 100);
            voice.release();
            if (i == 1)
                voice.setModel(*again); // The same one: nothing changes.
        }
    }
    require(heard[0].left == heard[1].left && heard[0].right == heard[1].right,
            "blocks change the sound");
    for (std::size_t i = 0; i < heard[0].left.size(); ++i)
        require(heard[2].left[i] == double(float(heard[0].left[i])), "float is double, rounded");
    // A setting changed at once goes there without a click.
    const auto tone = created({steady(1, .1)});
    auto voice = prepared();
    check(voice.start(*tone, {}, 57, .5), "start");
    Sides one;
    play(voice, one, 4800);
    SoundModelSettings brighter;
    brighter.velocityDb = 0;
    brighter.brightness = 12;
    check(voice.setSettings(brighter), "settings");
    check(voice.setPitchRatio(1.5), "bend");
    play(voice, one, 4800);
    double steepest = 0;
    for (std::size_t i = 200; i < one.left.size(); ++i)
        steepest = std::max(steepest, std::abs(one.left[i] - one.left[i - 1]));
    require(steepest < .1 * tau * 330 / rate * 1.02, "a change clicks");
    require(std::abs(std::abs(sineAt(one.left, 5200, 4000, 330)) - .1) < 5e-4, "bent");
    // A version of the model without the zone being played.
    check(voice.start(*model_, {}, 60, .7), "start");
    voice.setModel(*single);
    require(!voice.active(), "a zone that is gone");
    check(voice.start(*model_, {}, 60, .7), "start");
    voice.reset();
    require(!voice.active(), "reset");
    Sides silent;
    play(voice, silent, 100);
    require(std::ranges::all_of(silent.left, [](double x) { return x == 0; }), "silent");
}
void refusals() {
    Model kept;
    const auto refused = [&](const std::function<void(SoundModelZone&)>& spoil, const char* what,
                             int which = 0, std::size_t zone = 1) {
        auto zones = model(which);
        spoil(zones[zone]);
        require(SoundModel::create(std::move(zones), kept) == Status::invalid_argument && !kept,
                std::string("accepted: ") + what);
    };
    require(SoundModel::create({}, kept) == Status::invalid_argument, "no zone");
    using Z = SoundModelZone;
    constexpr auto nan = std::numeric_limits<float>::quiet_NaN();
    refused([](Z& z) { z.harmonics.pop_back(); }, "partials cut");
    refused([](Z& z) { z.harmonics[3] = nan; }, "partial not a number");
    refused([](Z& z) { z.harmonics[3] = -1; }, "negative partial");
    refused([](Z& z) { z.noise.pop_back(); }, "noise cut");
    refused([](Z& z) { z.noiseEdges[1] = 100; }, "edges out of order");
    refused([](Z& z) { z.noiseEdges.pop_back(); }, "an edge missing");
    refused([](Z& z) { z.pitchCents.pop_back(); }, "pitch cut");
    refused([](Z& z) { z.f0 = 0; }, "no pitch");
    refused([](Z& z) { z.frames = 0; }, "no frame");
    refused([](Z& z) { z.frames = 1 << 30; }, "too many frames");
    refused([](Z& z) { z.frameSeconds = 0; }, "frames without length");
    refused([](Z& z) { z.rootNote = 128; }, "root note");
    refused([](Z& z) { z.velocity = 1.1f; }, "velocity");
    refused([](Z& z) { z.harmonicCount = -1; }, "negative count");
    refused([](Z& z) { z.stereoFrames.back() = z.frames; }, "a side past the end");
    refused([](Z& z) { z.partialRight.pop_back(); }, "a side cut");
    refused([](Z& z) { z.phaseCos.pop_back(); }, "phases cut");
    refused([](Z& z) { z.noiseCoherence.pop_back(); }, "coherence cut");
    refused([](Z& z) { z.headRight.pop_back(); }, "head cut");
    refused([](Z& z) { z.headRate = 0; }, "head rate");
    refused([](Z& z) { z.headFade = -1; }, "head fade");
    refused([](Z& z) { z.keyFrames[1] = 0; }, "key frames out of order", 0, 2);
    refused([](Z& z) { z.keyFrames.back() = 98; }, "key frames short of the end", 0, 2);
    refused([](Z& z) { z.loopEnd = z.frames; }, "loop past the end", 0, 2);
    refused([](Z& z) { z.loopStart = -1; }, "half a loop", 0, 2);
    refused([](Z& z) { z.release = z.frames; }, "release past the end", 0, 2);
    refused([](Z& z) { z.ratios[4] = 0; }, "ratio", 0, 2);
    refused([](Z& z) { z.attack[4] = nan; }, "attack", 0, 2);
    refused([](Z& z) { z.string.pole = 1; }, "unstable string", 1, 0);
    refused([](Z& z) { z.string.gain = 1.1f; }, "growing string", 1, 0);
    refused([](Z& z) { z.string.dips.resize(4, {500, 1, -1}); }, "too many dips", 1, 0);
    refused([](Z& z) { z.string.dips[0].db = 1; }, "a dip that adds", 1, 0);
    refused([](Z& z) { z.string.bodyDb.pop_back(); }, "body cut", 1, 0);
    refused([](Z& z) { z.string.stages = 5; }, "too many stages", 1, 0);

    const auto good = created(model(0));
    SoundModelVoice voice;
    std::array<double, 64> data{};
    std::array<double*, 3> out{data.data(), data.data(), data.data()};
    require(voice.start(*good, {}, 60, .5) == Status::not_prepared && !voice.active() &&
                voice.render(AudioBlock<double>(out.data(), 1, 64)) == Status::not_prepared,
            "not prepared");
    require(voice.prepare(4000) == Status::invalid_spec &&
                voice.prepare(rate, {0}) == Status::invalid_argument &&
                voice.prepare(rate, {1025}) == Status::invalid_argument,
            "refused preparation");
    check(voice.prepare(rate), "prepare");
    SoundModelSettings wrong;
    wrong.speed = 0;
    require(voice.start(*good, wrong, 60, .5) == Status::invalid_argument &&
                voice.start(*good, {}, -1, .5) == Status::invalid_argument &&
                voice.start(*good, {}, 60, double(nan)) == Status::invalid_argument &&
                voice.setSettings(wrong) == Status::invalid_argument &&
                voice.setPitchRatio(0) == Status::invalid_argument && !voice.active(),
            "refused notes");
    require(voice.render(AudioBlock<double>(out.data(), 3, 64)) == Status::channel_mismatch,
            "three sides");
    // Every note and velocity finds its zones.
    for (double n = 0; n <= 127; n += 6.35)
        for (const double velocity : {0., .4, .65, 1.}) {
            check(voice.start(*good, {}, n, velocity), "start anywhere");
            Sides heard;
            play(voice, heard, 256);
            require(std::ranges::all_of(heard.left, [](double x) { return std::abs(x) < 10; }),
                    "sound anywhere");
        }
}
void allocationFree() {
    struct Audit {
        Model first = created(model(0)), second = created(model(1));
        SoundModelVoice voice = prepared();
        std::array<float, 480> left{}, right{};
        std::array<float*, 2> out{left.data(), right.data()};
        bool failed = false;
    } audit;
    runRealtimeAudit(
        [](void* context) noexcept {
            auto& a = *static_cast<Audit*>(context);
            for (int i = 0; i < 12; ++i) {
                SoundModelSettings settings;
                settings.formant = float(i % 2);
                a.failed |= a.voice.start(i % 3 ? *a.first : *a.second, settings, 40 + 3 * i,
                                          .1 * (i % 10)) != Status::ok;
                for (int block = 0; block < 20; ++block) {
                    if (block == 8)
                        a.failed |= a.voice.setSettings({}) != Status::ok;
                    if (block == 9)
                        a.voice.setPartialLimit(std::size_t(8 + i));
                    if (block == 12)
                        a.voice.release();
                    a.failed |=
                        a.voice.render(AudioBlock<float>(a.out.data(), 2, 480)) != Status::ok;
                }
            }
            a.voice.reset();
        },
        &audit);
    require(!audit.failed, "audited calls");
}
} // namespace
void soundModelRegression() {
    for (const auto backend : {CpuBackend::scalar, CpuBackend::automatic})
        sameAsCyDaw(backend);
    partialsAndNoise();
    sides();
    timeline();
    strings();
    quality();
    liveChanges();
    refusals();
    allocationFree();
}
