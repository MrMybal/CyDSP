#include "cydsp/processors/MultiBusGraph.h"
#include "cydsp/core/AudioBuffer.h"
#include "cydsp/core/Memory.h"
#include "cydsp/math/VectorOps.h"
#include "detail/Analysis.h"
#include "detail/Crossfade.h"
#include "detail/GraphPlan.h"
#include <algorithm>
#include <array>
#include <vector>
namespace cydsp {
namespace {
template <Sample T>
Status validateGraphBlocks(const ProcessSpec& spec, std::span<const DspBus> ins,
                           std::span<const DspBus> outs, std::span<const AudioBlock<const T>> input,
                           std::span<AudioBlock<T>> output) {
    if (input.size() != ins.size() || output.size() != outs.size())
        return Status::channel_mismatch;
    const auto frames = output.empty() ? std::size_t{0} : output[0].frames();
    if (frames > spec.maxBlockFrames)
        return Status::block_too_large;
    for (std::size_t i = 0; i < input.size(); ++i) {
        if (input[i].frames() != frames)
            return Status::invalid_argument;
        auto local = spec;
        local.channels = ins[i].channels;
        auto s = detail::validateAnalysis(local, input[i]);
        if (s != Status::ok)
            return s;
    }
    for (std::size_t i = 0; i < output.size(); ++i) {
        if (!output[i].isValid() || output[i].frames() != frames)
            return Status::invalid_argument;
        if (output[i].channels() != outs[i].channels)
            return Status::channel_mismatch;
        auto local = spec;
        local.channels = outs[i].channels;
        auto s = validateProcessBlocks<T>(local, output[i], output[i]);
        if (s != Status::ok)
            return s;
        for (std::size_t j = 0; j < i; ++j) {
            s = validateDisjointBlocks(AudioBlock<const T>(output[j]), output[i]);
            if (s != Status::ok)
                return s;
        }
    }
    return Status::ok;
}
} // namespace
template <Sample T> struct MultiBusGraph<T>::State {
    detail::GraphPlan<T> plan;
};
template <Sample T> MultiBusGraph<T>::MultiBusGraph() = default;
template <Sample T> MultiBusGraph<T>::~MultiBusGraph() = default;
template <Sample T> MultiBusGraph<T>::MultiBusGraph(MultiBusGraph&&) noexcept = default;
template <Sample T>
MultiBusGraph<T>& MultiBusGraph<T>::operator=(MultiBusGraph&&) noexcept = default;
template <Sample T>
Status MultiBusGraph<T>::prepare(const ProcessSpec& spec, std::span<const DspBus> ins,
                                 std::span<const DspBus> outs, std::span<const DspNode<T>> nodes,
                                 std::span<const DspConnection> connections,
                                 CpuBackend backend) noexcept {
    return prepare(spec, ins, outs, nodes, connections, GraphOptions{{}, {}, backend});
}
template <Sample T>
Status MultiBusGraph<T>::prepare(const ProcessSpec& spec, std::span<const DspBus> ins,
                                 std::span<const DspBus> outs, std::span<const DspNode<T>> nodes,
                                 std::span<const DspConnection> connections,
                                 const GraphOptions& options) noexcept {
    if (!detail::validAnalysisSpec(spec))
        return Status::invalid_spec;
    try {
        auto s = std::make_unique<State>();
        const auto status = s->plan.build(spec, {ins, outs, nodes, connections}, options);
        if (status == Status::ok)
            state_.swap(s);
        return status;
    } catch (...) {
        return Status::allocation_failed;
    }
}
template <Sample T>
Status MultiBusGraph<T>::process(std::span<const AudioBlock<const T>> input,
                                 std::span<AudioBlock<T>> output) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = state_->plan;
    auto status = validateGraphBlocks(s.spec, s.ins, s.outs, input, output);
    if (status != Status::ok)
        return status;
    const auto frames = output[0].frames();
    if (!frames)
        return Status::ok;
    for (std::size_t b = 0; b < input.size(); ++b)
        for (std::size_t ch = 0; ch < input[b].channels(); ++ch)
            (void)s.ops.copy(input[b].channel(ch), s.external[b].block(frames).channel(ch));
    status = s.run(frames);
    for (std::size_t b = 0; b < output.size(); ++b)
        for (std::size_t ch = 0; ch < output[b].channels(); ++ch)
            if (status == Status::ok)
                (void)s.ops.copy(s.results[b].block(frames).channel(ch), output[b].channel(ch));
            else
                s.ops.fill(output[b].channel(ch), T{});
    return status;
}
template <Sample T>
Status MultiBusGraph<T>::setGain(const DspConnection& connection, std::size_t frames) noexcept {
    return state_ ? state_->plan.setGain(connection, frames, 0) : Status::not_prepared;
}
template <Sample T>
Status MultiBusGraph<T>::setBypassed(std::uint32_t id, bool bypass, std::size_t frames) noexcept {
    return state_ ? state_->plan.setBypassed(id, bypass, frames, 0) : Status::not_prepared;
}
template <Sample T> void MultiBusGraph<T>::reset() noexcept {
    if (state_)
        state_->plan.clear();
}
template <Sample T> DspTiming MultiBusGraph<T>::timing() const noexcept {
    return state_ ? state_->plan.timing : DspTiming{};
}
template <Sample T> std::span<const DspBus> MultiBusGraph<T>::inputBuses() const noexcept {
    return state_ ? std::span<const DspBus>(state_->plan.ins) : std::span<const DspBus>{};
}
template <Sample T> std::span<const DspBus> MultiBusGraph<T>::outputBuses() const noexcept {
    return state_ ? std::span<const DspBus>(state_->plan.outs) : std::span<const DspBus>{};
}
template <Sample T> ProcessSpec MultiBusGraph<T>::specification() const noexcept {
    return state_ ? state_->plan.spec : ProcessSpec{0, 0, 0};
}
template <Sample T> bool MultiBusGraph<T>::prepared() const noexcept {
    return bool(state_);
}

template <Sample T> struct GraphTransition<T>::State {
    ProcessSpec spec;
    std::vector<DspBus> ins, outs;
    std::size_t budget = 0, current = 0, fade = 0, total = 0, warmup = 0;
    bool initial = false, staged = false, running = false;
    VectorOps ops;
    std::array<MultiBusGraph<T>, 2> graphs;
    std::array<std::vector<AudioBuffer<T>>, 2> scratch;
    std::array<std::vector<AudioBlock<T>>, 2> views;
    std::array<std::vector<T>, 2> history;
    std::array<std::size_t, 2> head{};
    bool accepts(const MultiBusGraph<T>& graph) const {
        const auto p = graph.specification();
        return graph.prepared() && p.sampleRate == spec.sampleRate &&
               p.maxBlockFrames >= spec.maxBlockFrames && graph.timing().latencyFrames <= budget &&
               detail::sameBuses(ins, graph.inputBuses()) &&
               detail::sameBuses(outs, graph.outputBuses());
    }
    void align(std::size_t slot, std::size_t frames) noexcept {
        const auto delay = budget - graphs[slot].timing().latencyFrames;
        if (!delay)
            return;
        const auto capacity = budget + 1, first = head[slot];
        std::size_t channel = 0;
        for (auto block : views[slot])
            for (std::size_t ch = 0; ch < block.channels(); ++ch, ++channel) {
                auto* line = history[slot].data() + channel * capacity;
                auto* samples = block.channel(ch).data();
                auto write = first,
                     read = first >= delay ? first - delay : first + capacity - delay;
                for (std::size_t i = 0; i < frames; ++i) {
                    line[write] = samples[i];
                    samples[i] = line[read];
                    if (++write == capacity)
                        write = 0;
                    if (++read == capacity)
                        read = 0;
                }
            }
        head[slot] = (first + frames) % capacity;
    }
};
template <Sample T> GraphTransition<T>::GraphTransition() = default;
template <Sample T> GraphTransition<T>::~GraphTransition() = default;
template <Sample T> GraphTransition<T>::GraphTransition(GraphTransition&&) noexcept = default;
template <Sample T>
GraphTransition<T>& GraphTransition<T>::operator=(GraphTransition&&) noexcept = default;
template <Sample T>
Status GraphTransition<T>::prepare(const ProcessSpec& spec, std::span<const DspBus> ins,
                                   std::span<const DspBus> outs, std::size_t budget,
                                   CpuBackend backend) noexcept {
    if (!detail::validAnalysisSpec(spec) || !detail::validBuses(ins, {}, true) ||
        !detail::validBuses(outs, {}) || budget > (1u << 20))
        return Status::invalid_spec;
    try {
        auto s = std::make_unique<State>();
        s->spec = spec;
        s->ins.assign(ins.begin(), ins.end());
        s->outs.assign(outs.begin(), outs.end());
        s->budget = budget;
        auto status = VectorOps::create(backend, s->ops);
        if (status != Status::ok)
            return status;
        std::size_t channels = 0;
        for (auto bus : outs)
            channels += bus.channels;
        if (channels * (budget + 1) > (1u << 26))
            return Status::invalid_spec;
        for (std::size_t slot = 0; slot < 2; ++slot) {
            s->scratch[slot].resize(outs.size());
            s->views[slot].resize(outs.size());
            s->history[slot].resize(channels * (budget + 1));
            for (std::size_t b = 0; b < outs.size(); ++b) {
                status = s->scratch[slot][b].resize(outs[b].channels, spec.maxBlockFrames);
                if (status != Status::ok)
                    return status;
            }
        }
        state_.swap(s);
        return Status::ok;
    } catch (...) {
        return Status::allocation_failed;
    }
}
template <Sample T> Status GraphTransition<T>::setInitial(MultiBusGraph<T>&& graph) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    if (!s.accepts(graph))
        return Status::invalid_argument;
    if (s.initial)
        return Status::transition_in_progress;
    s.graphs[0] = std::move(graph);
    s.current = 0;
    s.initial = true;
    return Status::ok;
}
template <Sample T> Status GraphTransition<T>::stage(MultiBusGraph<T>&& graph) noexcept {
    if (!state_ || !state_->initial)
        return Status::not_prepared;
    auto& s = *state_;
    if (s.running)
        return Status::transition_in_progress;
    if (!s.accepts(graph))
        return Status::invalid_argument;
    const auto slot = 1 - s.current;
    s.graphs[slot] = std::move(graph);
    std::fill(s.history[slot].begin(), s.history[slot].end(), T{});
    s.head[slot] = 0;
    s.staged = true;
    return Status::ok;
}
template <Sample T>
Status GraphTransition<T>::startTransition(std::size_t fade, std::size_t extraWarmup) noexcept {
    if (!state_ || !state_->initial)
        return Status::not_prepared;
    auto& s = *state_;
    if (s.running)
        return Status::transition_in_progress;
    if (!s.staged || fade > (1u << 30) || extraWarmup > (1u << 30))
        return Status::invalid_argument;
    s.total = s.fade = fade;
    s.warmup = s.budget + extraWarmup;
    s.running = true;
    return Status::ok;
}
template <Sample T>
Status GraphTransition<T>::process(std::span<const AudioBlock<const T>> input,
                                   std::span<AudioBlock<T>> output) noexcept {
    if (!state_ || !state_->initial)
        return Status::not_prepared;
    auto& s = *state_;
    auto status = validateGraphBlocks(s.spec, s.ins, s.outs, input, output);
    if (status != Status::ok)
        return status;
    const auto frames = output[0].frames();
    if (!frames)
        return Status::ok;
    const auto a = s.current, b = 1 - a;
    for (std::size_t slot = 0; slot < 2; ++slot) {
        if (slot != a && !s.running)
            continue;
        for (std::size_t bus = 0; bus < s.outs.size(); ++bus)
            s.views[slot][bus] = s.scratch[slot][bus].block(frames);
        status = s.graphs[slot].process(input, s.views[slot]);
        if (status != Status::ok) {
            for (auto block : output)
                for (std::size_t ch = 0; ch < block.channels(); ++ch)
                    s.ops.fill(block.channel(ch), T{});
            return status;
        }
        s.align(slot, frames);
    }
    if (!s.running) {
        for (std::size_t bus = 0; bus < output.size(); ++bus)
            for (std::size_t ch = 0; ch < output[bus].channels(); ++ch)
                (void)s.ops.copy(s.views[a][bus].channel(ch), output[bus].channel(ch));
        return Status::ok;
    }
    for (std::size_t i = 0; i < frames; ++i) {
        double mix = 0;
        if (s.running) {
            if (s.warmup)
                --s.warmup;
            else {
                mix = s.fade ? double(s.total - s.fade + 1) / double(s.total) : 1;
                if (s.fade)
                    --s.fade;
                if (!s.fade) {
                    s.current = b;
                    s.running = false;
                    s.staged = false;
                }
            }
        } else if (s.current == b)
            mix = 1;
        for (std::size_t bus = 0; bus < output.size(); ++bus)
            for (std::size_t ch = 0; ch < output[bus].channels(); ++ch) {
                const double old = s.views[a][bus].channel(ch)[i];
                const double next = mix > 0 ? double(s.views[b][bus].channel(ch)[i]) : 0;
                output[bus].channel(ch)[i] = T(detail::linearCrossfade(old, next, mix));
            }
    }
    return Status::ok;
}
template <Sample T> void GraphTransition<T>::reset() noexcept {
    if (state_) {
        auto& s = *state_;
        for (auto& graph : s.graphs)
            graph.reset();
        for (auto& h : s.history)
            std::fill(h.begin(), h.end(), T{});
        s.head = {};
        s.running = false;
        s.fade = s.warmup = 0;
    }
}
template <Sample T> std::size_t GraphTransition<T>::latencyFrames() const noexcept {
    return state_ ? state_->budget : 0;
}
template <Sample T> std::size_t GraphTransition<T>::transitionRemainingFrames() const noexcept {
    return state_ ? state_->fade : 0;
}
template <Sample T> std::size_t GraphTransition<T>::warmupRemainingFrames() const noexcept {
    return state_ ? state_->warmup : 0;
}
template class MultiBusGraph<float>;
template class MultiBusGraph<double>;
template class GraphTransition<float>;
template class GraphTransition<double>;
} // namespace cydsp
