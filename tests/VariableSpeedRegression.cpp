// Playing at any speed: the source itself at speed 1, its mirror at -1, pitch and purity at other
// speeds and rates, kept pitch, loops, moves and stops without clicks, failures, allocations.
#include <algorithm>
#include <array>
#include <cmath>
#include <cydsp/CyDSP.h>
#include <functional>
#include <limits>
#include <numbers>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
void runRealtimeAudit(void (*function)(void*) noexcept, void* context);
namespace {
using namespace cydsp;
void require(bool value, const std::string& message) {
    if (!value)
        throw std::runtime_error("variable speed: " + message);
}
void check(Status status, const char* message) {
    require(status == Status::ok, std::string(message) + ", status " + std::to_string(int(status)));
}
constexpr double rate = 48000, tau = 2 * std::numbers::pi;
template <class T> struct Memory {
    std::vector<std::vector<T>> channels;
    Status status = Status::ok;
    std::int64_t missingFrom = std::numeric_limits<std::int64_t>::max();
    std::size_t reads = 0;
    static Status read(void* context, std::int64_t first, AudioBlock<T> into) noexcept {
        auto& m = *static_cast<Memory*>(context);
        ++m.reads;
        if (first + std::int64_t(into.frames()) > m.missingFrom)
            return Status::would_block;
        for (std::size_t ch = 0; ch < into.channels(); ++ch)
            for (std::size_t i = 0; i < into.frames(); ++i) {
                const auto at = first + std::int64_t(i);
                into.channel(ch)[i] = at >= 0 && at < std::int64_t(m.channels[ch].size())
                                          ? m.channels[ch][std::size_t(at)]
                                          : T{};
            }
        return m.status;
    }
    [[nodiscard]] WindowReader<T> reader() noexcept {
        return {this, &read};
    }
};
template <class T>
Memory<T> made(std::size_t channels, std::size_t frames, const std::function<double(double)>& f) {
    Memory<T> memory;
    memory.channels.assign(channels, std::vector<T>(frames));
    for (std::size_t ch = 0; ch < channels; ++ch)
        for (std::size_t i = 0; i < frames; ++i)
            memory.channels[ch][i] = T(f(double(i) + 37 * double(ch)));
    return memory;
}
template <class T> Memory<T> noise(std::size_t channels, std::size_t frames) {
    std::mt19937 random(4);
    std::uniform_real_distribution<double> value(-.5, .5);
    return made<T>(channels, frames, [&](double) { return value(random); });
}
template <class T> struct Deck {
    VariableSpeedPlayer<T> player;
    std::vector<std::vector<T>> heard;
    std::size_t block = 256;
    Deck(Memory<T>& memory, double sourceRate = rate, std::size_t blockFrames = 256)
        : heard(memory.channels.size()), block(blockFrames) {
        check(player.prepare({rate, 4096, memory.channels.size()}), "prepare");
        check(player.setSource(memory.reader(), sourceRate), "source");
    }
    void play(double speed, bool kept, std::size_t frames) {
        while (frames) {
            const auto count = std::min(block, frames);
            std::vector<T*> pointers;
            for (auto& channel : heard) {
                channel.resize(channel.size() + count);
                pointers.push_back(channel.data() + channel.size() - count);
            }
            check(player.process(speed, kept, {pointers.data(), pointers.size(), count}),
                  "process");
            frames -= count;
        }
    }
};
template <class T> void exact() {
    auto memory = noise<T>(3, 60000);
    for (const bool kept : {false, true})
        for (const double first : {0., 12345.}) {
            Deck<T> deck(memory);
            check(deck.player.jump(first), "jump");
            deck.play(1, kept, 20000);
            for (std::size_t ch = 0; ch < 3; ++ch)
                for (std::size_t i = first > 0 ? 144 : 0; i < 20000; ++i)
                    require(deck.heard[ch][i] == memory.channels[ch][std::size_t(first) + i],
                            "speed 1 is the source");
            require(deck.player.position() == first + 20000, "position at speed 1");
        }
    Deck<T> back(memory);
    check(back.player.jump(59999), "jump");
    back.play(-1, false, 60000);
    for (std::size_t i = 0; i < 60000; ++i)
        require(back.heard[1][i] == memory.channels[1][59999 - i], "speed -1 is the mirror");
    // A jump in motion: the source again once the crossfade is over.
    Deck<T> jumps(memory);
    jumps.play(1, false, 1000);
    check(jumps.player.jump(30000), "jump");
    jumps.play(1, false, 1000);
    for (std::size_t i = 144; i < 1000; ++i)
        require(jumps.heard[0][1000 + i] == memory.channels[0][30000 + i], "after a jump");
}
// What remains of a sound once its sine at a known frequency is taken away, in dB.
template <class T>
double impurity(const std::vector<T>& sound, std::size_t from, std::size_t count,
                double frequency) {
    double ss = 0, sc = 0, cc = 0, xs = 0, xc = 0, xx = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const double angle = tau * frequency * double(i) / rate, s = std::sin(angle),
                     c = std::cos(angle), x = double(sound[from + i]);
        ss += s * s;
        sc += s * c;
        cc += c * c;
        xs += x * s;
        xc += x * c;
        xx += x * x;
    }
    const double det = ss * cc - sc * sc, a = (xs * cc - xc * sc) / det,
                 b = (xc * ss - xs * sc) / det;
    return 10 * std::log10(std::max(1e-30, 1 - (a * xs + b * xc) / xx));
}
template <class T> void pitches() {
    for (const double sourceRate : {44100., 48000., 96000.}) {
        auto memory =
            made<T>(1, 400000, [&](double i) { return .5 * std::sin(tau * 997 * i / sourceRate); });
        for (const double speed : {.5, 1., 1.37, 3., -.8}) {
            Deck<T> deck(memory, sourceRate);
            check(deck.player.jump(200000), "jump");
            deck.play(speed, false, 24000);
            const auto left = impurity(deck.heard[0], 1000, 20000, 997 * std::abs(speed));
            require(left < -80,
                    "purity " + std::to_string(left) + " dB at speed " + std::to_string(speed));
        }
    }
    // Too fast for its highest notes: they go, they do not fold back.
    auto high = made<T>(1, 400000, [](double i) { return .5 * std::sin(tau * 15000 * i / rate); });
    Deck<T> deck(high);
    deck.play(2, false, 24000);
    double peak = 0;
    for (std::size_t i = 1000; i < 24000; ++i)
        peak = std::max(peak, std::abs(double(deck.heard[0][i])));
    require(peak < 5e-4, "folded notes, " + std::to_string(peak));
}
template <class T> void keptPitch() {
    const double period = 48000. / 233.3;
    auto memory = made<T>(2, 600000, [&](double i) {
        return .3 * std::sin(tau * i / period) + .1 * std::sin(tau * 3 * i / period + 1);
    });
    for (const double speed : {.4, .8, .94, 1.06, 1.5, 2.5}) {
        Deck<T> deck(memory);
        check(deck.player.jump(1000), "jump");
        deck.play(speed, true, 96000);
        const auto& heard = deck.heard[0];
        std::size_t crossings = 0;
        double lowest = 1e9, highest = 0;
        for (std::size_t i = 2001; i < 96000; ++i)
            crossings += heard[i - 1] < 0 && heard[i] >= 0;
        for (std::size_t at = 2000; at + 1920 <= 96000; at += 480) {
            double sum = 0;
            for (std::size_t i = 0; i < 1920; ++i)
                sum += double(heard[at + i]) * double(heard[at + i]);
            lowest = std::min(lowest, sum);
            highest = std::max(highest, sum);
        }
        require(std::abs(double(crossings) * period / 94000 - 1) < .01, "kept pitch");
        require(10 * std::log10(highest / lowest) < 1, "level with a kept pitch");
        require(std::abs(deck.player.position() - (1000 + speed * 96000)) < 1e-6, "kept position");
        // Both channels stay 37 frames apart.
        double same = 0, all = 0;
        for (std::size_t i = 2000; i < 95000; ++i) {
            same += double(heard[i + 37]) * double(deck.heard[1][i]);
            all += double(heard[i]) * double(heard[i]);
        }
        require(same / all > .98, "channels kept together, " + std::to_string(same / all));
    }
    // Attacks come when the position reaches them.
    Memory<T> hits;
    hits.channels.assign(1, std::vector<T>(600000));
    for (std::size_t at = 10000; at < 590000; at += 24000)
        for (std::size_t i = 0; i < 1500; ++i)
            hits.channels[0][at + i] = T(std::exp(-double(i) / 300) * std::cos(double(i) * .3));
    for (const double speed : {.92, 1.08}) {
        Deck<T> deck(hits);
        deck.play(speed, true, 200000);
        for (std::size_t at = 34000; double(at) / speed < 190000; at += 24000) {
            const auto expected = double(at) / speed;
            auto found = std::size_t(expected) - 1200;
            while (double(found) < expected + 1200 && std::abs(double(deck.heard[0][found])) < .3)
                ++found;
            require(std::abs(double(found) - expected) < 480,
                    "attack " + std::to_string(double(found) - expected) + " frames late");
        }
    }
}
// The largest second difference: a click shows there, a slow note does not.
template <class T> double roughest(const std::vector<T>& x, std::size_t from = 2) {
    double worst = 0;
    for (std::size_t i = std::max<std::size_t>(from, 2); i < x.size(); ++i)
        worst = std::max(worst, std::abs(double(x[i]) - 2 * double(x[i - 1]) + double(x[i - 2])));
    return worst;
}
template <class T> void noClicks() {
    auto memory = made<T>(1, 400000, [](double i) { return .5 * std::sin(tau * 200 * i / rate); });
    // A crossfade over 144 frames between any two places of this note bends it by 0.012 at most.
    const auto smooth = [&](const char* what, const std::function<void(Deck<T>&)>& gestures,
                            double limit = .012) {
        for (const std::size_t block : {64u, 256u, 480u}) {
            Deck<T> deck(memory, rate, block);
            check(deck.player.jump(100000), "jump");
            deck.play(1, false, 960);
            gestures(deck);
            require(roughest(deck.heard[0]) < limit,
                    std::string(what) + " clicks, " + std::to_string(roughest(deck.heard[0])));
        }
    };
    smooth("stopping", [](Deck<T>& d) {
        d.play(0, false, 960);
        require(d.heard[0].back() == T{}, "stopped is silent");
        const auto at = d.player.position();
        d.play(0, false, 960);
        require(d.player.position() == at, "stopped stays there");
        d.play(1, false, 960);
    });
    smooth(
        "reversing",
        [](Deck<T>& d) {
            d.play(-1, false, 960);
            d.play(-2, false, 960);
            d.play(.1, false, 960);
            d.play(1, false, 960);
        },
        .03);
    smooth("jumping", [](Deck<T>& d) {
        for (const double to : {5000., 200033., 7., 150000.5}) {
            check(d.player.jump(to), "jump");
            d.play(1, false, 480);
        }
    });
    smooth("moving during a fade", [](Deck<T>& d) {
        for (int i = 0; i < 20; ++i) {
            check(d.player.jump(5000. + i * 4321), "jump");
            d.play(1, i % 3 == 0, 64);
        }
    });
    smooth("keeping the pitch", [](Deck<T>& d) {
        d.play(1.1, true, 2400);
        d.play(1.1, false, 960);
        d.play(1.1, true, 4800);
        d.play(-1, true, 960);
        d.play(.9, true, 4800);
        d.play(0, true, 960);
    });
    smooth("cueing", [](Deck<T>& d) {
        check(d.player.stop(12000), "stop");
        d.play(0, false, 480);
        require(d.player.position() == 12000 && d.heard[0].back() == T{}, "stopped at the cue");
        check(d.player.start(12000, 1), "start");
        d.play(1, false, 960);
        require(d.player.position() == 12960, "started at the cue");
    });
    smooth("looping", [](Deck<T>& d) {
        const auto at = d.player.position();
        check(d.player.setLoop(at - 100, at + 1111), "loop");
        d.play(1, false, 9600);
        d.play(1.2, true, 9600);
        d.play(-1, false, 9600);
        require(d.player.position() >= at - 100 && d.player.position() < at + 1111, "in the loop");
        d.player.clearLoop();
        d.play(1, false, 4800);
        require(d.player.position() > at + 1111, "out of the loop");
    });
    // Another sound.
    Deck<T> deck(memory);
    deck.play(1, false, 1100);
    check(deck.player.setSource({}, rate), "no source");
    deck.play(1, false, 512);
    require(deck.heard[0].back() == T{} && roughest(deck.heard[0]) < .05, "changing the sound");
}
template <class T> void loops() {
    auto memory = noise<T>(2, 60000);
    for (const bool kept : {false, true}) {
        Deck<T> deck(memory);
        check(deck.player.setLoop(5000, 9000), "loop");
        deck.play(1, kept, 25000);
        // Turn after turn the loop itself, but for the crossfade at its start.
        for (std::size_t i = 0; i < 25000; ++i) {
            const auto place = i < 9000 ? i : 5000 + (i - 9000) % 4000;
            if (i < 9000 || place >= 5144)
                require(deck.heard[1][i] == memory.channels[1][place], "loop");
        }
        require(deck.player.position() == 5000 + 0., "loop position");
    }
    // Shorter than the crossfade.
    Deck<T> tiny(memory);
    check(tiny.player.setLoop(1000, 1016), "tiny loop");
    tiny.play(1, false, 5000);
    require(tiny.player.position() >= 1000 && tiny.player.position() < 1016, "tiny loop position");
    // Behind the loop, playing goes on.
    Deck<T> beyond(memory);
    check(beyond.player.jump(20000), "jump");
    check(beyond.player.setLoop(5000, 9000), "loop");
    beyond.play(1, false, 4000);
    require(beyond.player.position() == 24000, "past the loop");
}
template <class T> void sameWhateverTheBlocks() {
    auto memory = noise<T>(2, 200000);
    for (const bool kept : {false, true}) {
        std::vector<std::vector<T>> reference;
        for (const std::size_t block : {4096u, 512u, 77u, 1u}) {
            Deck<T> deck(memory, 44100, block);
            check(deck.player.setLoop(3000, 9000.5), "loop");
            deck.play(1.21, kept, 20000);
            if (reference.empty())
                reference = deck.heard;
            require(deck.heard == reference, "blocks change the sound");
        }
    }
}
template <class T> void refusals() {
    VariableSpeedPlayer<T> player;
    std::vector<T> data(512, T(3));
    T* out = data.data();
    const std::array<T*, 2> two{out, out + 256};
    require(player.process(1, false, {&out, 1, 64}) == Status::not_prepared &&
                player.jump(0) == Status::not_prepared && player.position() == 0,
            "not prepared");
    require(player.prepare({rate, 64, 65}) == Status::invalid_spec &&
                player.prepare({rate, 64, 1}, {192000, 17, 0}) == Status::invalid_argument &&
                player.prepare({rate, 64, 1}, {192000, 0, 0}) == Status::invalid_argument &&
                player.prepare({rate, 64, 1}, {0, 8, 0}) == Status::invalid_argument,
            "refused configuration");
    auto memory = noise<T>(1, 5000);
    check(player.prepare({rate, 256, 1}), "prepare");
    check(player.process(1, false, {&out, 1, 256}), "without a source");
    require(data[0] == T{} && data[255] == T{}, "silent without a source");
    check(player.setSource(memory.reader(), rate), "source");
    const auto nan = std::numeric_limits<double>::quiet_NaN();
    require(player.setSource(memory.reader(), 200000) == Status::invalid_argument &&
                player.jump(nan) == Status::invalid_argument &&
                player.start(0, 9) == Status::invalid_argument &&
                player.setLoop(10, 20) == Status::invalid_argument &&
                player.process(nan, false, {&out, 1, 64}) == Status::invalid_argument &&
                player.process(8.5, false, {&out, 1, 64}) == Status::invalid_argument &&
                player.process(1, false, {&out, 1, 300}) == Status::block_too_large &&
                player.process(1, false, {two.data(), 2, 64}) == Status::channel_mismatch &&
                player.position() == 0,
            "refused calls change nothing");
    // A hole in the source: silence and its status, time going on.
    memory.missingFrom = 128;
    require(player.process(1, false, {&out, 1, 256}) == Status::would_block, "missing frames");
    require(data[127] == memory.channels[0][127] && data[128] == T{} && data[255] == T{} &&
                player.position() == 256,
            "silence where frames are missing");
    memory.missingFrom = 1 << 20;
    memory.channels[0][300] = std::numeric_limits<T>::infinity();
    require(player.process(1, false, {&out, 1, 256}) == Status::invalid_argument &&
                isFinite(data[44]),
            "infinite frames are not played");
    check(player.process(1, false, {&out, 1, 256}), "afterwards");
    require(data[0] == memory.channels[0][512], "afterwards, the source again");
    player.reset();
    require(player.position() == 768 && player.speed() == 0, "reset keeps the place");
}
template <class T> void allocationFree() {
    struct Audit {
        Memory<T> memory = noise<T>(2, 100000);
        Deck<T> deck{memory, 44100};
        std::vector<T> left = std::vector<T>(512), right = std::vector<T>(512);
        std::array<T*, 2> out{left.data(), right.data()};
        bool failed = false;
    } audit;
    runRealtimeAudit(
        [](void* context) noexcept {
            auto& a = *static_cast<Audit*>(context);
            auto& p = a.deck.player;
            const AudioBlock<T> out{a.out.data(), 2, 512};
            for (int i = 0; i < 200; ++i) {
                if (i % 17 == 0)
                    a.failed |= p.jump(i * 300.) != Status::ok;
                if (i == 90)
                    a.failed |= p.setSource(a.memory.reader(), 96000) != Status::ok;
                if (i == 120)
                    a.failed |= p.setLoop(p.position(), p.position() + 700) != Status::ok;
                if (i == 150)
                    a.failed |= p.stop(400) != Status::ok || p.start(500, 1) != Status::ok;
                a.failed |= p.process(std::sin(i * .1) * 2, i % 5 != 0, out) != Status::ok;
            }
            p.clearLoop();
            p.reset();
        },
        &audit);
    require(!audit.failed, "audited calls");
}
template <class T> void typed() {
    exact<T>();
    pitches<T>();
    keptPitch<T>();
    noClicks<T>();
    loops<T>();
    sameWhateverTheBlocks<T>();
    refusals<T>();
    allocationFree<T>();
}
} // namespace
void variableSpeedRegression() {
    typed<float>();
    typed<double>();
}
