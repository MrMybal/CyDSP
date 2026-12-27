// Beats and texture stretches: place of the attacks, levels, channels kept together, blocks of
// any size, exact amount of input, anchors and jumps without clicks, refused calls, allocations.
#include "StretchTestTools.h"
#include <array>
#include <limits>
#include <numbers>
#include <string>
void runRealtimeAudit(void (*function)(void*) noexcept, void* context);
namespace {
using namespace stretchtest;
void require(bool value, const std::string& message) {
    if (!value)
        throw std::runtime_error("clip stretch: " + message);
}
constexpr double rate = 48000;
constexpr std::size_t largestInput = 1 << 19;
template <class T>
ClipStretch<T> prepared(ClipStretchMode mode, std::size_t channels, double slowest = .25,
                        double pitch = 12, double fastest = 4) {
    ClipStretch<T> stretch;
    ClipStretchConfig config;
    config.mode = mode;
    config.minimumSpeed = slowest;
    config.maximumSpeed = fastest;
    config.maximumPitchSemitones = pitch;
    check(stretch.prepare({rate, largestInput, channels}, 2048, config), "prepare");
    return stretch;
}
StretchAnchors constant(double speed, double pitch = 0, double start = 0) {
    StretchAnchors anchors;
    const std::array<StretchAnchor, 2> points{
        {{0, start, pitch}, {1e6, start + 1e6 * speed, pitch}}};
    check(anchors.prepare(points), "anchors");
    return anchors;
}
template <class T>
Sound<T> tone(std::size_t channels, std::size_t frames, double frequency, double level = .5) {
    Sound<T> sound(channels, std::vector<T>(frames));
    for (std::size_t ch = 0; ch < channels; ++ch)
        for (std::size_t i = 0; i < frames; ++i)
            sound[ch][i] = T(level * std::sin(2 * std::numbers::pi * frequency * double(i) / rate +
                                              .7 * double(ch)));
    return sound;
}
template <class T> Sound<T> noise(std::size_t channels, std::size_t frames, unsigned seed = 9) {
    Sound<T> sound(channels, std::vector<T>(frames));
    std::mt19937 random(seed);
    std::uniform_real_distribution<double> value(-.5, .5);
    for (auto& channel : sound)
        for (auto& sample : channel)
            sample = T(value(random));
    return sound;
}
void anchorRules() {
    StretchAnchors anchors;
    const auto refused = [&](std::vector<StretchAnchor> points) {
        require(anchors.prepare(points) == Status::invalid_argument, "refused anchors");
    };
    refused({});
    refused({{0, 0, 0}});
    refused({{0, 0, 0}, {0, 10, 0}});
    refused({{0, 10, 0}, {10, 9, 0}});
    refused({{0, 0, 0}, {10, std::numeric_limits<double>::quiet_NaN(), 0}});
    refused({{0, 0, 0}, {10, 10, std::numeric_limits<double>::infinity()}});
    check(anchors.prepare(std::array<StretchAnchor, 3>{{{0, 0, 0}, {100, 50, 12}, {200, 250, 0}}}),
          "three anchors");
    require(anchors.at(50).sourceFrame == 25 && anchors.at(50).pitchSemitones == 6 &&
                anchors.at(100).sourceFrame == 50 && anchors.at(150).sourceFrame == 150,
            "between anchors");
    require(anchors.at(-20).sourceFrame == -10 && anchors.at(-20).pitchSemitones == 0 &&
                anchors.at(210).sourceFrame == 270 && anchors.at(210).pitchSemitones == 0,
            "outside the anchors");
    const auto timeline = anchors.timeline();
    require(timeline.at(timeline.context, 150).sourceFrame == 150, "timeline");
}
// At its own speed and pitch, a beats stretch gives the source back, sample for sample.
template <class T> void transparent() {
    auto sound = bursts<T>(2, 96000, {1000, 9000, 14000, 30000, 31000, 52000, 80000});
    const auto wave = tone<T>(2, 96000, 233);
    for (std::size_t ch = 0; ch < 2; ++ch)
        for (std::size_t i = 0; i < 96000; ++i)
            sound[ch][i] += wave[ch][i];
    auto stretch = prepared<T>(ClipStretchMode::beats, 2);
    const auto anchors = constant(1);
    for (const std::uint64_t first : {0u, 20000u}) {
        Sound<T> output;
        play(stretch, sound, anchors.timeline(), {first, 60000, 512}, output);
        for (std::size_t ch = 0; ch < 2; ++ch)
            for (std::size_t i = 64; i < 60000; ++i)
                require(output[ch][i] == sound[ch][std::size_t(first) + i],
                        "normal speed is the source");
        stretch.reset();
    }
}
template <class T> void attacks() {
    // A bar of drum hits at uneven places, 125 ms apart at least.
    std::vector<std::size_t> places;
    for (std::size_t i = 0; i < 24; ++i)
        places.push_back(4000 + i * 12000 + (i * 2711) % 3000);
    const auto sound = bursts<T>(2, 320000, places);
    for (const double speed : {.25, .5, .8, 1.25, 2.})
        for (const double pitch : {0., -7., 5.}) {
            auto stretch = prepared<T>(ClipStretchMode::beats, 2);
            const auto anchors = constant(speed, pitch);
            Sound<T> output;
            play(stretch, sound, anchors.timeline(), {0, 200000, 512}, output);
            double worst = 0;
            std::size_t heard = 0;
            for (const auto place : places) {
                const auto expected = double(place) / speed;
                if (expected + 3000 > 200000)
                    break;
                const auto found = attackNear(output[0], expected, 1500);
                require(found >= 0, "an attack is missing");
                worst = std::max(worst, std::abs(double(found) - expected));
                // Untransposed, the attack itself is the recorded one.
                if (pitch == 0 && found >= 0)
                    for (std::size_t i = 0; i < 400; ++i)
                        require(output[1][std::size_t(found) + i] == sound[1][place + i],
                                "a slice is played as it is");
                ++heard;
            }
            // A transposed attack is spread by the filter that reads it, over 0.2 ms.
            require(heard > 3 && worst <= (pitch == 0 ? 1 : 8), "attack " + std::to_string(worst) +
                                                                    " frames away at speed " +
                                                                    std::to_string(speed));
        }
}
double levelDb(double value, double reference) {
    return 20 * std::log10(value / reference);
}
template <class T> void heldSounds() {
    const auto sound = tone<T>(1, 400000, 220);
    for (const double speed : {.0625, .25, .6, 1.7, 3.}) {
        auto stretch = prepared<T>(ClipStretchMode::beats, 1, std::min(speed, .25));
        const auto anchors = constant(speed);
        Sound<T> output;
        play(stretch, sound, anchors.timeline(), {0, 96000, 512}, output);
        std::vector<double> heard(output[0].begin(), output[0].end());
        double lowest = 1e9, highest = 0;
        for (std::size_t at = 2000; at + 2000 < heard.size(); at += 500) {
            const auto level = rms(heard.data() + at, 1920);
            lowest = std::min(lowest, level);
            highest = std::max(highest, level);
        }
        const double reference = .5 / std::numbers::sqrt2;
        require(levelDb(lowest, reference) > -.6 && levelDb(highest, reference) < .6,
                "level of a held note, " + std::to_string(levelDb(lowest, reference)) + " to " +
                    std::to_string(levelDb(highest, reference)) + " dB");
        std::size_t crossings = 0;
        for (std::size_t i = 1; i < heard.size(); ++i)
            crossings += heard[i - 1] < 0 && heard[i] >= 0;
        require(std::abs(double(crossings) / 440 - 1) < .01, "pitch of a held note");
        for (std::size_t i = 100; i + 1 < heard.size(); ++i)
            require(std::abs(heard[i + 1] - 2 * heard[i] + heard[i - 1]) < .002,
                    "a held note has no click");
    }
}
template <class T> void textureLevels() {
    const auto sound = noise<T>(2, 600000);
    for (const double speed : {.03125, .25, 1., 3.}) {
        auto stretch = prepared<T>(ClipStretchMode::texture, 2, std::min(speed, .25));
        const auto anchors = constant(speed, 0, 40000);
        Sound<T> output;
        play(stretch, sound, anchors.timeline(), {0, 144000, 512}, output);
        for (std::size_t ch = 0; ch < 2; ++ch) {
            const std::vector<double> heard(output[ch].begin() + 100, output[ch].end());
            const auto difference = levelDb(rms(heard.data(), heard.size()), .5 / std::sqrt(3.));
            require(std::abs(difference) < .5, "texture level " + std::to_string(difference));
        }
    }
    // Transposed noise loses only what goes past the end of the band.
    auto stretch = prepared<T>(ClipStretchMode::texture, 2);
    const auto anchors = constant(.5, 12, 40000);
    Sound<T> output;
    play(stretch, sound, anchors.timeline(), {0, 144000, 512}, output);
    const std::vector<double> heard(output[0].begin(), output[0].end());
    require(std::abs(levelDb(rms(heard.data(), heard.size()), .5 / std::sqrt(6.))) < .7,
            "transposed texture level");
}
// 7.1: the same sound at eight levels, some opposed, the last channel 10 frames later.
template <class T> void channelsTogether() {
    constexpr std::size_t channels = 8;
    const auto single = noise<T>(1, 200000)[0];
    const auto hits = bursts<T>(1, 200000, {9000, 21000, 47000, 60000, 90000, 121000})[0];
    const std::array<double, channels> gains{1, -.5, .25, 2, -1, .75, -.125, 1};
    for (const auto mode : {ClipStretchMode::beats, ClipStretchMode::texture}) {
        const auto& base = mode == ClipStretchMode::beats ? hits : single;
        Sound<T> sound(channels, std::vector<T>(200000));
        for (std::size_t ch = 0; ch < channels; ++ch)
            for (std::size_t i = 0; i < 200000; ++i)
                sound[ch][i] =
                    T(gains[ch] * double(sampleOf(base, std::int64_t(i) - (ch == 7 ? 10 : 0))));
        auto stretch = prepared<T>(mode, channels);
        const auto anchors = constant(.7, 12);
        Sound<T> output;
        play(stretch, sound, anchors.timeline(), {0, 96000, 512}, output);
        double worst = 0, same = 0, delayed = 0;
        for (std::size_t i = 100; i + 100 < 96000; ++i) {
            for (std::size_t ch = 1; ch < 7; ++ch)
                worst = std::max(
                    worst, std::abs(double(output[ch][i]) - gains[ch] * double(output[0][i])));
            same += double(output[0][i]) * double(output[0][i]);
            // An octave up, 10 frames of the source last 5.
            delayed += double(output[0][i]) * double(output[7][i + 5]);
        }
        require(worst < (std::same_as<T, float> ? 2e-6 : 1e-12), "channels keep their levels");
        require(delayed / same > .95,
                "channels keep their delay, " + std::to_string(delayed / same));
    }
    // Opposed channels, silent once added up, are cut at their attacks all the same.
    std::vector<std::size_t> places{8000, 30000, 52000, 74000};
    auto opposed = bursts<T>(2, 120000, places);
    for (std::size_t i = 0; i < 120000; ++i)
        opposed[1][i] = -opposed[0][i];
    auto stretch = prepared<T>(ClipStretchMode::beats, 2);
    const auto anchors = constant(.5);
    Sound<T> output;
    play(stretch, opposed, anchors.timeline(), {0, 160000, 512}, output);
    for (const auto place : places)
        require(std::abs(double(attackNear(output[1], 2. * double(place), 1500)) -
                         2. * double(place)) <= 1,
                "attacks of opposed channels");
}
StretchAnchors moving() {
    StretchAnchors anchors;
    check(anchors.prepare(std::array<StretchAnchor, 6>{{{0, 500.5, 0},
                                                        {20000, 12000, 0},
                                                        {31007, 40000, 7},
                                                        {52000, 48000, -5},
                                                        {70001, 71000, -5},
                                                        {90000, 80000, 0}}}),
          "moving anchors");
    return anchors;
}
// The blocks and the input given in advance change nothing.
template <class T> void sameWhateverTheBlocks() {
    auto sound = bursts<T>(2, 200000, {3000, 11000, 21000, 26000, 41000, 47000, 60000, 77000});
    const auto wave = tone<T>(2, 200000, 330, .2);
    for (std::size_t ch = 0; ch < 2; ++ch)
        for (std::size_t i = 0; i < 200000; ++i)
            sound[ch][i] += wave[ch][i];
    const auto anchors = moving();
    for (const auto mode : {ClipStretchMode::beats, ClipStretchMode::texture}) {
        Sound<T> reference;
        for (const Blocks blocks : {Blocks{100, 90000, 2048, false, Feed::plenty},
                                    Blocks{100, 90000, 512, false, Feed::latency},
                                    Blocks{100, 90000, 700, true, Feed::needed},
                                    Blocks{100, 90000, 64, false, Feed::needed}}) {
            auto stretch = prepared<T>(mode, 2, .3);
            Sound<T> output;
            play(stretch, sound, anchors.timeline(), blocks, output);
            if (reference.empty())
                reference = output;
            require(output == reference, "blocks change the sound");
        }
    }
}
// The steepest step of the output between two samples, against what a note does by itself.
template <class T> double steepest(const Sound<T>& output, std::size_t from, std::size_t to) {
    double worst = 0;
    for (const auto& channel : output)
        for (auto i = from + 1; i < to; ++i)
            worst = std::max(worst, std::abs(double(channel[i]) - double(channel[i - 1])));
    return worst;
}
template <class T> void noClicks() {
    const auto sound = tone<T>(2, 400000, 110);
    const double natural = .5 * 2 * std::numbers::pi * 110 / rate;
    // Anchors: the speed and the pitch change at once, the note goes on.
    const auto anchors = moving();
    auto beats = prepared<T>(ClipStretchMode::beats, 2, .3);
    Sound<T> output;
    play(beats, sound, anchors.timeline(), {0, 100000, 480}, output);
    require(steepest(output, 100, 100000) < natural * 1.7, "an anchor clicks");
    // Jumps while it sounds.
    for (const auto mode : {ClipStretchMode::beats, ClipStretchMode::texture}) {
        auto stretch = prepared<T>(mode, 2);
        const auto slow = constant(.8, 0, 30000);
        output.clear();
        for (const std::uint64_t first : {0u, 100123u, 3457u, 50001u})
            play(stretch, sound, slow.timeline(), {first, 9000, 480}, output);
        // A texture of one note rises above it for a moment, never abruptly.
        require(steepest(output, 0, 36000) < (mode == ClipStretchMode::beats ? .02 : .06),
                "a jump clicks, " + std::to_string(steepest(output, 0, 36000)));
    }
}
template <class T> void refusals() {
    ClipStretch<T> stretch;
    std::array<T, 4096> data{};
    T* one = data.data();
    const auto anchors = constant(1);
    const auto line = anchors.timeline();
    require(stretch.process({&one, 1, 0}, {&one, 1, 16}, line) == Status::not_prepared &&
                stretch.prime({&one, 1, 16}, line, 0) == Status::not_prepared &&
                stretch.inputLatency() == 0,
            "not prepared");
    ClipStretchConfig config;
    const auto refused = [&](ClipStretchConfig wrong) {
        require(stretch.prepare({rate, 4096, 1}, 64, wrong) == Status::invalid_argument,
                "refused configuration");
    };
    config.minimumSpeed = 0;
    refused(config);
    config = {};
    config.maximumSpeed = 65;
    refused(config);
    config = {};
    config.maximumPitchSemitones = 49;
    refused(config);
    config = {};
    config.mode = ClipStretchMode(7);
    refused(config);
    require(stretch.prepare({rate, 4096, 65}, 64) == Status::invalid_spec &&
                stretch.prepare({rate, 4096, 1}, 0) == Status::invalid_spec &&
                stretch.prepare({4000, 4096, 1}, 64) == Status::invalid_spec,
            "refused format");
    check(stretch.prepare({rate, largestInput, 1}, 2048), "prepare");
    require(stretch.process({&one, 1, 0}, {&one, 1, 16}, line) == Status::not_prepared,
            "prime comes first");
    auto sound = tone<T>(1, 100000, 300);
    require(stretch.prime({&one, 1, stretch.inputLatency() - 1}, line, 0) ==
                    Status::invalid_argument &&
                stretch.prime({&one, 1, 4096}, {}, 0) == Status::invalid_argument,
            "refused start");
    Sound<T> output;
    play(stretch, sound, line, {0, 2000, 500}, output);
    // Too little input: nothing moves, the same call with enough goes on.
    std::vector<T> out(512, T(7));
    T* target = out.data();
    const auto next = stretch.nextInputFrame();
    const auto needed = std::int64_t(stretch.inputNeeded(line, stretch.nextOutputFrame() + 512));
    require(needed > 2512 && needed <= next + 512, "needed input");
    const auto high = constant(1, 0, 200000);
    require(
        stretch.process({&one, 1, 0}, {&target, 1, 512}, high.timeline()) == Status::would_block &&
            out[0] == T(7) && stretch.nextOutputFrame() == 2000 && stretch.nextInputFrame() == next,
        "missing input changes nothing");
    data[5] = std::numeric_limits<T>::infinity();
    require(stretch.process({&one, 1, 64}, {&target, 1, 64}, line) == Status::invalid_argument,
            "infinite input");
    data[5] = 0;
    require(stretch.process({&one, 1, 64}, {&one, 1, 64}, line) == Status::partial_overlap &&
                stretch.process({&one, 1, 64}, {&target, 1, 4096}, line) == Status::block_too_large,
            "refused blocks");
    const auto wild = constant(1, 30);
    auto other = prepared<T>(ClipStretchMode::beats, 1);
    require(other.prime({&one, 1, 4096}, wild.timeline(), 0) == Status::invalid_argument,
            "pitch out of range");
    play(stretch, sound, line, {0, 3000, 500}, output, false);
    for (std::size_t i = 100; i < 5000; ++i)
        require(output[0][i] == sound[0][i], "refusals do not disturb the sound");
}
template <class T> struct Audit {
    ClipStretch<T> stretch;
    Sound<T> input, output;
    Pointers<T> in, out;
    StretchAnchors anchors = moving();
    bool failed = false;
    explicit Audit(ClipStretchMode mode)
        : stretch(prepared<T>(mode, 2, .3)), input(tone<T>(2, 200000, 400)),
          output(2, std::vector<T>(512)), in(input), out(output) {}
};
template <class T> void allocationFree() {
    for (const auto mode : {ClipStretchMode::beats, ClipStretchMode::texture}) {
        Audit<T> audit(mode);
        runRealtimeAudit(
            [](void* context) noexcept {
                auto& a = *static_cast<Audit<T>*>(context);
                const auto line = a.anchors.timeline();
                const AudioBlock<const T> all{a.in.data.data(), 2, 200000};
                for (int jump = 0; jump < 2; ++jump) {
                    a.failed |= a.stretch.prime(all.subBlock(0, 100000), line, 0) != Status::ok;
                    for (int i = 0; i < 80; ++i)
                        a.failed |=
                            a.stretch.process(all.subBlock(100000 + std::size_t(i) * 1000, 1000),
                                              {a.out.data.data(), 2, 512}, line) != Status::ok;
                }
                a.stretch.reset();
            },
            &audit);
        require(!audit.failed, "audited calls");
    }
}
template <class T> void typed() {
    transparent<T>();
    attacks<T>();
    heldSounds<T>();
    textureLevels<T>();
    channelsTogether<T>();
    sameWhateverTheBlocks<T>();
    noClicks<T>();
    refusals<T>();
    allocationFree<T>();
}
} // namespace
void clipStretchRegression() {
    anchorRules();
    typed<float>();
    typed<double>();
}
