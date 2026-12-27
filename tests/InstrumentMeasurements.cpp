// Explicit measurements of the clip players, the sound analysis, the sound models and the dense
// networks; never run by a production build.
// Usage: cydsp_instrument_measurements [rounds] [seed]. Writes JSON on the standard output.
// Every round runs all the cases, in a shuffled order. blocks: one time per audio block, in
// microseconds and in percent of the time that the block lasts, the median and the 99th centile.
#include "SoundModelTestTools.h"
#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cydsp/CyDSP.h>
#include <functional>
#include <iostream>
#include <numbers>
#include <random>
#include <stdexcept>
#include <string>
using namespace cydsp;
namespace {
constexpr double rate = 48000;
constexpr std::size_t blockFrames = 512;
void ok(Status status) {
    if (status != Status::ok)
        throw std::runtime_error("instrument measurement failed: " + std::to_string(int(status)));
}
struct Case {
    std::string name;
    double units;     // What one call does: frames of audio, or seconds of sound.
    std::string unit; // "block" or what `units` counts.
    std::function<void()> call;
    std::vector<double> times{};
};
// Clicks over a chord and some noise, any length, any channels.
template <class T> AudioBuffer<T> sound(std::size_t channels, std::size_t frames) {
    AudioBuffer<T> data;
    ok(data.resize(channels, frames));
    std::mt19937 random(4);
    std::normal_distribution<double> normal(0, .004);
    for (std::size_t i = 0; i < frames; ++i) {
        const auto beat = double(i % 24000);
        const auto value = .4 * std::exp(-beat / 400) * std::sin(beat * .11) +
                           .05 * std::sin(double(i) * .0288) + .05 * std::sin(double(i) * .0363);
        for (std::size_t ch = 0; ch < channels; ++ch)
            data.block().channel(ch)[i] = T(value * (1 - .05 * double(ch)) + normal(random));
    }
    return data;
}
struct Straight {
    double speed = 1, semitones = 0;
    static StretchPoint at(const void* raw, double frame) noexcept {
        const auto& self = *static_cast<const Straight*>(raw);
        return {frame * self.speed, self.semitones};
    }
};
struct StretchCase {
    Straight way;
    StretchTimeline timeline;
    ClipStretch<float> stretch;
    AudioBuffer<float> source, input, output;
    std::int64_t fed = 0;
    std::uint64_t given = 0;
    StretchCase(ClipStretchMode mode, std::size_t channels, double speed, double semitones)
        : way{speed, semitones}, timeline{&way, Straight::at},
          source(sound<float>(channels, 480000)) {
        ClipStretchConfig config;
        config.mode = mode;
        config.minimumSpeed = std::min(1., speed);
        config.maximumSpeed = std::max(1., speed);
        ok(stretch.prepare({rate, 65536, channels}, blockFrames, config));
        ok(input.resize(channels, 65536));
        ok(output.resize(channels, blockFrames));
        prime();
    }
    // From the source, that starts again when it ends.
    AudioBlock<const float> next(std::size_t count) {
        for (std::size_t ch = 0; ch < source.block().channels(); ++ch)
            for (std::size_t i = 0; i < count; ++i) {
                const auto at = fed + std::int64_t(i);
                input.block().channel(ch)[i] =
                    at < 0 ? 0.f : source.block().channel(ch)[std::size_t(at) % 480000];
            }
        fed += std::int64_t(count);
        return AudioBlock<const float>(input.block().subBlock(0, count));
    }
    void prime() {
        given = 0;
        fed = -std::int64_t(stretch.inputLatency());
        ok(stretch.prime(next(stretch.inputLatency()), timeline, 0));
    }
    void operator()() {
        const auto needed =
            std::int64_t(std::ceil(stretch.inputNeeded(timeline, given + blockFrames)));
        ok(stretch.process(next(std::size_t(std::max<std::int64_t>(0, needed - fed))),
                           output.block(), timeline));
        given += blockFrames;
    }
};
struct PlayerCase {
    AudioBuffer<float> source, output;
    VariableSpeedPlayer<float> player;
    double speed;
    bool keep;
    PlayerCase(double speed_, bool keep_, double sourceRate)
        : source(sound<float>(2, 480000)), speed(speed_), keep(keep_) {
        ok(output.resize(2, blockFrames));
        ok(player.prepare({rate, blockFrames, 2}));
        ok(player.setSource({this, read}, sourceRate));
    }
    static Status read(void* raw, std::int64_t first, AudioBlock<float> into) noexcept {
        auto& self = *static_cast<PlayerCase*>(raw);
        for (std::size_t ch = 0; ch < into.channels(); ++ch) {
            const auto from = self.source.block().channel(ch);
            for (std::size_t i = 0; i < into.frames(); ++i) {
                const auto at = (first + std::int64_t(i)) % 480000;
                into.channel(ch)[i] = from[std::size_t(at < 0 ? at + 480000 : at)];
            }
        }
        return Status::ok;
    }
    void operator()() {
        ok(player.process(speed, keep, output.block()));
    }
};
struct ModelCase {
    std::shared_ptr<const SoundModel> model;
    SoundModelVoice voice;
    AudioBuffer<float> output;
    ModelCase(std::vector<SoundModelZone> zones, std::size_t partials, double note) {
        ok(SoundModel::create(std::move(zones), model));
        ok(voice.prepare(rate, {partials, 0}));
        ok(voice.start(*model, {}, note, .6));
        ok(output.resize(2, blockFrames));
    }
    void operator()() {
        ok(voice.render(output.block()));
        if (!voice.active())
            throw std::runtime_error("the note ended");
    }
};
// A held note: `partials` partials, with or without noise and sides.
std::vector<SoundModelZone> held(int partials, bool noise, bool sides, bool string = false) {
    auto zone = soundmodeltest::note(45, .6f, 200, partials);
    if (!noise)
        zone.noise.assign(zone.noise.size(), 0.f);
    if (sides)
        soundmodeltest::addSides(zone);
    if (string) {
        soundmodeltest::addString(zone);
        zone.string.gain = .99999f;
    }
    zone.loopStart = 20;
    zone.loopEnd = 150;
    return {zone};
}
std::shared_ptr<const DenseNetwork> network(std::uint32_t inputs,
                                            std::vector<std::uint32_t> widths) {
    std::vector<std::uint32_t> words{std::uint32_t(widths.size())};
    for (std::size_t i = 0; i < widths.size(); ++i) {
        words.push_back(widths[i]);
        words.push_back(std::uint32_t(i + 1 < widths.size() ? NeuralActivation::tanh
                                                            : NeuralActivation::linear));
    }
    std::mt19937 random(5);
    std::normal_distribution<float> normal;
    auto from = inputs;
    for (const auto width : widths) {
        for (std::uint32_t i = 0; i < width * (from + 1); ++i)
            words.push_back(std::bit_cast<std::uint32_t>(normal(random) / std::sqrt(float(from))));
        from = width;
    }
    words.insert(words.begin(), inputs);
    std::vector<std::byte> body;
    const auto put = [](std::vector<std::byte>& into, std::uint32_t word) {
        for (int i = 0; i < 4; ++i)
            into.push_back(std::byte(word >> 8 * i & 255));
    };
    for (const auto word : words)
        put(body, word);
    auto crc = 0xffffffffu;
    for (const auto byte : body) {
        crc ^= std::uint32_t(byte);
        for (int bit = 0; bit < 8; ++bit)
            crc = crc >> 1 ^ (crc & 1 ? 0xedb88320u : 0);
    }
    std::vector<std::byte> file{std::byte{'C'}, std::byte{'Y'}, std::byte{'D'}, std::byte{'N'}};
    put(file, DenseNetwork::formatVersion);
    put(file, std::uint32_t(body.size() + 16));
    put(file, ~crc);
    file.insert(file.end(), body.begin(), body.end());
    std::shared_ptr<const DenseNetwork> result;
    ok(DenseNetwork::load(file, result));
    return result;
}
struct NetworkCase {
    DenseNetworkRunner runner;
    AudioBuffer<float> in, out;
    std::vector<float> one, result;
    std::size_t together;
    NetworkCase(std::uint32_t inputs, std::vector<std::uint32_t> widths, std::size_t together_)
        : one(inputs), result(widths.back()), together(together_) {
        ok(runner.prepare(network(inputs, widths)));
        in = sound<float>(inputs, blockFrames);
        ok(out.resize(widths.back(), blockFrames));
    }
    void operator()() {
        if (together > 1) {
            for (std::size_t at = 0; at < blockFrames; at += together)
                ok(runner.process(AudioBlock<const float>(in.block().subBlock(at, together)),
                                  out.block().subBlock(at, together)));
            return;
        }
        for (std::size_t i = 0; i < blockFrames; ++i) {
            for (std::size_t ch = 0; ch < one.size(); ++ch)
                one[ch] = in.block().channel(ch)[i];
            ok(runner.process(one, result));
            for (std::size_t ch = 0; ch < result.size(); ++ch)
                out.block().channel(ch)[i] = result[ch];
        }
    }
};
double centile(std::vector<double> values, double part) {
    std::ranges::sort(values);
    return values[std::size_t(part * double(values.size() - 1))];
}
std::string compiler() {
#if defined(__clang__)
    return "clang " + std::to_string(__clang_major__);
#elif defined(_MSC_FULL_VER)
    return "MSVC " + std::to_string(_MSC_FULL_VER);
#else
    return "gcc " + std::to_string(__GNUC__);
#endif
}
} // namespace
int main(int argc, char** argv) {
    try {
        const auto rounds = argc > 1 ? std::max<std::size_t>(11, std::stoul(argv[1])) : 400;
        const auto seed = argc > 2 ? unsigned(std::stoul(argv[2])) : 1u;
        std::vector<Case> cases;
        const auto add = [&](std::string name, auto runner) {
            auto shared = std::make_shared<decltype(runner)>(std::move(runner));
            cases.push_back(
                {std::move(name), double(blockFrames), "block", [shared] { (*shared)(); }});
        };
        // Built in place: these refer to themselves.
        const auto addPlayer = [&](std::string name, double speed, bool keep, double sourceRate) {
            auto shared = std::make_shared<PlayerCase>(speed, keep, sourceRate);
            cases.push_back(
                {std::move(name), double(blockFrames), "block", [shared] { (*shared)(); }});
        };
        const auto addStretch = [&](std::string name, ClipStretchMode mode, std::size_t channels,
                                    double speed, double semitones) {
            auto shared = std::make_shared<StretchCase>(mode, channels, speed, semitones);
            cases.push_back(
                {std::move(name), double(blockFrames), "block", [shared] { (*shared)(); }});
        };
        addStretch("stretch beats, 2 channels, speed 0.8", ClipStretchMode::beats, 2, .8, 0);
        addStretch("stretch beats, 2 channels, speed 1.3, +3 semitones", ClipStretchMode::beats, 2,
                   1.3, 3);
        addStretch("stretch beats, 8 channels, speed 0.8", ClipStretchMode::beats, 8, .8, 0);
        addStretch("stretch texture, 2 channels, speed 0.5", ClipStretchMode::texture, 2, .5, 0);
        addStretch("stretch texture, 8 channels, speed 0.5", ClipStretchMode::texture, 8, .5, 0);
        addPlayer("player, source as it is", 1, false, rate);
        addPlayer("player, speed 1.25", 1.25, false, rate);
        addPlayer("player, speed -4", -4, false, rate);
        addPlayer("player, speed 1.25, pitch kept", 1.25, true, rate);
        addPlayer("player, speed 1.25, pitch kept, source at 44100 Hz", 1.25, true, 44100);
        for (const int partials : {16, 48, 96})
            add("sound model, " + std::to_string(partials) + " partials",
                ModelCase(held(partials, false, false), std::size_t(partials), 45));
        add("sound model, 48 partials, noise", ModelCase(held(48, true, false), 48, 45));
        add("sound model, 48 partials, noise, stereo", ModelCase(held(48, true, true), 48, 45));
        add("sound model, string", ModelCase(held(30, false, false, true), 48, 45));
        const std::vector<std::pair<std::string, std::vector<std::uint32_t>>> shapes{
            {"4-16-16-1", {16, 16, 1}},
            {"8-32-32-1", {32, 32, 1}},
            {"16-64-64-64-2", {64, 64, 64, 2}}};
        const std::array<std::uint32_t, 3> inputs{4, 8, 16};
        for (std::size_t i = 0; i < shapes.size(); ++i)
            for (const std::size_t together : {1u, 8u, 512u})
                add("network " + shapes[i].first + " tanh, " +
                        (together == 1 ? "frame by frame"
                                       : "blocks of " + std::to_string(together)),
                    NetworkCase(inputs[i], shapes[i].second, together));

        std::vector<std::size_t> order(cases.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            order[i] = i;
        std::mt19937 shuffler(seed);
        for (std::size_t round = 0; round < rounds + 20; ++round) {
            std::ranges::shuffle(order, shuffler);
            for (const auto index : order) {
                auto& c = cases[index];
                const auto start = std::chrono::steady_clock::now();
                c.call();
                const std::chrono::duration<double, std::micro> elapsed =
                    std::chrono::steady_clock::now() - start;
                if (round >= 20)
                    c.times.push_back(elapsed.count());
            }
        }
        VectorOps automatic;
        ok(VectorOps::create(CpuBackend::automatic, automatic));
        std::cout << "{\"compiler\":\"" << compiler() << "\",\"backend\":\""
                  << backendName(automatic.backend()) << "\",\"sampleRate\":" << rate
                  << ",\"blockFrames\":" << blockFrames << ",\"rounds\":" << rounds
                  << ",\"seed\":" << seed << ",\"blocks\":[";
        const char* separator = "\n";
        for (const auto& c : cases) {
            const auto middle = centile(c.times, .5), late = centile(c.times, .99);
            const auto percent = 100 / (c.units / rate * 1e6);
            std::cout << separator << "{\"case\":\"" << c.name
                      << "\",\"medianMicroseconds\":" << middle << ",\"p99Microseconds\":" << late
                      << ",\"medianPercent\":" << middle * percent
                      << ",\"p99Percent\":" << late * percent << '}';
            separator = ",\n";
        }
        // The analysis of a whole sound of three minutes.
        const auto song = sound<float>(2, std::size_t(180 * rate));
        SoundAnalyzer<float> analyzer;
        std::array<std::vector<double>, 2> times;
        SoundAnalysis result;
        for (int round = 0; round < 5; ++round) {
            ok(analyzer.prepare({rate, 4096, 2}, std::uint64_t(180 * rate)));
            const auto start = std::chrono::steady_clock::now();
            for (std::size_t at = 0; at < song.block().frames(); at += 4096)
                ok(analyzer.process(song.block().subBlock(
                    at, std::min<std::size_t>(4096, song.block().frames() - at))));
            const auto middle = std::chrono::steady_clock::now();
            ok(analyzer.analyze(result));
            const auto end = std::chrono::steady_clock::now();
            times[0].push_back(std::chrono::duration<double, std::milli>(middle - start).count());
            times[1].push_back(std::chrono::duration<double, std::milli>(end - middle).count());
        }
        std::cout << "\n],\"analysis\":{\"soundSeconds\":180,\"bpm\":" << result.bpm
                  << ",\"takingItMilliseconds\":" << centile(times[0], .5)
                  << ",\"answerMilliseconds\":" << centile(times[1], .5) << "}}\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
