#include "GraphTestTools.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <deque>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
void runRealtimeAudit(void (*)(void*) noexcept, void*);
namespace {
using namespace graphtest;
constexpr std::uint32_t in = graphInputNode, out = graphOutputNode;
constexpr double rate = 48000;
void require(bool value, const std::string& what) {
    if (!value)
        throw std::runtime_error("live graph: " + what);
}
void ok(Status status, const std::string& what) {
    require(status == Status::ok, what + ", status " + std::to_string(int(status)));
}
const std::vector<DspBus> one{{0, 1}}, two{{0, 2}};

// Plays a graph over one input and one output bus of `channels` channels.
template <class T> struct Player {
    LiveGraph<T>& graph;
    std::size_t channels, block;
    std::function<T(std::uint64_t, std::size_t)> signal;
    AudioBuffer<T> input, output;
    std::vector<T> heard; // First channel.
    std::uint64_t frame = 0;
    Player(LiveGraph<T>& g, std::size_t width, std::size_t frames,
           std::function<T(std::uint64_t, std::size_t)> s)
        : graph(g), channels(width), block(frames), signal(std::move(s)) {
        ok(input.resize(width, frames), "player input");
        ok(output.resize(width, frames), "player output");
    }
    [[nodiscard]] Status step(std::size_t frames) {
        for (std::size_t ch = 0; ch < channels; ++ch)
            for (std::size_t i = 0; i < frames; ++i)
                input.block().channel(ch)[i] = signal(frame + i, ch);
        const std::array<LiveGraphInput<T>, 1> ins{{{0, input.block(frames)}}};
        const std::array<LiveGraphOutput<T>, 1> outs{{{0, output.block(frames)}}};
        const auto status = graph.process(ins, outs);
        frame += frames;
        const auto first = output.block(frames).channel(0);
        heard.insert(heard.end(), first.begin(), first.end());
        return status;
    }
    void play(std::size_t frames) {
        while (frames) {
            const auto count = std::min(frames, block);
            ok(step(count), "play");
            frames -= count;
        }
    }
    // Until the last version is heard alone.
    void settle(const std::string& what) {
        for (int i = 0; graph.settledRevision() != graph.publishedRevision(); ++i) {
            require(i < 4000, what + ": never settles");
            ok(step(block), what);
        }
    }
};
template <class T> T slowSine(std::uint64_t frame, std::size_t) {
    return static_cast<T>(0.5 * std::sin(2 * std::numbers::pi * 100 / rate * double(frame)));
}
// A step or a kink is sharp in the fourth difference, a slow sine and a smooth fade are not.
template <class T> double roughness(const std::vector<T>& x, std::size_t from = 0) {
    double worst = 0;
    for (std::size_t i = std::max<std::size_t>(from, 4); i < x.size(); ++i) {
        const double d = double(x[i]) - 4 * double(x[i - 1]) + 6 * double(x[i - 2]) -
                         4 * double(x[i - 3]) + double(x[i - 4]);
        if (!(std::abs(d) <= worst))
            worst = std::isfinite(d) ? std::abs(d) : 1e300;
    }
    return worst;
}
// 20 ms fades of a signal of about 1 stay far below. A jump of 0.01 is above.
constexpr double smooth = 2e-3;

template <class T> void continuity() {
    const ProcessSpec spec{rate, 64, 1};
    Unit<T> oscillator, other, late;
    oscillator.prepare({}, one, 0, 0);
    oscillator.oscillates = true;
    other.prepare(one, one, 0, 0);
    late.prepare(one, one, 700, 0);
    LiveGraph<T> graph;
    require(graph.publish(one, one, {}, {}) == Status::not_prepared, "publish before prepare");
    ok(graph.prepare(spec), "prepare");
    Player<T> player(graph, 1, 64, slowSine<T>);
    require(player.step(64) == Status::not_prepared, "process before the first version");
    player.heard.clear();
    Wiring<T> wiring{one, one, {oscillator.node(7)}, {{7, 0, out, 0, 1}}};
    ok(wiring.publish(graph), "first version");
    require(graph.publishedRevision() == 1 && graph.settledRevision() == 0, "first revision");
    player.play(64);
    require(graph.settledRevision() == 1, "the first version plays at once");
    // Branches that add silence come and go: the oscillator must not notice.
    std::uint64_t blocks = 1;
    for (int round = 0; round < 6; ++round) {
        auto next = wiring;
        if (round % 2 == 0) {
            next.nodes.push_back(other.node(9));
            next.connections.push_back({in, 0, 9, 0, 1});
            next.connections.push_back({9, 0, out, 0, 1});
        }
        ok(next.publish(graph), "edit around the oscillator");
        for (int i = 0; i < 40; ++i, ++blocks)
            player.play(64);
        require(graph.settledRevision() == graph.publishedRevision(), "edits settle");
    }
    require(oscillator.calls == blocks, "one call per block");
    for (std::size_t i = 0; i < player.heard.size(); ++i)
        require(player.heard[i] == static_cast<T>(sineAtPhase(double(i) * oscillator.increment)),
                "the oscillator goes on to the last bit");
    // A parallel branch with latency delays the oscillator: both delays cross, nothing jumps.
    const auto before = player.heard.size();
    auto next = wiring;
    next.nodes.push_back(late.node(11));
    next.connections.push_back({in, 0, 11, 0, 1});
    next.connections.push_back({11, 0, out, 0, 1});
    ok(next.publish(graph), "latency edit");
    require(graph.timing().latencyFrames == 700, "timing of the published version");
    player.settle("latency edit");
    player.play(64); // The last block of the fade is over.
    require(roughness(player.heard, before) < smooth, "a latency change crossfades");
    for (std::size_t i = player.heard.size() - 64; i < player.heard.size(); ++i)
        require(player.heard[i] ==
                    static_cast<T>(sineAtPhase(double(i - 700) * oscillator.increment)),
                "the oscillator is aligned with the new branch");
}

// Each kind of edit on a slow sine: no jump, and every node called exactly once per block.
template <class T> void smoothEdits() {
    const ProcessSpec spec{rate, 128, 1};
    Unit<T> a, b, c;
    a.prepare(one, one, 0, 0.8);
    b.prepare(one, one, 300, 0.7);
    c.prepare(one, one, 40, 0.5);
    LiveGraph<T> graph;
    ok(graph.prepare(spec), "prepare");
    Player<T> player(graph, 1, 128, slowSine<T>);
    const DspConnection inA{in, 0, 1, 0, 1}, inB{in, 0, 2, 0, 1}, aOut{1, 0, out, 0, 1},
        bOut{2, 0, out, 0, 1}, aB{1, 0, 2, 0, 1}, bA{2, 0, 1, 0, 1}, inC{in, 0, 3, 0, 1},
        cOut{3, 0, out, 0, 1}, through{in, 0, out, 0, 0.5};
    const auto wire = [&](std::vector<DspNode<T>> nodes, std::vector<DspConnection> list) {
        return Wiring<T>{one, one, std::move(nodes), std::move(list)};
    };
    auto louder = through;
    louder.gain = -0.9;
    struct Edit {
        const char* name;
        Wiring<T> wiring;
        std::set<Unit<T>*> playing;
    };
    std::vector<Edit> edits{
        {"first", wire({a.node(1)}, {inA, aOut}), {&a}},
        {"parallel branch with latency",
         wire({a.node(1), b.node(2)}, {inA, inB, aOut, bOut}),
         {&a, &b}},
        {"series", wire({a.node(1), b.node(2)}, {inA, aB, bOut}), {&a, &b}},
        {"reversed series, a loop with the one before",
         wire({a.node(1), b.node(2)}, {inB, bA, aOut}),
         {&a, &b}},
        {"node replaced", wire({a.node(1), c.node(3)}, {inA, aOut, inC, cOut}), {&a, &c}},
        {"node gone", wire({c.node(3)}, {inC, cOut}), {&c}},
        {"direct path", wire({c.node(3)}, {inC, cOut, through}), {&c}},
        {"other gain", wire({c.node(3)}, {inC, cOut, louder}), {&c}},
        {"same node with another id",
         wire({c.node(33)}, {{in, 0, 33, 0, 1}, {33, 0, out, 0, 1}}),
         {&c}},
        {"silence", wire({}, {}), {}},
        {"sound again", wire({a.node(1)}, {inA, aOut}), {&a}}};
    std::map<Unit<T>*, std::uint64_t> calls;
    std::set<Unit<T>*> previous;
    for (auto& edit : edits) {
        if (!previous.empty() || player.frame)
            player.play(4096);
        const auto from = player.heard.size();
        ok(edit.wiring.publish(graph), edit.name);
        for (int i = 0; graph.settledRevision() != graph.publishedRevision(); ++i) {
            require(i < 200, std::string(edit.name) + ": never settles");
            for (auto* unit : {&a, &b, &c})
                calls[unit] = unit->calls;
            ok(player.step(1 + std::size_t(i * 37) % 128), edit.name);
            for (auto* unit : {&a, &b, &c}) {
                const auto count = unit->calls - calls[unit];
                const bool goesOn = edit.playing.contains(unit) && previous.contains(unit);
                require(goesOn ? count == 1 : count <= 1,
                        std::string(edit.name) + ": calls per block");
            }
        }
        previous = edit.playing;
        for (auto* unit : {&a, &b, &c})
            calls[unit] = unit->calls;
        player.play(2048);
        for (auto* unit : {&a, &b, &c})
            require(unit->calls - calls[unit] == (edit.playing.contains(unit) ? 16u : 0u),
                    std::string(edit.name) + ": only the nodes of the version are called");
        if (&edit != &edits.front())
            require(roughness(player.heard, from) < smooth,
                    std::string(edit.name) + ": jump " +
                        std::to_string(roughness(player.heard, from)));
    }
}

template <class T> void gains() {
    const ProcessSpec spec{rate, 512, 1};
    const DspConnection path{in, 0, out, 0, 1};
    const auto level = [&](double gain) {
        auto c = path;
        c.gain = gain;
        return c;
    };
    const auto constant = [](std::uint64_t, std::size_t) { return T{1}; };
    std::vector<T> expected;
    for (const std::size_t block : {512, 64, 7}) {
        LiveGraph<T> graph;
        ok(graph.prepare(spec), "prepare");
        const Wiring<T> wiring{one, one, {}, {path}};
        ok(wiring.publish(graph), "publish");
        Player<T> player(graph, 1, block, constant);
        require(graph.setGain(level(0)) == Status::not_prepared, "no version plays yet");
        player.play(1);
        ok(graph.setGain(level(0.25), 100), "setGain");
        for (int i = 0; i < 3; ++i) {
            player.play(20);
            ok(graph.setGain(level(0.25), 100), "the same request goes on");
        }
        player.play(500);
        for (std::size_t i = 0; i < 200; ++i)
            require(std::abs(double(player.heard[i + 1]) -
                             (i < 100 ? 1 - 0.75 * double(i + 1) / 100 : 0.25)) < 1e-6,
                    "straight ramp");
        if (expected.empty())
            expected = player.heard;
        require(expected == player.heard, "a ramp does not depend on the blocks");
        require(graph.setGain({1, 0, out, 0, 1}) == Status::invalid_argument &&
                    graph.setGain(level(65)) == Status::invalid_argument &&
                    graph.setGain(level(std::numeric_limits<double>::quiet_NaN())) ==
                        Status::invalid_argument,
                "refused gains");
        // The description of a version wins over what came before it, not over what comes after.
        ok(wiring.publish(graph), "same description again");
        player.settle("gain of the version");
        player.play(10);
        require(player.heard.back() == 1, "the new version sets its gain");
        ok(wiring.publish(graph), "same description again");
        ok(graph.setGain(level(0.5), 0), "setGain after the publication");
        player.settle("gain after the publication");
        player.play(2000);
        require(player.heard.back() == T{0.5}, "a gain set after the publication stays");
        // reset ends a ramp.
        ok(graph.setGain(level(0), 100000), "long ramp");
        graph.reset();
        player.play(1);
        require(player.heard.back() == 0, "reset ends a ramp");
    }
    // The same on a fixed graph; twin connections cannot be told apart.
    MultiBusGraph<T> fixed;
    require(fixed.setGain(path) == Status::not_prepared, "fixed graph not prepared");
    const std::array<DspConnection, 2> twins{path, path};
    ok(fixed.prepare(spec, one, one, {}, twins), "twin connections");
    require(fixed.setGain(path) == Status::ambiguous, "ambiguous gain");
    ok(fixed.prepare(spec, one, one, {}, std::span(twins).first(1)), "fixed graph");
    ok(fixed.setGain(level(0.25), 100), "fixed gain");
    AudioBuffer<T> audio;
    ok(audio.resize(1, 512), "audio");
    std::fill_n(audio.block().channel(0).data(), 512, T{1});
    std::array<AudioBlock<const T>, 1> input{audio.block()};
    std::array<AudioBlock<T>, 1> output{audio.block()};
    ok(fixed.process(input, output), "fixed process");
    for (std::size_t i = 0; i < 200; ++i)
        require(audio.block().channel(0)[i] == expected[i + 1], "fixed graph ramp");
    LiveGraph<T> live;
    ok(live.prepare(spec), "prepare");
    require(live.publish(one, one, {}, twins) == Status::invalid_argument &&
                live.publishedRevision() == 0,
            "a live graph refuses twin connections");
}

// Buses appear, change width and go; the host passes what it has.
template <class T> void externalBuses() {
    const ProcessSpec spec{rate, 256, 1};
    LiveGraph<T> graph;
    ok(graph.prepare(spec), "prepare");
    const std::vector<DspBus> mono{{0, 1}}, more{{0, 1}, {5, 2}}, wide{{0, 2}};
    ok(graph.publish(mono, mono, {}, std::vector<DspConnection>{{in, 0, out, 0, 1}}), "mono");
    AudioBuffer<T> a, b, x, y;
    ok(a.resize(1, 256), "buffer");
    ok(b.resize(2, 256), "buffer");
    ok(x.resize(2, 256), "buffer");
    ok(y.resize(3, 256), "buffer");
    std::vector<T> main, side, right;
    std::uint64_t frame = 0;
    const auto play = [&](std::size_t blocks) {
        for (std::size_t n = 0; n < blocks; ++n) {
            for (std::size_t i = 0; i < 256; ++i, ++frame) {
                a.block().channel(0)[i] = slowSine<T>(frame, 0);
                b.block().channel(0)[i] = slowSine<T>(frame + 100, 0);
                b.block().channel(1)[i] = slowSine<T>(frame + 200, 0);
            }
            // An unknown bus is ignored, an unknown output is silent.
            const std::array<LiveGraphInput<T>, 3> ins{
                {{77, a.block()}, {5, b.block()}, {0, a.block()}}};
            const std::array<LiveGraphOutput<T>, 2> outs{{{5, y.block()}, {0, x.block()}}};
            for (auto& sample : y.block().channel(2))
                sample = 9;
            ok(graph.process(ins, outs), "buses");
            for (std::size_t i = 0; i < 256; ++i) {
                main.push_back(x.block().channel(0)[i]);
                right.push_back(x.block().channel(1)[i]);
                side.push_back(y.block().channel(0)[i]);
                require(y.block().channel(2)[i] == 0, "a channel without source is silent");
            }
        }
    };
    play(20);
    require(main.back() == slowSine<T>(frame - 1, 0) && side.back() == 0, "mono version");
    ok(graph.publish(more, more, {},
                     std::vector<DspConnection>{{in, 0, out, 0, 1}, {in, 5, out, 5, 1}}),
       "bus added");
    play(20);
    require(side.back() == slowSine<T>(frame + 99, 0), "added bus");
    ok(graph.publish(wide, wide, {}, std::vector<DspConnection>{{in, 0, out, 0, 1}}),
       "bus widened, other bus gone");
    play(20);
    require(main.back() == slowSine<T>(frame - 1, 0) && side.back() == 0 && right.back() == 0 &&
                graph.settledRevision() == 3,
            "a mono block on a stereo bus");
    require(roughness(main) < smooth && roughness(side) < smooth && roughness(right) < smooth,
            "buses change without a jump: " + std::to_string(roughness(main)) + " " +
                std::to_string(roughness(side)) + " " + std::to_string(roughness(right)));
    // Refused blocks.
    const std::array<LiveGraphOutput<T>, 2> same{{{0, x.block()}, {5, x.block()}}};
    require(graph.process({}, same) == Status::partial_overlap &&
                graph.process({}, {}) == Status::invalid_argument,
            "refused blocks");
    const std::array<LiveGraphInput<T>, 1> shorter{{{0, a.block(8)}}};
    const std::array<LiveGraphOutput<T>, 1> normal{{{0, x.block()}}};
    require(graph.process(shorter, normal) == Status::invalid_argument, "other block length");
}

template <class T> void troubles() {
    const ProcessSpec spec{rate, 64, 1};
    Unit<T> good, noisy, failing;
    good.prepare(one, one, 0, 1);
    noisy.prepare(one, one, 500, 1);
    noisy.poisoned = 500; // Invalid as long as its latency is not filled.
    failing.prepare(one, one, 0, 1);
    LiveGraph<T> graph;
    ok(graph.prepare(spec), "prepare");
    Player<T> player(graph, 1, 64, slowSine<T>);
    const std::vector<DspConnection> toGood{{in, 0, 1, 0, 1}, {1, 0, out, 0, 1}},
        both{{in, 0, 1, 0, 1}, {1, 0, out, 0, 1}, {in, 0, 2, 0, 1}, {2, 0, out, 0, 1}};
    ok(graph.publish(one, one, std::vector<DspNode<T>>{good.node(1)}, toGood), "good");
    player.play(1024);
    ok(graph.publish(one, one, std::vector<DspNode<T>>{good.node(1), noisy.node(2)}, both),
       "node that starts with NaN");
    player.settle("node that starts with NaN");
    player.play(1024);
    require(roughness(player.heard) < smooth, "what is not heard yet does not matter");
    ok(graph.publish(one, one, std::vector<DspNode<T>>{good.node(1), failing.node(2)}, both),
       "failing node");
    player.settle("node before its failure");
    // A refused publication changes nothing, even with a version on its way.
    ok(graph.publish(one, one, std::vector<DspNode<T>>{good.node(1)}, toGood), "without it");
    const std::vector<DspConnection> loop{{1, 0, 1, 0, 1}, {1, 0, out, 0, 1}};
    require(graph.publish(one, one, std::vector<DspNode<T>>{good.node(1)}, loop) ==
                    Status::invalid_argument &&
                graph.publishedRevision() == 4,
            "refused publication");
    // The node that leaves fails: the block is silent, but the change goes on to its end.
    failing.answer = Status::io_error;
    int refused = 0;
    for (int i = 0; graph.settledRevision() != 4; ++i) {
        require(i < 100, "a failing node cannot hold a change");
        const auto status = player.step(64);
        require(status == Status::io_error || status == Status::ok, "status of the node");
        if (status != Status::ok) {
            ++refused;
            require(player.heard.back() == 0, "a failed block is silent");
        }
    }
    player.play(64);
    require(refused > 0 && player.heard.back() == slowSine<T>(player.frame - 1, 0),
            "the graph plays on without the failing node");
    require(LiveGraph<T>{}.settledRevision() == 0 && LiveGraph<T>{}.timing().latencyFrames == 0,
            "empty graph");
    LiveGraphConfig config;
    config.fadeSeconds = -1;
    require(graph.prepare(spec, config) == Status::invalid_argument, "refused fade");
}

// A bypassed node with latency keeps its place in time when that latency changes.
template <class T> void bypasses() {
    const ProcessSpec spec{rate, 100, 1};
    Unit<T> node;
    node.prepare(one, one, 200, 0.1);
    LiveGraph<T> graph;
    ok(graph.prepare(spec), "prepare");
    Player<T> player(graph, 1, 100, slowSine<T>);
    const std::vector<DspConnection> chain{{in, 0, 4, 0, 1}, {4, 0, out, 0, 1}};
    auto described = node.node(4);
    described.bypassed = true;
    ok(graph.publish(one, one, std::span(&described, 1), chain), "bypassed from the start");
    player.play(2000);
    require(player.heard.back() == slowSine<T>(player.frame - 201, 0), "described bypass");
    for (const std::size_t latency : {900, 50, 0, 120}) {
        described.timing.latencyFrames = latency;
        const auto from = player.heard.size();
        ok(graph.publish(one, one, std::span(&described, 1), chain), "other latency");
        player.settle("other latency");
        player.play(200);
        require(player.heard.back() == slowSine<T>(player.frame - latency - 1, 0) &&
                    roughness(player.heard, from) < smooth,
                "the bypass follows the latency");
    }
    described = node.node(4);
    described.timing.latencyFrames = 120;
    ok(graph.publish(one, one, std::span(&described, 1), chain), "active again");
    ok(graph.setBypassed(4, true), "setBypassed after the publication");
    player.play(5000);
    require(player.heard.back() == slowSine<T>(player.frame - 121, 0), "a later request wins");
    ok(graph.publish(one, one, std::span(&described, 1), chain), "active again");
    player.play(5000);
    require(player.heard.back() == static_cast<T>(0.1 * double(slowSine<T>(player.frame - 201, 0))),
            "the version sets the bypass");
    require(graph.setBypassed(5, true) == Status::invalid_argument, "unknown node");
}

// Random descriptions over a pool of nodes. The graph is acyclic; two of them together may not be.
template <class T> struct Pool {
    static constexpr std::uint32_t count = 14;
    std::mt19937 random;
    std::array<std::unique_ptr<Unit<T>>, count> units;
    std::array<bool, count> bypassed{};
    explicit Pool(unsigned seed) : random(seed) {}
    std::size_t below(std::size_t limit) {
        return std::uniform_int_distribution<std::size_t>(0, limit - 1)(random);
    }
    std::unique_ptr<Unit<T>> make() {
        auto unit = std::make_unique<Unit<T>>();
        std::vector<DspBus> ins, outs;
        for (std::uint32_t b = 0; b < below(3); ++b)
            ins.push_back({b, 1 + below(2)});
        for (std::uint32_t b = 0; b < 1 + below(2); ++b)
            outs.push_back({b, 1 + below(2)});
        const double gain = double(1 + below(7)) / 8, feed = double(below(5)) / 16;
        unit->prepare(ins, outs, below(3) ? 0 : below(90), gain, feed);
        return unit;
    }
    // Replaces some nodes, then wires them in a random order.
    Wiring<T> next(std::vector<std::unique_ptr<Unit<T>>>& gone) {
        for (std::size_t i = 0; i < count; ++i)
            if (!units[i] || below(6) == 0) {
                if (units[i])
                    gone.push_back(std::move(units[i]));
                units[i] = make();
                bypassed[i] = below(5) == 0;
            }
        Wiring<T> w;
        w.ins = {{0, 1 + below(2)}, {3, 2}};
        w.outs = {{0, 2}};
        if (below(2))
            w.outs.push_back({8, 1});
        std::vector<std::uint32_t> order;
        for (std::uint32_t i = 0; i < count; ++i)
            if (below(4))
                order.push_back(i);
        std::shuffle(order.begin(), order.end(), random);
        const auto wire = [&](std::uint32_t from, const std::vector<DspBus>& sources,
                              std::uint32_t to, const std::vector<DspBus>& destinations,
                              std::size_t chance) {
            for (const auto& a : sources)
                for (const auto& b : destinations)
                    if (a.channels == b.channels && below(chance) == 0)
                        w.connections.push_back({from, a.id, to, b.id, double(below(9)) / 8 - 0.5});
        };
        for (std::size_t i = 0; i < order.size(); ++i) {
            auto& unit = *units[order[i]];
            wire(in, w.ins, order[i] + 1, unit.ins, 3);
            for (std::size_t j = 0; j < i; ++j)
                wire(order[j] + 1, units[order[j]]->outs, order[i] + 1, unit.ins, 4);
            wire(order[i] + 1, unit.outs, out, w.outs, 3);
        }
        wire(in, w.ins, out, w.outs, 4);
        std::shuffle(w.connections.begin(), w.connections.end(), random);
        std::shuffle(order.begin(), order.end(), random);
        for (const auto i : order) {
            w.nodes.push_back(units[i]->node(i + 1));
            w.nodes.back().bypassed = bypassed[i];
        }
        return w;
    }
};
// Blocks of noise for the two input buses, and blocks for the two outputs.
template <class T> struct Blocks {
    std::array<AudioBuffer<T>, 4> buffers;
    std::mt19937 noise{99};
    std::size_t frames = 0;
    Blocks() {
        for (std::size_t i = 0; i < 4; ++i)
            ok(buffers[i].resize(2, 64), "blocks");
    }
    void draw(std::size_t count) {
        frames = count;
        std::uniform_real_distribution<double> range(-1, 1);
        for (std::size_t b = 0; b < 2; ++b)
            for (std::size_t ch = 0; ch < 2; ++ch)
                for (auto& sample : buffers[b].block(count).channel(ch))
                    sample = static_cast<T>(range(noise));
    }
    [[nodiscard]] Status process(LiveGraph<T>& graph) {
        const std::array<LiveGraphInput<T>, 2> ins{
            {{0, buffers[0].block(frames)}, {3, buffers[1].block(frames)}}};
        const std::array<LiveGraphOutput<T>, 2> outs{
            {{0, buffers[2].block(frames)}, {8, buffers[3].block(frames)}}};
        return graph.process(ins, outs);
    }
};
// After any sequence of edits, the output is that of the last graph prepared directly.
template <class T> void sameAsDirect(unsigned seed, const GraphExecutor& executor) {
    const std::string what = "random edits " + std::to_string(seed);
    Pool<T> pool(seed);
    std::vector<std::unique_ptr<Unit<T>>> gone;
    LiveGraph<T> live, twin;
    LiveGraphConfig config;
    config.fadeSeconds = 0.002;
    config.closeSeconds = 0.001;
    ok(live.prepare({rate, 64, 1}, config), what);
    config.graph.executor = executor;
    Blocks<T> blocks;
    std::map<const void*, std::uint64_t> before;
    for (int round = 0; round < 12; ++round) {
        Wiring<T> wiring;
        for (std::size_t edits = 1 + pool.below(3); edits; --edits) {
            wiring = pool.next(gone);
            ok(wiring.publish(live), what);
            for (std::size_t n = pool.below(6); n; --n) {
                blocks.draw(1 + pool.below(64));
                ok(blocks.process(live), what);
            }
        }
        for (int i = 0; live.settledRevision() != live.publishedRevision(); ++i) {
            require(i < 4000, what + ": never settles");
            blocks.draw(1 + pool.below(64));
            before.clear();
            for (const auto& unit : pool.units)
                before[unit.get()] = unit->calls;
            ok(blocks.process(live), what);
            for (const auto& unit : pool.units)
                require(unit->calls - before[unit.get()] <= 1, what + ": called twice");
        }
        // The contexts of the versions before are free now.
        for (auto& unit : gone)
            unit->alive = false;
        // A direct graph over new nodes with the same settings.
        std::deque<Unit<T>> copies;
        auto direct = wiring;
        for (auto& node : direct.nodes) {
            const auto& unit = *static_cast<Unit<T>*>(node.context);
            copies.emplace_back().prepare(unit.ins, unit.outs, unit.latency, unit.gain, unit.feed);
            const bool bypassed = node.bypassed;
            node = copies.back().node(node.id);
            node.bypassed = bypassed;
        }
        MultiBusGraph<T> fixed;
        GraphOptions options;
        options.executor = executor;
        ok(direct.prepare(fixed, {rate, 64, 1}, options), what);
        require(fixed.timing().latencyFrames == live.timing().latencyFrames &&
                    fixed.timing().tailFrames == live.timing().tailFrames,
                what + ": timing");
        std::array<AudioBuffer<T>, 4> own;
        for (auto& buffer : own)
            ok(buffer.resize(2, 64), what);
        for (std::size_t played = 0; played < 2600;) {
            const auto frames = 1 + pool.below(64);
            blocks.draw(frames);
            const auto part = [&](AudioBuffer<T>& buffer, std::size_t channels) {
                return AudioBlock<T>(buffer.block().channelData(), channels, frames);
            };
            std::vector<AudioBlock<const T>> ins;
            for (std::size_t b = 0; b < 2; ++b)
                ins.push_back(part(blocks.buffers[b], wiring.ins[b].channels));
            std::vector<AudioBlock<T>> outs;
            for (std::size_t b = 0; b < wiring.outs.size(); ++b)
                outs.push_back(part(own[b], wiring.outs[b].channels));
            ok(fixed.process(ins, outs), what);
            ok(blocks.process(live), what);
            played += frames;
            if (played < 1800) // Longer than every path of the graph and than its nodes' memory.
                continue;
            for (std::size_t b = 0; b < outs.size(); ++b)
                for (std::size_t ch = 0; ch < outs[b].channels(); ++ch)
                    for (std::size_t i = 0; i < frames; ++i)
                        require(outs[b].channel(ch)[i] ==
                                    blocks.buffers[2 + b].block().channel(ch)[i],
                                what + ": the output is not that of the same graph");
        }
        for (const auto& unit : gone)
            require(!unit->calledDead, what + ": a released context was called");
        gone.clear();
    }
}
// Two live graphs that receive the same edits, one alone and one with an executor.
template <class T> void sameWithThreads(unsigned seed, const GraphExecutor& executor) {
    const std::string what =
        "threads " + std::to_string(executor.workers) + " seed " + std::to_string(seed);
    std::array<Pool<T>, 2> pools{Pool<T>(seed), Pool<T>(seed)};
    std::array<LiveGraph<T>, 2> graphs;
    std::array<Blocks<T>, 2> blocks;
    std::array<std::vector<std::unique_ptr<Unit<T>>>, 2> gone;
    std::mt19937 random(seed);
    const auto below = [&](std::size_t limit) { return std::size_t(random() % limit); };
    for (std::size_t g = 0; g < 2; ++g) {
        LiveGraphConfig config;
        config.fadeSeconds = 0.004;
        if (g)
            config.graph.executor = executor;
        ok(graphs[g].prepare({rate, 64, 1}, config), what);
    }
    for (int block = 0; block < 300; ++block) {
        const bool edit = block % 25 == 0, bypass = below(4) == 0, gain = below(4) == 0;
        const auto frames = 1 + below(64);
        const auto id = std::uint32_t(1 + below(Pool<T>::count));
        const auto pick = below(1000), ramp = below(200);
        for (std::size_t g = 0; g < 2; ++g) {
            static thread_local std::array<Wiring<T>, 2> wirings;
            if (edit) {
                wirings[g] = pools[g].next(gone[g]);
                ok(wirings[g].publish(graphs[g]), what);
            }
            blocks[g].draw(frames);
            ok(blocks[g].process(graphs[g]), what);
            if (bypass)
                (void)graphs[g].setBypassed(id, pick % 2 != 0, ramp);
            if (gain && !wirings[g].connections.empty()) {
                auto c = wirings[g].connections[pick % wirings[g].connections.size()];
                c.gain = double(pick) / 1000;
                (void)graphs[g].setGain(c, ramp);
            }
        }
        for (std::size_t b = 2; b < 4; ++b)
            for (std::size_t ch = 0; ch < 2; ++ch)
                for (std::size_t i = 0; i < frames; ++i)
                    require(blocks[0].buffers[b].block().channel(ch)[i] ==
                                blocks[1].buffers[b].block().channel(ch)[i],
                            what + ": the samples depend on the threads");
    }
}

// The status with threads is that of a single thread, whichever node fails first in time.
void failures(const GraphExecutor& executor) {
    std::array<Unit<float>, 40> units;
    std::vector<DspNode<float>> nodes;
    std::vector<DspConnection> connections;
    for (std::uint32_t i = 0; i < 40; ++i) {
        units[i].prepare(one, one, 0, 1);
        nodes.push_back(units[i].node(i + 1));
        connections.push_back({i < 8 ? in : i - 7, 0, i + 1, 0, 1});
        connections.push_back({i + 1, 0, out, 0, 1});
    }
    AudioBuffer<float> audio;
    ok(audio.resize(1, 16), "audio");
    std::array<AudioBlock<const float>, 1> input{audio.block()};
    std::array<AudioBlock<float>, 1> output{audio.block()};
    std::mt19937 random(5);
    for (int round = 0; round < 60; ++round) {
        std::array<Status, 2> status{};
        for (auto& unit : units)
            unit.answer = Status::ok;
        for (int i = 0; i < 3; ++i)
            units[random() % 40].answer = static_cast<Status>(1 + random() % 15);
        for (std::size_t g = 0; g < 2; ++g) {
            GraphOptions options;
            if (g)
                options.executor = executor;
            MultiBusGraph<float> graph;
            ok(graph.prepare({rate, 16, 1}, one, one, nodes, connections, options), "failures");
            status[g] = graph.process(input, output);
        }
        require(status[0] == status[1] && status[0] != Status::ok, "same failure with threads");
    }
}

// The first node only ends once a chain that does not depend on it has reached its own end.
void slowNode() {
    struct Link {
        std::atomic<bool>* reached;
        bool waits, ends, late = false;
        static Status process(void* self, std::span<const AudioBlock<const float>>,
                              std::span<AudioBlock<float>>) noexcept {
            auto& link = *static_cast<Link*>(self);
            if (link.ends)
                *link.reached = true;
            const auto start = std::chrono::steady_clock::now();
            while (link.waits && !*link.reached && !link.late) {
                std::this_thread::yield();
                link.late = std::chrono::steady_clock::now() - start > std::chrono::seconds(5);
            }
            return Status::ok;
        }
    };
    std::atomic<bool> reached{false};
    std::array<Link, 9> links;
    std::vector<DspNode<float>> nodes;
    std::vector<DspConnection> connections;
    for (std::uint32_t i = 0; i < 9; ++i) {
        links[i] = {&reached, i == 0, i == 8};
        nodes.push_back({i + 1, &links[i], Link::process, one, one, {}});
        connections.push_back({i < 2 ? in : i, 0, i + 1, 0, 1});
    }
    connections.push_back({1, 0, out, 0, 1});
    connections.push_back({9, 0, out, 0, 1});
    Team team(2);
    GraphOptions options;
    options.executor = team.executor();
    MultiBusGraph<float> graph;
    ok(graph.prepare({rate, 16, 1}, one, one, nodes, connections, options), "slow node");
    AudioBuffer<float> audio;
    ok(audio.resize(1, 16), "audio");
    std::array<AudioBlock<const float>, 1> input{audio.block()};
    std::array<AudioBlock<float>, 1> output{audio.block()};
    ok(graph.process(input, output), "slow node");
    require(!links[0].late, "a slow node delays only what depends on it");
}

void executors() {
    // Hosts that call the tasks one after the other, in both orders.
    const GraphExecutor forward{
        nullptr,
        [](void*, GraphExecutor::Task task, void* context, std::size_t count) noexcept {
            for (std::size_t i = 0; i < count; ++i)
                task(context, i);
        },
        4},
        backward{nullptr,
                 [](void*, GraphExecutor::Task task, void* context, std::size_t count) noexcept {
                     while (count)
                         task(context, --count);
                 },
                 3};
    for (const auto& executor : {GraphExecutor{}, forward, backward})
        for (unsigned seed = 0; seed < 5; ++seed) {
            sameAsDirect<float>(seed, executor);
            sameAsDirect<double>(seed + 50, executor);
            sameWithThreads<float>(seed, executor);
        }
    for (std::size_t threads = 1; threads <= 8; ++threads) {
        Team team(threads);
        sameWithThreads<float>(unsigned(100 + threads), team.executor());
        sameWithThreads<double>(unsigned(200 + threads), team.executor());
        failures(team.executor());
    }
    Team team(4);
    sameAsDirect<float>(300, team.executor());
}

// A film session: more nodes, connections and buses than the default limits.
void largeGraphs() {
    constexpr std::size_t tracks = 600;
    std::deque<Unit<float>> units;
    std::vector<DspNode<float>> nodes;
    std::vector<DspConnection> connections;
    std::vector<DspBus> inputs;
    for (std::uint32_t i = 0; i < tracks; ++i) {
        inputs.push_back({i, 1});
        units.emplace_back().prepare(one, one, i % 7, 0.5);
        nodes.push_back(units.back().node(i + 1));
        for (std::uint32_t j = 0; j < 8; ++j)
            connections.push_back({in, (i + j) % std::uint32_t(tracks), i + 1, 0, 0.125});
        connections.push_back({i + 1, 0, out, 0, 0.01});
    }
    MultiBusGraph<float> graph;
    LiveGraph<float> live;
    const ProcessSpec spec{rate, 32, 1};
    require(graph.prepare(spec, inputs, one, nodes, connections) == Status::invalid_spec,
            "default limits");
    Team team(4);
    LiveGraphConfig config;
    config.graph.limits = {2000, 20000, 1000, 1000};
    config.graph.executor = team.executor();
    ok(graph.prepare(spec, inputs, one, nodes, connections, config.graph), "chosen limits");
    ok(live.prepare(spec, config), "chosen limits");
    ok(live.publish(inputs, one, nodes, connections), "large live graph");
    auto tight = config.graph;
    tight.limits.samples = 1000;
    require(graph.prepare(spec, inputs, one, nodes, connections, tight) == Status::invalid_spec &&
                graph.prepared(),
            "a refusal keeps the graph");
    AudioBuffer<float> audio, result;
    ok(audio.resize(tracks, 32), "audio");
    ok(result.resize(1, 32), "audio");
    for (std::size_t ch = 0; ch < tracks; ++ch)
        std::fill_n(audio.block().channel(ch).data(), 32, 1.f);
    std::vector<AudioBlock<const float>> blocks;
    for (std::size_t i = 0; i < tracks; ++i)
        blocks.emplace_back(audio.block().channelData() + i, 1, 32);
    std::array<AudioBlock<float>, 1> output{result.block()};
    ok(graph.process(blocks, output), "large graph");
    require(std::abs(result.block().channel(0)[31] - 3.f) < 1e-3f, "every track is heard");
}

struct Audit {
    LiveGraph<float>* graph;
    Blocks<float>* blocks;
    const DspConnection* connection;
    Status status = Status::ok;
    static void run(void* self) noexcept {
        auto& a = *static_cast<Audit*>(self);
        a.status = a.blocks->process(*a.graph);
        (void)a.graph->setGain(*a.connection, 32);
        (void)a.graph->setBypassed(3, a.blocks->frames % 2 != 0);
    }
};
// The same check on the other threads of the team.
struct AuditedTeam {
    Team team{3};
    std::atomic<bool> failed{false};
    GraphExecutor::Task task = nullptr;
    void* context = nullptr;
    struct Call {
        AuditedTeam* self;
        std::size_t index;
    };
    GraphExecutor executor() noexcept {
        return {this,
                [](void* raw, GraphExecutor::Task work, void* data, std::size_t count) noexcept {
                    auto& self = *static_cast<AuditedTeam*>(raw);
                    self.task = work;
                    self.context = data;
                    const auto inner = self.team.executor();
                    inner.run(
                        inner.context,
                        [](void* again, std::size_t index) noexcept {
                            Call call{static_cast<AuditedTeam*>(again), index};
                            try {
                                runRealtimeAudit(
                                    [](void* c) noexcept {
                                        auto& one_ = *static_cast<Call*>(c);
                                        one_.self->task(one_.self->context, one_.index);
                                    },
                                    &call);
                            } catch (...) {
                                call.self->failed = true;
                            }
                        },
                        raw, count);
                },
                3};
    }
};
void realtime() {
    AuditedTeam audited;
    for (const auto& executor : {GraphExecutor{}, audited.executor()}) {
        Pool<float> pool(77);
        std::vector<std::unique_ptr<Unit<float>>> gone;
        LiveGraph<float> graph;
        LiveGraphConfig config;
        config.graph.executor = executor;
        config.fadeSeconds = 0.003;
        ok(graph.prepare({rate, 64, 1}, config), "realtime");
        Blocks<float> blocks;
        Wiring<float> wiring;
        for (int block = 0; block < 600; ++block) {
            if (block % 20 == 0) {
                wiring = pool.next(gone);
                ok(wiring.publish(graph), "realtime publish");
            }
            blocks.draw(1 + pool.below(64));
            const DspConnection fallback{};
            Audit audit{&graph, &blocks,
                        wiring.connections.empty() ? &fallback : &wiring.connections[0]};
            if (executor.run)
                Audit::run(&audit); // The tasks audit themselves.
            else
                runRealtimeAudit(Audit::run, &audit);
            ok(audit.status, "realtime process");
        }
        runRealtimeAudit([](void* g) noexcept { static_cast<LiveGraph<float>*>(g)->reset(); },
                         &graph);
        require(graph.settledRevision() == graph.publishedRevision(), "reset goes to the end");
    }
    require(!audited.failed, "a task allocated");
}

// A control thread edits as fast as it can while another thread plays.
void twoThreads() {
    LiveGraph<float> graph;
    LiveGraphConfig config;
    config.fadeSeconds = 0.001;
    config.settleSeconds = 0.0005;
    ok(graph.prepare({rate, 64, 1}, config), "two threads");
    std::atomic<bool> stop{false}, failed{false};
    std::atomic<std::uint64_t> played{0};
    Pool<float> pool(4242);
    std::vector<std::unique_ptr<Unit<float>>> gone;
    ok(pool.next(gone).publish(graph), "two threads");
    std::thread audio([&] {
        Blocks<float> blocks;
        while (!stop) {
            blocks.draw(1 + played % 64);
            if (blocks.process(graph) != Status::ok)
                failed = true;
            ++played;
        }
    });
    // What each publication no longer needs is released once that version is settled.
    std::deque<std::pair<std::uint64_t, std::unique_ptr<Unit<float>>>> waiting;
    std::vector<std::unique_ptr<Unit<float>>> released;
    std::string error;
    for (int edit = 0; edit < 1500 && error.empty(); ++edit) {
        if (pool.next(gone).publish(graph) != Status::ok)
            error = "publish during playback";
        for (auto& unit : gone)
            waiting.emplace_back(graph.publishedRevision(), std::move(unit));
        gone.clear();
        while (!waiting.empty() && waiting.front().first <= graph.settledRevision()) {
            waiting.front().second->alive = false;
            released.push_back(std::move(waiting.front().second));
            waiting.pop_front();
        }
        if (edit % 50 == 0)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    for (int i = 0; i < 5000 && graph.settledRevision() != graph.publishedRevision(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    stop = true;
    audio.join();
    require(error.empty(), error);
    require(!failed, "playback during publications");
    require(graph.settledRevision() == graph.publishedRevision(),
            "two threads settle: " + std::to_string(graph.settledRevision()) + " of " +
                std::to_string(graph.publishedRevision()) + " after " +
                std::to_string(played.load()) + " blocks");
    bool dead = false;
    for (const auto& unit : released)
        dead = dead || unit->calledDead;
    require(!dead && !released.empty(), "a released context was called");
}
} // namespace
void liveGraphRegression() {
    continuity<float>();
    continuity<double>();
    smoothEdits<float>();
    smoothEdits<double>();
    gains<float>();
    gains<double>();
    externalBuses<float>();
    externalBuses<double>();
    troubles<float>();
    bypasses<float>();
    bypasses<double>();
    largeGraphs();
    slowNode();
    executors();
    realtime();
    twoThreads();
    std::cout << "PASS live graph edits/buses/gains/1-8 threads\n";
}
