#include "detail/GraphPlan.h"
#include "detail/Crossfade.h"
#include <algorithm>
#include <functional>
#include <thread>
#if defined(_M_X64) || defined(_M_IX86) || defined(__SSE2__)
#include <emmintrin.h>
#endif
namespace cydsp::detail {
namespace {
constexpr auto endless = std::numeric_limits<std::size_t>::max();
constexpr std::size_t maxLatency = std::size_t{1} << 20, maxFrames = std::size_t{1} << 30;
constexpr std::uint32_t noFailure = 0xffffffffu;
std::size_t busIndex(std::span<const DspBus> buses, std::uint32_t id) noexcept {
    std::size_t i = 0;
    while (i < buses.size() && buses[i].id != id)
        ++i;
    return i;
}
std::size_t busIndex(std::span<const DspBus> buses, const DspBus& bus) noexcept {
    std::size_t i = 0;
    while (i < buses.size() && (buses[i].id != bus.id || buses[i].channels != bus.channels))
        ++i;
    return i;
}
std::uint64_t channelsOf(std::span<const DspBus> buses) noexcept {
    std::uint64_t channels = 0;
    for (const auto& bus : buses)
        channels += bus.channels;
    return channels;
}
bool validGain(double gain) noexcept {
    return isFinite(gain) && std::abs(gain) <= 64;
}
template <Sample T>
Status resize(std::vector<AudioBuffer<T>>& buffers, std::span<const DspBus> buses,
              std::size_t frames) {
    buffers.resize(buses.size());
    for (std::size_t i = 0; i < buses.size(); ++i)
        if (const auto status = buffers[i].resize(buses[i].channels, frames); status != Status::ok)
            return status;
    return Status::ok;
}
template <Sample T>
void silence(const VectorOps& ops, std::span<AudioBuffer<T>> buffers, std::size_t frames) noexcept {
    for (auto& buffer : buffers)
        for (std::size_t ch = 0; ch < buffer.block().channels(); ++ch)
            ops.fill(buffer.block(frames).channel(ch), T{});
}
// Waits for another thread: first a few instructions, then the rest of a time slice, for a host
// that has more threads than free cores.
void relax(unsigned& turns) noexcept {
    if (++turns > 256) {
        std::this_thread::yield();
        return;
    }
#if defined(_M_X64) || defined(_M_IX86) || defined(__SSE2__)
    _mm_pause();
#elif defined(__aarch64__) && defined(__GNUC__)
    __asm__ __volatile__("yield");
#endif
}
} // namespace

bool validBuses(std::span<const DspBus> buses, const GraphLimits& limits,
                bool allowEmpty) noexcept {
    if ((buses.empty() && !allowEmpty) || buses.size() > limits.buses)
        return false;
    for (std::size_t i = 0; i < buses.size(); ++i)
        if (!buses[i].channels || buses[i].channels > 64 ||
            busIndex(buses.first(i), buses[i].id) != i)
            return false;
    return channelsOf(buses) <= limits.channels;
}
bool sameBuses(std::span<const DspBus> a, std::span<const DspBus> b) noexcept {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const auto& x, const auto& y) {
        return x.id == y.id && x.channels == y.channels;
    });
}

template <Sample T> void DelayRing<T>::clear() noexcept {
    std::fill(samples.begin(), samples.end(), T{});
    head = 0;
}
template <Sample T>
void DelayRing<T>::fetch(std::size_t channel, const T* source, std::size_t delay,
                         std::span<T> output) const noexcept {
    const auto stored = std::min(delay, output.size()), frames = output.size() - stored;
    if (stored) {
        const auto* line = samples.data() + channel * capacity;
        const auto read = head >= delay ? head - delay : head + capacity - delay;
        const auto count = std::min(stored, capacity - read);
        std::copy_n(line + read, count, output.data());
        std::copy_n(line, stored - count, output.data() + count);
    }
    if (source)
        std::copy_n(source, frames, output.data() + stored);
    else
        std::fill_n(output.data() + stored, frames, T{});
}
template <Sample T>
void DelayRing<T>::store(std::size_t channel, const T* source, std::size_t frames) noexcept {
    if (!capacity)
        return;
    auto* line = samples.data() + channel * capacity;
    const auto skipped = frames > capacity ? frames - capacity : 0;
    auto write = (head + skipped) % capacity;
    for (auto i = skipped; i < frames; write = 0) {
        const auto count = std::min(frames - i, capacity - write);
        std::copy_n(source + i, count, line + write);
        i += count;
    }
}

template <Sample T> void GraphPlan<T>::Node::lead(bool bypassed, std::size_t frames) noexcept {
    const double next = bypassed ? 1 : 0;
    // Repeating the current request must not restart its fade: a host may send it on every
    // block. Only a shorter transition replaces a running one.
    if (frames && target == next && frames >= fade)
        return;
    target = next;
    fade = frames;
    if (!frames)
        bypass = target;
    else
        step = (target - bypass) / double(frames);
}

// ---- Preparation ----

template <Sample T> std::size_t GraphPlan<T>::findNode(std::uint32_t id) const noexcept {
    const auto found = std::lower_bound(byId.begin(), byId.end(), id,
                                        [](const Named& a, std::uint32_t b) { return a.id < b; });
    return found == byId.end() || found->id != id ? nowhere : found->node;
}
template <Sample T>
auto GraphPlan<T>::findWires(const Key& key) const noexcept -> std::span<const Ends> {
    const auto first = std::lower_bound(byEnds.begin(), byEnds.end(), key,
                                        [](const Ends& a, const Key& b) { return a.key < b; });
    auto last = first;
    while (last != byEnds.end() && last->key == key)
        ++last;
    return {first, last};
}
template <Sample T>
Status GraphPlan<T>::addNodes(std::span<const DspNode<T>> definitions, const GraphLimits& limits) {
    ownNodes = definitions.size();
    nodes.resize(ownNodes);
    for (std::size_t i = 0; i < ownNodes; ++i) {
        const auto& d = definitions[i];
        if (d.id == graphInputNode || d.id == graphOutputNode || !d.process ||
            !validBuses(d.inputs, limits, true) || !validBuses(d.outputs, limits) ||
            d.timing.latencyFrames > maxLatency ||
            (d.timing.tailFrames > maxFrames && d.timing.tailFrames != endless))
            return Status::invalid_argument;
        auto& n = nodes[i];
        n.id = d.id;
        n.context = d.context;
        n.process = d.process;
        n.reset = d.reset;
        n.timing = d.timing;
        n.ins.assign(d.inputs.begin(), d.inputs.end());
        n.outs.assign(d.outputs.begin(), d.outputs.end());
        n.described = d.bypassed;
        n.bypass = n.target = d.bypassed ? 1 : 0;
        for (const auto& bus : n.outs)
            n.dryChannels = std::max(n.dryChannels, bus.channels);
        n.dryChannels = n.ins.empty() ? 0 : std::min(n.dryChannels, n.ins[0].channels);
        n.dry.delay = n.dryChannels ? n.timing.latencyFrames : 0;
        byId.push_back({n.id, i});
    }
    std::sort(byId.begin(), byId.end(), [](const Named& a, const Named& b) { return a.id < b.id; });
    const auto twice = std::adjacent_find(
        byId.begin(), byId.end(), [](const Named& a, const Named& b) { return a.id == b.id; });
    return twice == byId.end() ? Status::ok : Status::invalid_argument;
}
template <Sample T> Status GraphPlan<T>::addWires(std::span<const DspConnection> connections) {
    wires.reserve(connections.size());
    for (const auto& c : connections) {
        if (!validGain(c.gain) || c.sourceNode == graphOutputNode ||
            c.destinationNode == graphInputNode)
            return Status::invalid_argument;
        const bool fromInput = c.sourceNode == graphInputNode,
                   toOutput = c.destinationNode == graphOutputNode;
        Wire w;
        w.source = fromInput ? nowhere : findNode(c.sourceNode);
        w.destination = toOutput ? nowhere : findNode(c.destinationNode);
        if ((!fromInput && w.source == nowhere) || (!toOutput && w.destination == nowhere))
            return Status::invalid_argument;
        const auto& from = fromInput ? ins : nodes[w.source].outs;
        const auto& to = toOutput ? outs : nodes[w.destination].ins;
        w.sourceBus = busIndex(from, c.sourceBus);
        w.destinationBus = busIndex(to, c.destinationBus);
        if (w.sourceBus == from.size() || w.destinationBus == to.size() ||
            from[w.sourceBus].channels != to[w.destinationBus].channels)
            return Status::channel_mismatch;
        w.channels = from[w.sourceBus].channels;
        w.gain.target = c.gain;
        wires.push_back(std::move(w));
    }
    return Status::ok;
}
template <Sample T> auto GraphPlan<T>::followersOf(bool withOld) const -> Followers {
    Followers result;
    result.first.resize(nodes.size() + 1);
    const auto counts = [withOld](const Wire& w) {
        return w.source != nowhere && (withOld || !w.goes());
    };
    for (const auto& w : wires)
        if (counts(w))
            ++result.first[w.source + 1];
    for (std::size_t i = 1; i < result.first.size(); ++i)
        result.first[i] += result.first[i - 1];
    result.list.resize(result.first.back());
    auto next = result.first;
    for (const auto& w : wires)
        if (counts(w))
            result.list[next[w.source]++] = static_cast<std::uint32_t>(taskOf(w));
    return result;
}
template <Sample T> std::vector<std::uint32_t> GraphPlan<T>::sorted(bool withOld) const {
    const auto count = withOld ? nodes.size() : ownNodes;
    const auto next = followersOf(withOld);
    std::vector<std::uint32_t> incoming(nodes.size()), order;
    for (const auto task : next.list)
        if (task < nodes.size())
            ++incoming[task];
    order.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i)
        if (!incoming[i])
            order.push_back(i);
    for (std::size_t i = 0; i < order.size(); ++i)
        for (auto f = next.first[order[i]]; f < next.first[order[i] + 1]; ++f)
            if (const auto task = next.list[f]; task < nodes.size() && !--incoming[task])
                order.push_back(task);
    return order;
}
template <Sample T> Status GraphPlan<T>::align(std::span<const std::uint32_t> order) {
    const auto next = followersOf(false);
    for (const auto index : order) {
        // Until its turn, a node holds the arrival and the tail of its latest input.
        auto& n = nodes[index];
        const bool infinite = n.tail == endless || n.timing.tailFrames == endless;
        if (n.arrival > maxLatency - n.timing.latencyFrames ||
            (!infinite && n.tail > maxFrames - n.timing.tailFrames))
            return Status::invalid_spec;
        n.arrival += n.timing.latencyFrames;
        n.tail = infinite ? endless : n.tail + n.timing.tailFrames;
        for (auto f = next.first[index]; f < next.first[index + 1]; ++f) {
            const auto task = next.list[f];
            auto& arrival = task < nodes.size() ? nodes[task].arrival : timing.latencyFrames;
            auto& tail = task < nodes.size() ? nodes[task].tail : timing.tailFrames;
            arrival = std::max(arrival, n.arrival);
            tail = std::max(tail, n.tail);
        }
    }
    for (auto& w : wires) {
        const auto leaves = w.source == nowhere ? 0 : nodes[w.source].arrival;
        const auto expected =
            w.destination == nowhere
                ? timing.latencyFrames
                : nodes[w.destination].arrival - nodes[w.destination].timing.latencyFrames;
        w.line.delay = expected - leaves;
    }
    if (timing.tailFrames != endless)
        timing.tailFrames += timing.latencyFrames;
    return Status::ok;
}
// Finds what goes on. Without context, a node is its callback.
template <Sample T> void GraphPlan<T>::follow(const GraphPlan& before) {
    for (auto& n : nodes) {
        const auto place = before.findNode(n.id);
        if (place == nowhere)
            continue;
        const auto& old = before.nodes[place];
        if (old.context == n.context && (n.context || old.process == n.process) &&
            sameBuses(old.ins, n.ins) && sameBuses(old.outs, n.outs))
            n.was = place;
    }
    for (auto& w : wires) {
        const bool fromInput = w.source == nowhere, toOutput = w.destination == nowhere;
        const auto& from = fromInput ? ins[w.sourceBus] : nodes[w.source].outs[w.sourceBus];
        const auto& to =
            toOutput ? outs[w.destinationBus] : nodes[w.destination].ins[w.destinationBus];
        const bool sourceStays = fromInput ? busIndex(before.ins, from) != before.ins.size()
                                           : nodes[w.source].was != nowhere,
                   destinationStays = toOutput ? busIndex(before.outs, to) != before.outs.size()
                                               : nodes[w.destination].was != nowhere;
        const auto old =
            before.findWires({fromInput ? graphInputNode : nodes[w.source].id, from.id,
                              toOutput ? graphOutputNode : nodes[w.destination].id, to.id});
        if (sourceStays && destinationStays && !old.empty())
            w.was = old[0].wire;
        else
            w.phase = toOutput || destinationStays ? Phase::entering : Phase::opening;
    }
}
// Adds what fades out. When this cannot run with the new version, the one before closes first.
template <Sample T> void GraphPlan<T>::addOld(const GraphPlan& before) {
    std::vector<std::size_t> place(before.nodes.size(), nowhere);
    for (std::size_t i = 0; i < ownNodes; ++i)
        if (nodes[i].was != nowhere)
            place[nodes[i].was] = i;
    std::vector<bool> stays(before.wires.size());
    for (const auto& w : wires)
        if (w.was != nowhere)
            stays[w.was] = true;
    const auto ownWires = wires.size();
    std::vector<void*> busy;
    const auto nodeOf = [&](std::size_t old) {
        if (place[old] == nowhere) {
            const auto& from = before.nodes[old];
            place[old] = nodes.size();
            Node n;
            n.id = from.id;
            n.context = from.context;
            n.process = from.process;
            n.timing = from.timing;
            n.ins = from.ins;
            n.outs = from.outs;
            n.dryChannels = from.dryChannels;
            n.dry.delay = from.dry.delay;
            n.was = old;
            nodes.push_back(std::move(n));
            if (from.context)
                busy.push_back(from.context);
        }
        return place[old];
    };
    const auto busOf = [](std::vector<DspBus>& buses, const DspBus& bus) {
        const auto index = busIndex(buses, bus);
        if (index == buses.size())
            buses.push_back(bus);
        return index;
    };
    for (std::size_t i = 0; i < before.wires.size(); ++i) {
        const auto& from = before.wires[i];
        if (stays[i] || from.goes())
            continue;
        closingWires.push_back(i);
        Wire w;
        const bool fromInput = from.source == nowhere, toOutput = from.destination == nowhere;
        w.source = fromInput ? nowhere : nodeOf(from.source);
        w.sourceBus = fromInput ? busOf(externalBuses, before.ins[from.sourceBus]) : from.sourceBus;
        w.destination = toOutput ? nowhere : nodeOf(from.destination);
        w.destinationBus =
            toOutput ? busOf(resultBuses, before.outs[from.destinationBus]) : from.destinationBus;
        w.channels = from.channels;
        w.phase = toOutput || w.destination < ownNodes ? Phase::leaving : Phase::outgoing;
        w.was = i;
        w.line.delay = from.line.delay;
        wires.push_back(std::move(w));
    }
    // A context is processed once per block: it cannot serve an old and a new node together.
    std::sort(busy.begin(), busy.end(), std::less<>{});
    afterClosing = std::any_of(nodes.begin(), nodes.begin() + static_cast<std::ptrdiff_t>(ownNodes),
                               [&](const Node& n) {
                                   return n.was == nowhere && n.context &&
                                          std::binary_search(busy.begin(), busy.end(), n.context,
                                                             std::less<>{});
                               }) ||
                   sorted(true).size() != nodes.size();
    if (afterClosing) {
        wires.erase(wires.begin() + static_cast<std::ptrdiff_t>(ownWires), wires.end());
        nodes.erase(nodes.begin() + static_cast<std::ptrdiff_t>(ownNodes), nodes.end());
        externalBuses = ins;
        resultBuses = outs;
    }
}
// When each new wire has its signal, and when nothing is missing for the crossfade.
template <Sample T>
void GraphPlan<T>::stage(const GraphPlan& before, std::span<const std::uint32_t> order) {
    std::vector<std::uint64_t> ready(nodes.size());
    bool fresh = false, heard = false;
    std::uint64_t opened = 0;
    const auto arrive = [&](std::size_t task) {
        std::uint64_t latest = 0;
        for (auto r = firstWire[task]; r < firstWire[task + 1]; ++r) {
            auto& w = wires[r];
            if (w.phase == Phase::leaving)
                heard = true;
            if (w.goes())
                continue;
            w.arrival = (w.source == nowhere ? 0 : ready[w.source]) + w.line.delay;
            latest = std::max(latest, w.arrival);
            if (w.phase == Phase::opening)
                opened = std::max(opened, w.arrival + timings.open);
            if (w.phase == Phase::entering) {
                heard = true;
                hold = std::max(hold, w.arrival);
                fresh = fresh || (w.source != nowhere && nodes[w.source].was == nowhere);
            }
        }
        return latest;
    };
    const auto lengthen = [&](const AlignedDelay<T>& line, const AlignedDelay<T>& old) {
        if (line.delay == old.delay)
            return;
        heard = true;
        if (!line.reuses(old))
            hold = std::max(hold, std::uint64_t{line.delay});
    };
    for (const auto index : order) {
        const auto latest = arrive(index);
        if (nodes[index].was == nowhere)
            ready[index] = latest + nodes[index].timing.latencyFrames;
        else
            lengthen(nodes[index].dry, before.nodes[nodes[index].was].dry);
    }
    for (std::size_t b = 0; b < resultBuses.size(); ++b)
        (void)arrive(nodes.size() + b);
    for (const auto& w : wires)
        if (w.was != nowhere && !w.goes())
            lengthen(w.line, before.wires[w.was].line);
    if (fresh)
        hold += timings.settle;
    length = std::max(opened, heard ? hold + timings.fade : 0);
}
template <Sample T>
Status GraphPlan<T>::allocate(const GraphPlan* before, const GraphLimits& limits) {
    const auto frames = spec.maxBlockFrames;
    std::uint64_t samples = (channelsOf(ins) + channelsOf(outs)) * frames;
    for (std::size_t i = 0; i < ownNodes; ++i)
        samples += (channelsOf(nodes[i].ins) + channelsOf(nodes[i].outs)) * frames +
                   std::uint64_t{nodes[i].dryChannels} * nodes[i].dry.delay;
    for (const auto& w : wires)
        if (!w.goes())
            samples += std::uint64_t{w.channels} * w.line.delay;
    if (samples > limits.samples)
        return Status::invalid_spec;
    const auto reserve = [](AlignedDelay<T>& line, std::size_t channels,
                            const AlignedDelay<T>* old) {
        if (old && line.reuses(*old)) {
            line.frames = old->frames;
            return;
        }
        line.frames = line.delay;
        if (line.delay)
            line.ring.prepare(channels, line.delay);
    };
    auto status = resize(external, std::span<const DspBus>(externalBuses), frames);
    if (status == Status::ok)
        status = resize(results, std::span<const DspBus>(resultBuses), frames);
    if (status != Status::ok)
        return status;
    for (auto& n : nodes) {
        status = resize(n.input, std::span<const DspBus>(n.ins), frames);
        if (status == Status::ok)
            status = resize(n.output, std::span<const DspBus>(n.outs), frames);
        if (status != Status::ok)
            return status;
        n.inViews.resize(n.ins.size());
        n.outViews.resize(n.outs.size());
        reserve(n.dry, n.dryChannels, n.was == nowhere ? nullptr : &before->nodes[n.was].dry);
    }
    for (auto& w : wires)
        reserve(w.line, w.channels, w.was == nowhere ? nullptr : &before->wires[w.was].line);
    rising.resize(frames);
    falling.resize(frames);
    const auto tasks = nodes.size() + resultBuses.size();
    const bool together = executor.run && executor.workers > 1 && tasks > 1;
    scratch.resize(together ? std::min(executor.workers, tasks) : 1);
    for (auto& s : scratch) {
        for (auto* samplesOf :
             {&s.now, &s.held, &s.dry, &s.gains, &s.heldGains, &s.weights, &s.product})
            samplesOf->resize(frames);
        s.bypass.resize(frames);
    }
    if (together)
        team = std::make_unique<Team>(tasks);
    return Status::ok;
}
template <Sample T>
void GraphPlan<T>::schedule(Schedule& s, std::vector<std::uint32_t> order, bool withOld) const {
    const auto tasks = nodes.size() + resultBuses.size();
    for (std::size_t b = 0; b < (withOld ? resultBuses.size() : outs.size()); ++b)
        order.push_back(static_cast<std::uint32_t>(nodes.size() + b));
    s.order = std::move(order);
    auto next = followersOf(withOld);
    s.firstFollower = std::move(next.first);
    s.followers = std::move(next.list);
    s.waits.assign(tasks, 0);
    for (const auto task : s.followers)
        ++s.waits[task];
    s.rank.assign(tasks, 0);
    std::vector<std::size_t> depths(tasks, 1);
    s.depth = 0;
    for (std::uint32_t i = 0; i < s.order.size(); ++i) {
        const auto task = s.order[i];
        s.rank[task] = i;
        s.depth = std::max(s.depth, depths[task]);
        if (task < nodes.size())
            for (auto f = s.firstFollower[task]; f < s.firstFollower[task + 1]; ++f)
                depths[s.followers[f]] = std::max(depths[s.followers[f]], depths[task] + 1);
    }
}
template <Sample T>
Status GraphPlan<T>::build(const ProcessSpec& format, const GraphDescription<T>& description,
                           const GraphOptions& options, const GraphChangeTiming* change,
                           const GraphPlan* before) {
    const auto& limits = options.limits;
    // The rank of a task and a status share 32 bits.
    if (!validBuses(description.inputs, limits, true) || !validBuses(description.outputs, limits) ||
        description.nodes.size() > limits.nodes ||
        description.connections.size() > limits.connections ||
        description.nodes.size() > (1u << 22) || description.connections.size() > (1u << 30) ||
        description.outputs.size() > (1u << 22))
        return Status::invalid_spec;
    spec = format;
    executor = options.executor;
    if (change)
        timings = *change;
    ins.assign(description.inputs.begin(), description.inputs.end());
    outs.assign(description.outputs.begin(), description.outputs.end());
    externalBuses = ins;
    resultBuses = outs;
    auto status = VectorOps::create(options.backend, ops);
    if (status == Status::ok)
        status = addNodes(description.nodes, limits);
    if (status == Status::ok)
        status = addWires(description.connections);
    if (status != Status::ok)
        return status;
    const auto order = sorted(false);
    if (order.size() != ownNodes)
        return Status::invalid_argument;
    status = align(order);
    if (status != Status::ok)
        return status;
    if (before) {
        follow(*before);
        addOld(*before);
    }
    auto withOld = sorted(true);
    // Stable: the connections of one destination keep their summation order.
    std::stable_sort(wires.begin(), wires.end(),
                     [this](const Wire& a, const Wire& b) { return taskOf(a) < taskOf(b); });
    firstWire.assign(nodes.size() + resultBuses.size() + 1, 0);
    for (const auto& w : wires)
        ++firstWire[taskOf(w) + 1];
    for (std::size_t i = 1; i < firstWire.size(); ++i)
        firstWire[i] += firstWire[i - 1];
    for (std::size_t i = 0; i < wires.size(); ++i) {
        const auto& w = wires[i];
        if (!w.goes())
            byEnds.push_back(
                {{w.source == nowhere ? graphInputNode : nodes[w.source].id,
                  w.source == nowhere ? ins[w.sourceBus].id : nodes[w.source].outs[w.sourceBus].id,
                  w.destination == nowhere ? graphOutputNode : nodes[w.destination].id,
                  w.destination == nowhere ? outs[w.destinationBus].id
                                           : nodes[w.destination].ins[w.destinationBus].id},
                 i});
    }
    std::sort(byEnds.begin(), byEnds.end(),
              [](const Ends& a, const Ends& b) { return a.key < b.key; });
    // Two versions could not tell twin connections apart.
    if (change && std::adjacent_find(byEnds.begin(), byEnds.end(),
                                     [](const Ends& a, const Ends& b) { return a.key == b.key; }) !=
                      byEnds.end())
        return Status::invalid_argument;
    if (before)
        stage(*before, order);
    schedule(alone, order, false);
    if (before)
        schedule(during, std::move(withOld), true);
    return allocate(before, limits);
}

// ---- Audio thread ----

template <Sample T> void GraphPlan<T>::takeOver(GraphPlan& before) noexcept {
    at = 0;
    end = length;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        auto& n = nodes[i];
        if (n.was == nowhere)
            continue;
        auto& old = before.nodes[n.was];
        n.dry.takeOver(old.dry);
        n.crossing = n.dry.delay != n.dry.heldDelay;
        n.bypass = old.bypass;
        n.target = old.target;
        n.step = old.step;
        n.fade = old.fade;
        n.bypassRevision = old.bypassRevision;
        if (i < ownNodes && n.bypassRevision < revision)
            n.lead(n.described, timings.fade);
    }
    for (auto& w : wires) {
        if (w.was == nowhere)
            continue;
        auto& old = before.wires[w.was];
        w.line.takeOver(old.line);
        w.heldGain = old.gain;
        w.gainRevision = old.gainRevision;
        const bool described =
            !w.goes() && old.gainRevision < revision && old.gain.target != w.gain.target;
        if (!described)
            w.gain = old.gain;
        w.crossing = described || w.line.delay != w.line.heldDelay;
        if (w.crossing)
            end = std::max(end, hold + timings.fade);
    }
    mode = end ? Mode::changing : Mode::settled;
}
template <Sample T> void GraphPlan<T>::close(const GraphPlan& next) noexcept {
    for (const auto wire : next.closingWires)
        wires[wire].closing = true;
    at = 0;
    mode = Mode::closing;
}
template <Sample T> void GraphPlan<T>::clear() noexcept {
    mode = Mode::settled;
    for (auto& w : wires) {
        w.line.ring.clear();
        w.gain.remaining = 0;
    }
    for (std::size_t i = 0; i < ownNodes; ++i) {
        auto& n = nodes[i];
        n.dry.ring.clear();
        n.bypass = n.target;
        n.fade = 0;
        if (n.reset)
            n.reset(n.context);
    }
}
template <Sample T>
Status GraphPlan<T>::setGain(const DspConnection& c, std::size_t frames,
                             std::uint64_t published) noexcept {
    const auto found = findWires({c.sourceNode, c.sourceBus, c.destinationNode, c.destinationBus});
    if (found.empty() || !validGain(c.gain) || frames > maxFrames)
        return Status::invalid_argument;
    if (found.size() > 1)
        return Status::ambiguous;
    auto& w = wires[found[0].wire];
    w.gain.lead(c.gain, frames);
    w.heldGain.lead(c.gain, frames);
    w.gainRevision = published;
    return Status::ok;
}
template <Sample T>
Status GraphPlan<T>::setBypassed(std::uint32_t id, bool bypassed, std::size_t frames,
                                 std::uint64_t published) noexcept {
    const auto index = findNode(id);
    if (index == nowhere || frames > maxFrames)
        return Status::invalid_argument;
    nodes[index].lead(bypassed, frames);
    nodes[index].bypassRevision = published;
    return Status::ok;
}

// A smooth step over `duration` frames from `start` on. It never reaches 0 nor 1 on the way.
template <Sample T>
auto GraphPlan<T>::draw(std::uint64_t start, std::size_t duration, std::size_t frames,
                        std::span<T> up, std::span<T> down) const noexcept -> Slope {
    const auto place = [&](std::uint64_t frame) {
        return frame > at ? static_cast<std::size_t>(std::min<std::uint64_t>(frame - at, frames))
                          : std::size_t{0};
    };
    const Slope slope{place(start), place(start + duration)};
    const double scale = 1 / (static_cast<double>(duration) + 1);
    for (auto i = slope.begin; i < slope.end; ++i) {
        const double x = static_cast<double>(at + i - start + 1) * scale;
        const double weight = x * x * (3 - 2 * x);
        up[i] = static_cast<T>(weight);
        if (!down.empty())
            down[i] = static_cast<T>(1 - weight);
    }
    return slope;
}
template <Sample T>
const T* GraphPlan<T>::advance(GainGlide& glide, std::size_t frames,
                               std::vector<T>& gains) noexcept {
    if (!glide.remaining)
        return nullptr;
    for (std::size_t i = 0; i < frames; ++i) {
        if (glide.remaining)
            --glide.remaining;
        gains[i] = static_cast<T>(glide.value());
    }
    return gains.data();
}
template <Sample T>
void GraphPlan<T>::add(const T* signal, T* destination, std::size_t begin, std::size_t finish,
                       const T* weights, const GainGlide& gain, const T* gains,
                       Scratch& s) const noexcept {
    if (begin == finish)
        return;
    const auto count = finish - begin;
    const std::span<T> product(s.product.data(), count);
    std::span<const T> from(signal + begin, count);
    for (const T* factor : {gains, weights})
        if (factor) {
            (void)ops.multiply(from, std::span<const T>(factor + begin, count), product);
            from = product;
        }
    (void)ops.addScaled(from, std::span<T>(destination + begin, count),
                        gains ? T{1} : static_cast<T>(gain.target));
}
// Frames without weight are left out, not multiplied: what is not heard yet can be anything.
template <Sample T>
void GraphPlan<T>::add(const T* signal, std::span<T> destination, const Envelope& envelope,
                       const GainGlide& gain, const T* gains, Scratch& s) const noexcept {
    const auto [begin, finish] = envelope.slope;
    if (envelope.falling)
        add(signal, destination.data(), 0, begin, nullptr, gain, gains, s);
    add(signal, destination.data(), begin, finish, envelope.weights, gain, gains, s);
    if (!envelope.falling)
        add(signal, destination.data(), finish, destination.size(), nullptr, gain, gains, s);
}
template <Sample T> void GraphPlan<T>::pass(Wire& w, std::size_t frames, Scratch& s) noexcept {
    const bool changing = mode == Mode::changing;
    if (w.goes() && !changing)
        return;
    const auto source = w.source == nowhere ? external[w.sourceBus].block(frames)
                                            : nodes[w.source].output[w.sourceBus].block(frames);
    const auto destination = w.destination == nowhere
                                 ? results[w.destinationBus].block(frames)
                                 : nodes[w.destination].input[w.destinationBus].block(frames);
    if (w.gain.remaining || (changing && (w.phase != Phase::kept || w.crossing)) ||
        (mode == Mode::closing && w.closing)) {
        passChanging(w, source, destination, s);
        return;
    }
    const auto gain = static_cast<T>(w.gain.target);
    const auto delay = w.line.delay;
    if (!delay) {
        for (std::size_t ch = 0; ch < w.channels; ++ch)
            (void)ops.addScaled(source.channel(ch), destination.channel(ch), gain);
        return;
    }
    // Each run reads the oldest samples before it overwrites them or later ones, so the source
    // needs no copy of its own.
    auto& ring = w.line.ring;
    const auto capacity = ring.capacity;
    for (std::size_t i = 0; i < frames;) {
        const auto read = ring.head >= delay ? ring.head - delay : ring.head + capacity - delay;
        const auto count = std::min({frames - i, capacity - ring.head, capacity - read, delay});
        for (std::size_t ch = 0; ch < w.channels; ++ch) {
            auto* line = ring.samples.data() + ch * capacity;
            (void)ops.addScaled(std::span<const T>(line + read, count),
                                destination.channel(ch).subspan(i, count), gain);
            (void)ops.copy(source.channel(ch).subspan(i, count),
                           std::span<T>(line + ring.head, count));
        }
        ring.head += count;
        if (ring.head == capacity)
            ring.head = 0;
        i += count;
    }
}
template <Sample T>
void GraphPlan<T>::passChanging(Wire& w, AudioBlock<const T> source, AudioBlock<T> destination,
                                Scratch& s) noexcept {
    const auto frames = source.frames();
    const bool changing = mode == Mode::changing, crossing = changing && w.crossing;
    const auto* gains = advance(w.gain, frames, s.gains);
    const auto* heldGains = crossing ? advance(w.heldGain, frames, s.heldGains) : nullptr;
    const Envelope out{fade, falling.data(), true};
    Envelope heard;
    if (changing && w.phase == Phase::opening)
        heard = {draw(w.arrival, timings.open, frames, s.weights, {}), s.weights.data(), false};
    else if (crossing || (changing && w.phase == Phase::entering))
        heard = {fade, rising.data(), false};
    else if (changing ? w.phase == Phase::leaving : mode == Mode::closing && w.closing)
        heard = out;
    for (std::size_t ch = 0; ch < w.channels; ++ch) {
        const T* const in = source.channel(ch).data();
        const T* now = in;
        if (w.line.delay) {
            w.line.ring.fetch(ch, in, w.line.delay, std::span(s.now).first(frames));
            now = s.now.data();
        }
        add(now, destination.channel(ch), heard, w.gain, gains, s);
        if (crossing) {
            w.line.fetchHeld(ch, in, std::span(s.held).first(frames));
            add(s.held.data(), destination.channel(ch), out, w.heldGain, heldGains, s);
            w.line.held.store(ch, in, frames);
        }
        w.line.ring.store(ch, in, frames);
    }
    w.line.ring.advance(frames);
    if (crossing)
        w.line.held.advance(frames);
}
template <Sample T>
void GraphPlan<T>::applyBypass(Node& n, std::size_t frames, Scratch& s) noexcept {
    const bool crossing = mode == Mode::changing && n.crossing;
    const auto dryIn = [&](std::size_t ch) -> const T* {
        return n.input[0].block(frames).channel(ch).data();
    };
    if (n.fade || n.bypass != 0) {
        for (std::size_t i = 0; i < frames; ++i) {
            if (n.fade) {
                n.bypass += n.step;
                if (!--n.fade)
                    n.bypass = n.target;
            }
            s.bypass[i] = n.bypass;
        }
        const std::span<T> now(s.now.data(), frames), held(s.held.data(), frames),
            mixed(s.dry.data(), frames);
        for (auto& bus : n.output)
            for (std::size_t ch = 0; ch < bus.block().channels(); ++ch) {
                auto* out = bus.block(frames).channel(ch).data();
                const T* dry = nullptr;
                if (ch < n.dryChannels) {
                    dry = dryIn(ch);
                    if (crossing)
                        n.dry.fetchHeld(ch, dry, held);
                    if (n.dry.delay) {
                        n.dry.ring.fetch(ch, dry, n.dry.delay, now);
                        dry = now.data();
                    }
                    if (crossing) {
                        const GainGlide unity;
                        std::fill(mixed.begin(), mixed.end(), T{});
                        add(held.data(), mixed, {fade, falling.data(), true}, unity, nullptr, s);
                        add(dry, mixed, {fade, rising.data(), false}, unity, nullptr, s);
                        dry = mixed.data();
                    }
                }
                for (std::size_t i = 0; i < frames; ++i)
                    out[i] =
                        T(linearCrossfade(double(out[i]), dry ? double(dry[i]) : 0.0, s.bypass[i]));
            }
    }
    // The dry path of an active node stays ready for a later bypass.
    for (auto* ring : {&n.dry.ring, crossing ? &n.dry.held : nullptr})
        if (ring && ring->capacity) {
            for (std::size_t ch = 0; ch < n.dryChannels; ++ch)
                ring->store(ch, dryIn(ch), frames);
            ring->advance(frames);
        }
}
template <Sample T>
Status GraphPlan<T>::runTask(std::size_t task, std::size_t frames, Scratch& s) noexcept {
    const auto passAll = [&] {
        for (auto r = firstWire[task]; r < firstWire[task + 1]; ++r)
            pass(wires[r], frames, s);
    };
    if (task >= nodes.size()) {
        silence(ops, std::span(results).subspan(task - nodes.size(), 1), frames);
        passAll();
        return Status::ok;
    }
    auto& n = nodes[task];
    silence(ops, std::span(n.input), frames);
    passAll();
    for (std::size_t b = 0; b < n.input.size(); ++b)
        n.inViews[b] = n.input[b].block(frames);
    silence(ops, std::span(n.output), frames);
    for (std::size_t b = 0; b < n.output.size(); ++b)
        n.outViews[b] = n.output[b].block(frames);
    const auto status = n.process(n.context, n.inViews, n.outViews);
    if (status == Status::ok)
        applyBypass(n, frames, s);
    return status;
}
template <Sample T> Status GraphPlan<T>::run(std::size_t frames) noexcept {
    const bool changing = mode == Mode::changing;
    const auto& plan = changing ? during : alone;
    playedOutputs = changing ? resultBuses.size() : outs.size();
    if (mode != Mode::settled)
        fade = draw(changing ? hold : 0, changing ? timings.fade : timings.close, frames,
                    std::span(rising), std::span(falling));
    // No more tasks than this can ever run together.
    const auto workers = std::min(scratch.size(), plan.order.size() - plan.depth + 1);
    auto status = Status::ok;
    if (workers > 1)
        status = runTogether(plan, frames, workers);
    else
        for (const auto task : plan.order) {
            status = runTask(task, frames, scratch[0]);
            if (status != Status::ok)
                break;
        }
    if (mode != Mode::settled)
        at += frames;
    if (changing && at >= end)
        mode = Mode::settled;
    return status;
}
template <Sample T>
Status GraphPlan<T>::runTogether(const Schedule& plan, std::size_t frames,
                                 std::size_t workers) noexcept {
    auto& t = *team;
    constexpr auto relaxed = std::memory_order_relaxed;
    if (t.schedule != &plan) {
        t.schedule = &plan;
        for (const auto task : plan.order)
            t.waits[task].left.store(plan.waits[task], relaxed);
    }
    t.frames = frames;
    std::uint32_t pushed = 0;
    for (const auto task : plan.order)
        if (!plan.waits[task])
            t.ready[pushed++].store(task + 1, relaxed);
    t.pushed.store(pushed, relaxed);
    t.taken.store(0, relaxed);
    t.done.store(0, relaxed);
    t.failure.store(noFailure, relaxed);
    executor.run(
        executor.context,
        [](void* self, std::size_t index) noexcept {
            auto& graph = *static_cast<GraphPlan*>(self);
            graph.work(graph.scratch[index]);
        },
        this, workers);
    const auto failure = t.failure.load(relaxed);
    return failure == noFailure ? Status::ok : static_cast<Status>(failure & 0xff);
}
// One thread: takes a task that can start, then goes on with one that this allows, which keeps
// the samples in its cache, and leaves the others to the team.
template <Sample T> void GraphPlan<T>::work(Scratch& s) noexcept {
    auto& t = *team;
    const auto& plan = *t.schedule;
    constexpr auto relaxed = std::memory_order_relaxed;
    std::uint32_t next = 0, finished = 0; // next is a task plus one.
    unsigned turns = 0;
    for (;;) {
        if (!next) {
            if (finished) {
                t.done.fetch_add(finished, relaxed);
                finished = 0;
            }
            auto place = t.taken.load(relaxed);
            next = t.ready[place].load(std::memory_order_acquire);
            if (!next) {
                if (t.done.load(relaxed) == plan.order.size())
                    return;
                relax(turns);
                continue;
            }
            if (!t.taken.compare_exchange_strong(place, place + 1, relaxed)) {
                next = 0;
                continue;
            }
            t.ready[place].store(0, relaxed);
        }
        turns = 0;
        const auto task = next - 1;
        next = 0;
        // After a failure, only what a single thread would have done before it still counts.
        const auto rank = plan.rank[task];
        if (rank <= t.failure.load(relaxed) >> 8) {
            const auto status = runTask(task, t.frames, s);
            if (status != Status::ok) {
                const auto failure = rank << 8 | static_cast<std::uint32_t>(status);
                auto first = t.failure.load(relaxed);
                while (failure < first && !t.failure.compare_exchange_weak(first, failure, relaxed))
                    ;
            }
        }
        ++finished;
        if (task >= nodes.size())
            continue;
        for (auto f = plan.firstFollower[task]; f < plan.firstFollower[task + 1]; ++f) {
            const auto follower = plan.followers[f];
            // A single input needs no count. The last one of several sets the count again.
            if (const auto inputs = plan.waits[follower]; inputs != 1) {
                auto& left = t.waits[follower].left;
                if (left.fetch_sub(1, std::memory_order_acq_rel) != 1)
                    continue;
                left.store(inputs, relaxed);
            }
            if (!next)
                next = follower + 1;
            else
                t.ready[t.pushed.fetch_add(1, relaxed)].store(follower + 1,
                                                              std::memory_order_release);
        }
    }
}
template struct DelayRing<float>;
template struct DelayRing<double>;
template struct GraphPlan<float>;
template struct GraphPlan<double>;
} // namespace cydsp::detail
