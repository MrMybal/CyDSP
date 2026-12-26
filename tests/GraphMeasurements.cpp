// Time of a film session of 300 tracks, alone and spread over threads. One line per measure:
// scenario, block, executor, threads, median and 99th percentile in microseconds, and the
// speed-up over the graph without executor. Run on an idle computer.
#include "GraphTestTools.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <deque>
#if defined(_M_X64) || defined(_M_IX86) || defined(__SSE2__)
#include <emmintrin.h>
#endif
namespace {
using namespace graphtest;
void ok(Status status) {
    if (status != Status::ok) {
        std::fprintf(stderr, "graph measurement failed: %d\n", int(status));
        std::exit(1);
    }
}
// Threads that never sleep: what is measured is the graph, not the wake-up of the system.
class SpinningTeam {
  public:
    explicit SpinningTeam(std::size_t threads) {
        for (std::size_t i = 1; i < threads; ++i)
            threads_.emplace_back([this, i] {
                for (std::uint32_t seen = 0;;) {
                    while (round_.load(std::memory_order_acquire) == seen)
                        pause();
                    ++seen;
                    if (stop_)
                        return;
                    if (i < count_)
                        task_(context_, i);
                    working_.fetch_sub(1, std::memory_order_release);
                }
            });
    }
    ~SpinningTeam() {
        stop_ = true;
        round_.fetch_add(1, std::memory_order_release);
        for (auto& thread : threads_)
            thread.join();
    }
    [[nodiscard]] GraphExecutor executor() noexcept {
        return {this,
                [](void* raw, GraphExecutor::Task task, void* context, std::size_t count) noexcept {
                    auto& self = *static_cast<SpinningTeam*>(raw);
                    self.task_ = task;
                    self.context_ = context;
                    self.count_ = count;
                    self.working_.store(self.threads_.size(), std::memory_order_relaxed);
                    self.round_.fetch_add(1, std::memory_order_release);
                    task(context, 0);
                    while (self.working_.load(std::memory_order_acquire))
                        pause();
                },
                threads_.size() + 1};
    }

  private:
    static void pause() noexcept {
#if defined(_M_X64) || defined(_M_IX86) || defined(__SSE2__)
        _mm_pause();
#else
        std::this_thread::yield();
#endif
    }
    std::vector<std::thread> threads_;
    GraphExecutor::Task task_ = nullptr;
    void* context_ = nullptr;
    std::size_t count_ = 0;
    bool stop_ = false;
    std::atomic<std::uint32_t> round_{0};
    std::atomic<std::size_t> working_{0};
};
// A processor of a known weight: that many second-order sections on each channel.
struct Sections {
    PreparedBiquad<float> coefficients;
    std::vector<BiquadCell<float>> cells;
    static Status process(void* raw, std::span<const AudioBlock<const float>> in,
                          std::span<AudioBlock<float>> out) noexcept {
        auto& self = *static_cast<Sections*>(raw);
        const auto perChannel = self.cells.size() / 2;
        for (std::size_t ch = 0; ch < 2; ++ch) {
            const auto samples = out[0].channel(ch);
            std::copy_n(in[0].channel(ch).data(), samples.size(), samples.data());
            for (std::size_t s = 0; s < perChannel; ++s) {
                const auto coefficients = self.coefficients;
                auto cell = self.cells[ch * perChannel + s];
                for (auto& sample : samples)
                    sample = cell.next(coefficients, sample);
                self.cells[ch * perChannel + s] = cell;
            }
        }
        return Status::ok;
    }
};
// 300 tracks of three processors, 16 groups, 4 effects fed by every track, one master.
struct Session {
    static constexpr std::uint32_t tracks = 300, groups = 16, effects = 4;
    std::deque<Sections> units;
    std::vector<DspNode<float>> nodes;
    std::vector<DspConnection> connections;
    std::vector<DspBus> stereo{{0, 2}};
    explicit Session(std::size_t slowSections) {
        BiquadCoefficients design;
        ok(designPeakingBiquad(48000, 1000, 1, 1, design));
        const auto add = [&](std::size_t sections) {
            auto& unit = units.emplace_back();
            ok(unit.coefficients.setCoefficients(design));
            unit.cells.resize(2 * sections);
            const auto id = static_cast<std::uint32_t>(units.size());
            nodes.push_back({id, &unit, Sections::process, stereo, stereo, {}});
            return id;
        };
        const auto connect = [&](std::uint32_t from, std::uint32_t to, double gain) {
            connections.push_back({from, 0, to, 0, gain});
        };
        std::vector<std::uint32_t> group, effect;
        const auto master = add(8), limiter = add(6);
        connect(master, limiter, 1);
        connect(limiter, graphOutputNode, 1);
        for (std::uint32_t i = 0; i < groups; ++i) {
            const auto first = add(6), second = add(8);
            connect(first, second, 1);
            connect(second, master, 0.1);
            group.push_back(first);
        }
        for (std::uint32_t i = 0; i < effects; ++i) {
            effect.push_back(add(60));
            connect(effect.back(), master, 0.1);
        }
        for (std::uint32_t i = 0; i < tracks; ++i) {
            // One slow processor at the head of a track, such as a long convolution.
            const auto equalizer = add(i == 150 ? std::max<std::size_t>(slowSections, 6) : 6),
                       dynamics = add(4 + i % 5), fader = add(1);
            connect(graphInputNode, equalizer, 1);
            connect(equalizer, dynamics, 1);
            connect(dynamics, fader, 1);
            connect(fader, group[i % groups], 0.1);
            for (const auto id : effect)
                connect(fader, id, 0.02);
        }
    }
};
struct Times {
    double median = 0, high = 0;
};
Times measure(const Session& session, std::size_t block, const GraphExecutor& executor) {
    GraphOptions options;
    options.limits.nodes = 4096;
    options.executor = executor;
    MultiBusGraph<float> graph;
    ok(graph.prepare({48000, block, 2}, session.stereo, session.stereo, session.nodes,
                     session.connections, options));
    AudioBuffer<float> audio, result;
    ok(audio.resize(2, block));
    ok(result.resize(2, block));
    std::minstd_rand random(1);
    for (std::size_t ch = 0; ch < 2; ++ch)
        for (auto& sample : audio.block().channel(ch))
            sample = static_cast<float>(random() % 2001) / 1000 - 1;
    std::array<AudioBlock<const float>, 1> input{audio.block()};
    std::array<AudioBlock<float>, 1> output{result.block()};
    std::vector<double> times;
    const std::size_t blocks = 40000 / block + 100;
    for (std::size_t i = 0; i < blocks; ++i) {
        const auto start = std::chrono::steady_clock::now();
        ok(graph.process(input, output));
        const std::chrono::duration<double, std::micro> time =
            std::chrono::steady_clock::now() - start;
        if (i >= blocks / 10)
            times.push_back(time.count());
    }
    std::sort(times.begin(), times.end());
    return {times[times.size() / 2], times[times.size() * 99 / 100]};
}
} // namespace
// Arguments: the only block size to measure, or 0 for all; the most threads of a team, which
// should not exceed the cores that the process may use.
int main(int argc, char** argv) {
    const std::size_t only = argc > 1 ? std::size_t(std::atoi(argv[1])) : 0,
                      most = argc > 2 ? std::size_t(std::atoi(argv[2])) : 12;
    std::printf("scenario,block,executor,threads,median_us,p99_us,speedup\n");
    // The slow processor takes about a sixth of the whole session.
    for (const std::size_t slow : {0, 1000}) {
        const Session session(slow);
        for (const std::size_t block : {64, 128, 512}) {
            if (only && only != block)
                continue;
            const char* name = slow ? "slow-node" : "film";
            const auto alone = measure(session, block, {});
            const auto print = [&](const char* executor, std::size_t threads, const Times& t) {
                std::printf("%s,%zu,%s,%zu,%.1f,%.1f,%.2f\n", name, block, executor, threads,
                            t.median, t.high, alone.median / t.median);
                std::fflush(stdout);
            };
            print("none", 1, alone);
            for (const std::size_t threads : {1, 2, 4, 6, 8, 12}) {
                if (threads > most)
                    break;
                SpinningTeam team(threads);
                print("spinning", threads, measure(session, block, team.executor()));
            }
            Team sleeping(std::min<std::size_t>(8, most));
            print("sleeping", std::min<std::size_t>(8, most),
                  measure(session, block, sleeping.executor()));
        }
    }
}
