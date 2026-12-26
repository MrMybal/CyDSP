#pragma once
#include "cydsp/core/AudioBuffer.h"
#include "cydsp/math/VectorOps.h"
#include "cydsp/processors/MultiBusGraph.h"
#include <array>
#include <atomic>
#include <compare>
#include <vector>
namespace cydsp::detail {
inline constexpr std::size_t nowhere = std::numeric_limits<std::size_t>::max();
[[nodiscard]] bool validBuses(std::span<const DspBus>, const GraphLimits&,
                              bool allowEmpty = false) noexcept;
[[nodiscard]] bool sameBuses(std::span<const DspBus>, std::span<const DspBus>) noexcept;
template <Sample T> struct GraphDescription {
    std::span<const DspBus> inputs, outputs;
    std::span<const DspNode<T>> nodes;
    std::span<const DspConnection> connections;
};
// Frames of the stages of a change, see LiveGraphConfig.
struct GraphChangeTiming {
    std::size_t fade = 1, close = 1, settle = 0, open = 1;
};
// A gain led in a straight line. Its value depends on the frames left only: cutting a stream into
// other blocks gives the same samples.
struct GainGlide {
    double target = 1, step = 0;
    std::size_t remaining = 0;
    [[nodiscard]] double value() const noexcept {
        return remaining ? target - step * static_cast<double>(remaining) : target;
    }
    void lead(double next, std::size_t frames) noexcept {
        // Repeating a request must not restart its ramp.
        if (frames && next == target && frames >= remaining)
            return;
        const double from = value();
        target = next;
        remaining = from == next ? 0 : frames;
        step = remaining ? (next - from) / static_cast<double>(remaining) : 0;
    }
};
// The last frames of a signal, channel after channel.
template <Sample T> struct DelayRing {
    std::vector<T> samples;
    std::size_t capacity = 0, head = 0;
    void prepare(std::size_t channels, std::size_t frames) {
        samples.assign(channels * frames, T{});
        capacity = frames;
        head = 0;
    }
    void swap(DelayRing& other) noexcept {
        samples.swap(other.samples);
        std::swap(capacity, other.capacity);
        std::swap(head, other.head);
    }
    void clear() noexcept;
    // One channel of a block as it was `delay` frames before, at most capacity. The block is not
    // stored yet. A null source is silence.
    void fetch(std::size_t channel, const T* source, std::size_t delay,
               std::span<T> output) const noexcept;
    // Stores one channel of a block; advance follows, once for all channels.
    void store(std::size_t channel, const T* source, std::size_t frames) noexcept;
    void advance(std::size_t frames) noexcept {
        if (capacity)
            head = (head + frames) % capacity;
    }
};
// A delay whose length may differ from that of the version before. Until the change is over, the
// signal is also read as before: in `held`, or in `ring` when it was large enough to go on.
template <Sample T> struct AlignedDelay {
    // frames is the size of the ring, 0 without delay. They never change after build.
    std::size_t delay = 0, frames = 0;
    // Audio.
    DelayRing<T> ring, held;
    std::size_t heldDelay = 0;
    [[nodiscard]] bool reuses(const AlignedDelay& before) const noexcept {
        return delay && before.frames >= delay;
    }
    void takeOver(AlignedDelay& before) noexcept {
        heldDelay = before.delay;
        (reuses(before) ? ring : held).swap(before.ring);
    }
    void fetchHeld(std::size_t channel, const T* source, std::span<T> output) const noexcept {
        (held.capacity ? held : ring).fetch(channel, source, heldDelay, output);
    }
};
// One prepared version of a graph. MultiBusGraph plays a single one. LiveGraph builds each version
// upon the one before: it then also holds the old connections, and the old nodes still heard
// through them, until the change is over.
//
// Threads: build reads of the version before only what never changes after its own build. What the
// audio thread changes is marked "audio" below.
template <Sample T> struct GraphPlan {
    enum class Phase : std::uint8_t {
        kept,     // in both versions, or a graph that never changes
        opening,  // into a new node: it receives this before it is heard itself
        entering, // new, into a node or an output that was there
        leaving,  // of the version before, into what goes on or an output that goes
        outgoing  // of the version before, into a node that goes
    };
    struct Wire {
        // An external bus has no node: source or destination is then nowhere.
        std::size_t source = 0, sourceBus = 0, destination = 0, destinationBus = 0, channels = 0;
        std::uint64_t arrival = 0; // Frames after which a new wire has its signal.
        Phase phase = Phase::kept;
        std::size_t was = nowhere; // Its place in the version before.
        AlignedDelay<T> line;
        // Audio.
        GainGlide gain, heldGain;
        std::uint64_t gainRevision = 0; // Last publication when setGain was called.
        // A kept wire goes from its held delay and gain to the new ones; a closing one goes out.
        bool crossing = false, closing = false;
        [[nodiscard]] bool goes() const noexcept {
            return phase == Phase::leaving || phase == Phase::outgoing;
        }
    };
    struct Node {
        std::uint32_t id = 0;
        void* context = nullptr;
        typename DspNode<T>::Process process = nullptr;
        void (*reset)(void*) noexcept = nullptr;
        DspTiming timing;
        std::vector<DspBus> ins, outs;
        std::size_t arrival = 0, tail = 0;
        std::size_t was = nowhere;
        bool described = false; // The bypass of the description.
        // The first input, held as long as the node holds its own signal, for a bypass.
        std::size_t dryChannels = 0;
        AlignedDelay<T> dry;
        // Audio.
        std::vector<AudioBuffer<T>> input, output;
        std::vector<AudioBlock<const T>> inViews;
        std::vector<AudioBlock<T>> outViews;
        double bypass = 0, target = 0, step = 0;
        std::size_t fade = 0;
        std::uint64_t bypassRevision = 0;
        bool crossing = false;
        void lead(bool bypassed, std::size_t frames) noexcept;
    };

    // A version upon `before`, or alone. Only a graph with a change timing can have a next
    // version. The object must be new; after a refusal it is good for nothing. May throw.
    [[nodiscard]] Status build(const ProcessSpec&, const GraphDescription<T>&, const GraphOptions&,
                               const GraphChangeTiming* = nullptr,
                               const GraphPlan* before = nullptr);
    // Audio thread. The first activeInputs buses of external are filled before run; the first
    // playedOutputs buses of results are read after it.
    [[nodiscard]] Status run(std::size_t frames) noexcept;
    [[nodiscard]] std::size_t activeInputs() const noexcept {
        return mode == Mode::changing ? externalBuses.size() : ins.size();
    }
    // Takes the state of what goes on, then plays the change. The version before is not needed
    // afterwards.
    void takeOver(GraphPlan& before) noexcept;
    // Fades out what `next` does not have, before it can start.
    void close(const GraphPlan& next) noexcept;
    [[nodiscard]] bool closed() const noexcept {
        return mode == Mode::closing && at >= timings.close;
    }
    [[nodiscard]] bool settled() const noexcept {
        return mode == Mode::settled;
    }
    // Ends a change at once, then clears the delays and resets the nodes.
    void clear() noexcept;
    [[nodiscard]] Status setGain(const DspConnection&, std::size_t frames,
                                 std::uint64_t published) noexcept;
    [[nodiscard]] Status setBypassed(std::uint32_t id, bool, std::size_t frames,
                                     std::uint64_t published) noexcept;

    ProcessSpec spec;
    std::vector<DspBus> ins, outs; // Of this version.
    DspTiming timing;
    // External buses: those of this version, then the old ones still wired.
    std::vector<DspBus> externalBuses, resultBuses;
    std::vector<AudioBuffer<T>> external, results;
    std::size_t playedOutputs = 0; // Audio.
    VectorOps ops;
    std::uint64_t revision = 0;
    bool afterClosing = false; // The version before has to close first.

  private:
    enum class Mode : std::uint8_t { settled, changing, closing };
    // The frames of a block during which a fade moves.
    struct Slope {
        std::size_t begin = 0, end = 0;
    };
    // What a signal is heard with: nothing, then weights, then everything; or the reverse.
    struct Envelope {
        Slope slope;
        const T* weights = nullptr;
        bool falling = false;
    };
    // Working memory of one thread.
    struct Scratch {
        std::vector<T> now, held, dry, gains, heldGains, weights, product;
        std::vector<double> bypass;
    };
    struct Key {
        std::uint32_t sourceNode, sourceBus, destinationNode, destinationBus;
        [[nodiscard]] auto operator<=>(const Key&) const = default;
    };
    struct Named {
        std::uint32_t id = 0;
        std::size_t node = 0;
    };
    struct Ends {
        Key key{};
        std::size_t wire = 0;
    };
    // Tasks: the nodes, then the external outputs. A task sums what enters it, so each wire
    // belongs to one task and the order of a sum never depends on threads.
    struct Schedule {
        // order is that of a single thread, and rank the place of each task in it. depth is the
        // length of the longest chain.
        std::vector<std::uint32_t> order, rank, waits, firstFollower, followers;
        std::size_t depth = 0;
    };
    // One block shared between threads. The gaps keep the busy counters on lines of their own:
    // hundreds of tracks can count down the same effect at the same time.
    struct Counter {
        std::atomic<std::uint32_t> left{0};
        std::array<std::byte, 60> gap{};
    };
    struct Team {
        // How many inputs each task still waits for; the tasks that can start, plus one. Both are
        // back to their first values at the end of a block.
        std::vector<Counter> waits;
        std::vector<std::atomic<std::uint32_t>> ready;
        const Schedule* schedule = nullptr;
        std::size_t frames = 0;
        std::array<std::byte, 64> gapBefore{};
        std::atomic<std::uint32_t> taken{0};
        std::array<std::byte, 64> gapBetween{};
        std::atomic<std::uint32_t> pushed{0};
        std::array<std::byte, 64> gapAfter{};
        std::atomic<std::uint32_t> done{0};
        // Rank and status of the first failure in the order of a single thread.
        std::atomic<std::uint32_t> failure{0};
        explicit Team(std::size_t tasks) : waits(tasks), ready(tasks + 1) {}
    };
    // The tasks that each node feeds, in the order of the wires.
    struct Followers {
        std::vector<std::uint32_t> first, list;
    };
    [[nodiscard]] std::size_t findNode(std::uint32_t id) const noexcept;
    [[nodiscard]] std::span<const Ends> findWires(const Key&) const noexcept;
    [[nodiscard]] Status addNodes(std::span<const DspNode<T>>, const GraphLimits&);
    [[nodiscard]] Status addWires(std::span<const DspConnection>);
    [[nodiscard]] Status align(std::span<const std::uint32_t> order);
    void follow(const GraphPlan& before);
    void addOld(const GraphPlan& before);
    void stage(const GraphPlan& before, std::span<const std::uint32_t> order);
    [[nodiscard]] Status allocate(const GraphPlan* before, const GraphLimits&);
    [[nodiscard]] Followers followersOf(bool withOld) const;
    // Every node of this version, or also the old ones; fewer of them when there is a loop.
    [[nodiscard]] std::vector<std::uint32_t> sorted(bool withOld) const;
    void schedule(Schedule&, std::vector<std::uint32_t> order, bool withOld) const;
    [[nodiscard]] std::size_t taskOf(const Wire& w) const noexcept {
        return w.destination == nowhere ? nodes.size() + w.destinationBus : w.destination;
    }

    [[nodiscard]] Slope draw(std::uint64_t start, std::size_t duration, std::size_t frames,
                             std::span<T> rising, std::span<T> falling) const noexcept;
    [[nodiscard]] static const T* advance(GainGlide&, std::size_t frames,
                                          std::vector<T>& gains) noexcept;
    void add(const T* signal, T* destination, std::size_t begin, std::size_t end, const T* weights,
             const GainGlide&, const T* gains, Scratch&) const noexcept;
    void add(const T* signal, std::span<T> destination, const Envelope&, const GainGlide&,
             const T* gains, Scratch&) const noexcept;
    void pass(Wire&, std::size_t frames, Scratch&) noexcept;
    void passChanging(Wire&, AudioBlock<const T> source, AudioBlock<T> destination,
                      Scratch&) noexcept;
    void applyBypass(Node&, std::size_t frames, Scratch&) noexcept;
    [[nodiscard]] Status runTask(std::size_t task, std::size_t frames, Scratch&) noexcept;
    [[nodiscard]] Status runTogether(const Schedule&, std::size_t frames,
                                     std::size_t workers) noexcept;
    void work(Scratch&) noexcept;

    std::vector<Node> nodes; // Those of this version, then the old ones still heard.
    std::size_t ownNodes = 0;
    std::vector<Wire> wires; // Grouped by task, in connection order, the old ones last.
    std::vector<std::size_t> firstWire;
    std::vector<Named> byId;
    std::vector<Ends> byEnds;
    std::vector<std::size_t> closingWires; // Places in the version before.
    Schedule alone, during;
    GraphChangeTiming timings;
    std::uint64_t hold = 0, length = 0; // Frames of a change before its crossfade, and in all.
    // Audio.
    Mode mode = Mode::settled;
    std::uint64_t at = 0, end = 0; // Frames since the change or the closing began.
    Slope fade;
    std::vector<T> rising, falling;
    std::vector<Scratch> scratch;
    GraphExecutor executor;
    std::unique_ptr<Team> team;
};
extern template struct GraphPlan<float>;
extern template struct GraphPlan<double>;
} // namespace cydsp::detail
