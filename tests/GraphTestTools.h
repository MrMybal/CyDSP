#pragma once
// Nodes, threads and descriptions shared by the graph tests and measurements.
#include <atomic>
#include <condition_variable>
#include <cydsp/CyDSP.h>
#include <functional>
#include <memory>
#include <mutex>
#include <random>
#include <thread>
#include <vector>
namespace graphtest {
using namespace cydsp;
// A small team of threads as a host would supply it: the caller takes its share.
class Team {
  public:
    explicit Team(std::size_t threads) {
        for (std::size_t i = 1; i < threads; ++i)
            threads_.emplace_back([this] { loop(); });
    }
    Team(const Team&) = delete;
    Team& operator=(const Team&) = delete;
    ~Team() {
        {
            const std::lock_guard lock(mutex_);
            stop_ = true;
        }
        wake_.notify_all();
        for (auto& thread : threads_)
            thread.join();
    }
    [[nodiscard]] GraphExecutor executor() noexcept {
        return {
            this,
            [](void* self, GraphExecutor::Task task, void* context, std::size_t count) noexcept {
                static_cast<Team*>(self)->run(count, task, context);
            },
            threads_.size() + 1};
    }

  private:
    void run(std::size_t count, GraphExecutor::Task task, void* context) noexcept {
        {
            const std::lock_guard lock(mutex_);
            task_ = task;
            context_ = context;
            count_ = count;
            next_.store(0, std::memory_order_relaxed);
            working_ = threads_.size();
            ++round_;
        }
        wake_.notify_all();
        share();
        // Every thread has seen this round before the next one can change it.
        std::unique_lock lock(mutex_);
        done_.wait(lock, [this] { return !working_; });
    }
    void share() noexcept {
        for (;;) {
            const auto index = next_.fetch_add(1, std::memory_order_relaxed);
            if (index >= count_)
                return;
            task_(context_, index);
        }
    }
    void loop() {
        std::uint64_t seen = 0;
        for (;;) {
            {
                std::unique_lock lock(mutex_);
                wake_.wait(lock, [&] { return stop_ || round_ != seen; });
                if (stop_)
                    return;
                seen = round_;
            }
            share();
            const std::lock_guard lock(mutex_);
            if (!--working_)
                done_.notify_one();
        }
    }
    std::vector<std::thread> threads_;
    std::mutex mutex_;
    std::condition_variable wake_, done_;
    GraphExecutor::Task task_ = nullptr;
    void* context_ = nullptr;
    std::size_t count_ = 0, working_ = 0;
    std::uint64_t round_ = 0;
    std::atomic<std::size_t> next_{0};
    bool stop_ = false;
};
// One node whose output depends on its last inputs only: after `memory` frames of the same input,
// two of them agree to the last bit, whatever they received before.
template <class T> struct Unit {
    std::vector<DspBus> ins, outs;
    std::size_t latency = 0;
    double gain = 1, feed = 0; // out = gain * in[n - latency] + feed * in[n - latency - 1].
    bool oscillates = false;   // Adds a sine that starts with the node.
    double increment = 440. / 48000;
    std::vector<std::vector<T>> lines; // One per output channel.
    std::uint64_t frame = 0, calls = 0;
    std::atomic<bool> alive{true};
    bool calledDead = false;
    Status answer = Status::ok;
    std::uint64_t poisoned = 0; // Frames of NaN from the first one on.

    void prepare(std::vector<DspBus> inputs, std::vector<DspBus> outputs, std::size_t delay,
                 double g, double f = 0) {
        ins = std::move(inputs);
        outs = std::move(outputs);
        latency = delay;
        gain = g;
        feed = f;
        std::size_t channels = 0;
        for (const auto& bus : outs)
            channels += bus.channels;
        lines.assign(channels, std::vector<T>(latency + 2));
    }
    [[nodiscard]] DspNode<T> node(std::uint32_t id) {
        return {id, this, process, ins, outs, {latency, 0}, reset};
    }
    static Status process(void* self, std::span<const AudioBlock<const T>> inputs,
                          std::span<AudioBlock<T>> outputs) noexcept {
        auto& u = *static_cast<Unit*>(self);
        ++u.calls;
        u.calledDead = u.calledDead || !u.alive.load(std::memory_order_acquire);
        if (u.answer != Status::ok)
            return u.answer;
        const auto frames = outputs[0].frames(), capacity = u.latency + 2;
        std::size_t line = 0;
        for (std::size_t b = 0; b < outputs.size(); ++b)
            for (std::size_t ch = 0; ch < outputs[b].channels(); ++ch, ++line) {
                auto* memory = u.lines[line].data();
                const auto samples = outputs[b].channel(ch);
                for (std::size_t i = 0; i < frames; ++i) {
                    T sum{};
                    for (const auto& bus : inputs)
                        sum += bus.channel((ch + b) % bus.channels())[i];
                    const auto at = (u.frame + i) % capacity;
                    memory[at] = sum;
                    samples[i] = static_cast<T>(
                        u.gain * double(memory[(at + capacity - u.latency) % capacity]) +
                        u.feed * double(memory[(at + 1) % capacity]));
                    if (u.oscillates)
                        samples[i] +=
                            static_cast<T>(sineAtPhase(double(u.frame + i) * u.increment));
                    if (u.frame + i < u.poisoned)
                        samples[i] = std::numeric_limits<T>::quiet_NaN();
                }
            }
        u.frame += frames;
        return Status::ok;
    }
    static void reset(void* self) noexcept {
        auto& u = *static_cast<Unit*>(self);
        for (auto& line : u.lines)
            std::fill(line.begin(), line.end(), T{});
        u.frame = 0;
    }
};
// A description that owns what it names.
template <class T> struct Wiring {
    std::vector<DspBus> ins, outs;
    std::vector<DspNode<T>> nodes;
    std::vector<DspConnection> connections;
    [[nodiscard]] Status publish(LiveGraph<T>& graph) const {
        return graph.publish(ins, outs, nodes, connections);
    }
    [[nodiscard]] Status prepare(MultiBusGraph<T>& graph, const ProcessSpec& spec,
                                 const GraphOptions& options = {}) const {
        return graph.prepare(spec, ins, outs, nodes, connections, options);
    }
};
} // namespace graphtest
