#include "cydsp/processors/LiveGraph.h"
#include "detail/Analysis.h"
#include "detail/GraphPlan.h"
#include <atomic>
namespace cydsp {
template <Sample T> struct LiveGraph<T>::State {
    struct Version {
        detail::GraphPlan<T> plan;
        std::unique_ptr<Version> next; // In the list of the retired versions.
    };
    ProcessSpec spec;
    GraphOptions options;
    detail::GraphChangeTiming timing;

    // Control thread. claimed is the last version that the audio thread is known to have taken:
    // it plays, or is about to. Only this thread destroys versions, so it can be read here.
    const Version* claimed = nullptr;
    const Version* offered = nullptr;
    DspTiming published;

    // Audio thread. incoming waits until current has closed.
    std::unique_ptr<Version> current, incoming;

    std::atomic<Version*> pending{nullptr}, retired{nullptr};
    std::atomic<std::uint64_t> revision{0}, settled{0};

    ~State() {
        collect();
        delete pending.load(std::memory_order_acquire);
    }
    void collect() noexcept {
        std::unique_ptr<Version> list(retired.exchange(nullptr, std::memory_order_acquire));
        while (list)
            list = std::move(list->next);
    }
    void retire(std::unique_ptr<Version> version) noexcept {
        auto* const added = version.release();
        auto* first = retired.load(std::memory_order_relaxed);
        do {
            // The list owns its versions, but this thread must not destroy any.
            (void)added->next.release();
            added->next.reset(first);
        } while (!retired.compare_exchange_weak(first, added, std::memory_order_release,
                                                std::memory_order_relaxed));
    }
    void claim() noexcept {
        if (!incoming && pending.load(std::memory_order_relaxed))
            incoming.reset(pending.exchange(nullptr, std::memory_order_acq_rel));
    }
    void begin() noexcept {
        if (current) {
            incoming->plan.takeOver(current->plan);
            retire(std::move(current));
        }
        current = std::move(incoming);
    }
    // Between two blocks: goes on with the changes as far as possible.
    void adopt() noexcept {
        if (!incoming) {
            if (current && !current->plan.settled())
                return;
            claim();
            if (!incoming)
                return;
            if (current && incoming->plan.afterClosing)
                current->plan.close(incoming->plan);
        }
        if (!current || !incoming->plan.afterClosing || current->plan.closed())
            begin();
    }
    void announce() noexcept {
        if (current && current->plan.settled() &&
            settled.load(std::memory_order_relaxed) != current->plan.revision)
            settled.store(current->plan.revision, std::memory_order_release);
    }
    template <class Buses>
    static std::size_t find(const Buses& buses, std::uint32_t id, std::size_t likely) noexcept {
        if (likely < buses.size() && buses[likely].bus == id)
            return likely;
        std::size_t i = 0;
        while (i < buses.size() && buses[i].bus != id)
            ++i;
        return i;
    }
};
template <Sample T> LiveGraph<T>::LiveGraph() = default;
template <Sample T> LiveGraph<T>::~LiveGraph() = default;
template <Sample T> LiveGraph<T>::LiveGraph(LiveGraph&&) noexcept = default;
template <Sample T> LiveGraph<T>& LiveGraph<T>::operator=(LiveGraph&&) noexcept = default;

template <Sample T>
Status LiveGraph<T>::prepare(const ProcessSpec& spec, const LiveGraphConfig& config) noexcept {
    if (!detail::validAnalysisSpec(spec))
        return Status::invalid_spec;
    for (const double seconds :
         {config.fadeSeconds, config.closeSeconds, config.settleSeconds, config.openSeconds})
        if (!isFinite(seconds) || seconds < 0 || seconds > 10)
            return Status::invalid_argument;
    VectorOps ops;
    if (const auto status = VectorOps::create(config.graph.backend, ops); status != Status::ok)
        return status;
    const auto frames = [&](double seconds) {
        return static_cast<std::size_t>(std::llround(seconds * spec.sampleRate));
    };
    try {
        auto s = std::make_unique<State>();
        s->spec = spec;
        s->options = config.graph;
        s->timing = {frames(config.fadeSeconds), frames(config.closeSeconds),
                     frames(config.settleSeconds), frames(config.openSeconds)};
        state_.swap(s);
        return Status::ok;
    } catch (...) {
        return Status::allocation_failed;
    }
}
template <Sample T>
Status LiveGraph<T>::publish(std::span<const DspBus> inputs, std::span<const DspBus> outputs,
                             std::span<const DspNode<T>> nodes,
                             std::span<const DspConnection> connections) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    s.collect();
    // A version that the audio thread has not taken yet stays on offer until this one replaces
    // it. Both follow the version before them.
    auto* waiting = s.pending.load(std::memory_order_acquire);
    if (!waiting)
        s.claimed = s.offered;
    try {
        for (;;) {
            auto version = std::make_unique<typename State::Version>();
            auto& plan = version->plan;
            const auto status = plan.build(s.spec, {inputs, outputs, nodes, connections}, s.options,
                                           &s.timing, s.claimed ? &s.claimed->plan : nullptr);
            if (status != Status::ok)
                return status;
            plan.revision = s.revision.load(std::memory_order_relaxed) + 1;
            const auto timing = plan.timing;
            // Counted first: what the audio thread sets from now on comes after this version.
            s.revision.store(plan.revision, std::memory_order_release);
            auto* const offer = version.get();
            auto* expected = waiting;
            if (s.pending.compare_exchange_strong(expected, offer, std::memory_order_acq_rel,
                                                  std::memory_order_relaxed)) {
                (void)version.release();
                delete waiting;
                s.offered = offer;
                s.published = timing;
                return Status::ok;
            }
            // Taken during the preparation: the new version has to follow that one. The slot is
            // empty now and only this thread fills it, so the next attempt is the last.
            s.revision.store(plan.revision - 1, std::memory_order_release);
            waiting = nullptr;
            s.claimed = s.offered;
        }
    } catch (...) {
        return Status::allocation_failed;
    }
}
template <Sample T> std::uint64_t LiveGraph<T>::publishedRevision() const noexcept {
    return state_ ? state_->revision.load(std::memory_order_acquire) : 0;
}
template <Sample T> std::uint64_t LiveGraph<T>::settledRevision() const noexcept {
    return state_ ? state_->settled.load(std::memory_order_acquire) : 0;
}
template <Sample T> DspTiming LiveGraph<T>::timing() const noexcept {
    return state_ ? state_->published : DspTiming{};
}

template <Sample T>
Status LiveGraph<T>::process(std::span<const LiveGraphInput<T>> inputs,
                             std::span<const LiveGraphOutput<T>> outputs) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    if (outputs.empty())
        return Status::invalid_argument;
    const auto frames = outputs[0].audio.frames();
    if (frames > s.spec.maxBlockFrames)
        return Status::block_too_large;
    for (std::size_t i = 0; i < outputs.size(); ++i) {
        if (outputs[i].audio.frames() != frames)
            return Status::invalid_argument;
        auto status = validateDisjointBlocks(AudioBlock<const T>{}, outputs[i].audio);
        for (std::size_t j = 0; j < i && status == Status::ok; ++j)
            status =
                validateDisjointBlocks(AudioBlock<const T>(outputs[j].audio), outputs[i].audio);
        if (status != Status::ok)
            return status;
    }
    for (const auto& input : inputs) {
        auto spec = s.spec;
        spec.channels = input.audio.channels();
        const auto status = input.audio.frames() == frames
                                ? detail::validateAnalysis(spec, input.audio)
                                : Status::invalid_argument;
        if (status != Status::ok)
            return status;
    }
    if (!frames)
        return Status::ok;
    s.adopt();
    if (!s.current)
        return Status::not_prepared;
    auto& plan = s.current->plan;
    for (std::size_t b = 0; b < plan.activeInputs(); ++b) {
        const auto found = State::find(inputs, plan.externalBuses[b].id, b);
        const auto bus = plan.external[b].block(frames);
        const auto given = found < inputs.size() ? inputs[found].audio : AudioBlock<const T>{};
        for (std::size_t ch = 0; ch < bus.channels(); ++ch)
            if (ch < given.channels())
                (void)plan.ops.copy(given.channel(ch), bus.channel(ch));
            else
                plan.ops.fill(bus.channel(ch), T{});
    }
    const auto status = plan.run(frames);
    for (const auto& output : outputs)
        for (std::size_t ch = 0; ch < output.audio.channels(); ++ch)
            plan.ops.fill(output.audio.channel(ch), T{});
    if (status == Status::ok)
        for (std::size_t o = 0; o < outputs.size(); ++o)
            for (std::size_t b = 0; b < plan.playedOutputs; ++b) {
                if (plan.resultBuses[b].id != outputs[o].bus)
                    continue;
                const auto bus = plan.results[b].block(frames);
                const auto& audio = outputs[o].audio;
                for (std::size_t ch = 0; ch < std::min(bus.channels(), audio.channels()); ++ch)
                    (void)plan.ops.addScaled(bus.channel(ch), audio.channel(ch), T{1});
            }
    s.announce();
    return status;
}
template <Sample T>
Status LiveGraph<T>::setGain(const DspConnection& connection, std::size_t frames) noexcept {
    return state_ && state_->current
               ? state_->current->plan.setGain(connection, frames,
                                               state_->revision.load(std::memory_order_acquire))
               : Status::not_prepared;
}
template <Sample T>
Status LiveGraph<T>::setBypassed(std::uint32_t id, bool bypassed, std::size_t frames) noexcept {
    return state_ && state_->current
               ? state_->current->plan.setBypassed(id, bypassed, frames,
                                                   state_->revision.load(std::memory_order_acquire))
               : Status::not_prepared;
}
template <Sample T> void LiveGraph<T>::reset() noexcept {
    if (!state_)
        return;
    auto& s = *state_;
    for (s.claim(); s.incoming; s.claim())
        s.begin();
    if (s.current)
        s.current->plan.clear();
    s.announce();
}
template class LiveGraph<float>;
template class LiveGraph<double>;
} // namespace cydsp
