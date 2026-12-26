#pragma once
#include "cydsp/control/Parameters.h"
#include "cydsp/core/AudioBlock.h"
#include "cydsp/core/Cpu.h"
#include <cstdint>
#include <memory>
namespace cydsp {
inline constexpr std::uint32_t graphInputNode = 0, graphOutputNode = 0xffffffffu;
struct DspBus {
    std::uint32_t id = 0;
    std::size_t channels = 2;
};
struct DspConnection {
    std::uint32_t sourceNode = graphInputNode, sourceBus = 0, destinationNode = graphOutputNode,
                  destinationBus = 0;
    double gain = 1;
};
template <Sample T> struct DspNode {
    using Process = Status (*)(void*, std::span<const AudioBlock<const T>> inputs,
                               std::span<AudioBlock<T>> outputs) noexcept;
    std::uint32_t id = 1;
    void* context = nullptr;
    Process process = nullptr;
    std::span<const DspBus> inputs, outputs;
    DspTiming timing;
    void (*reset)(void*) noexcept = nullptr;
    // The bypass the node starts with; setBypassed changes it while the graph plays.
    bool bypassed = false;
};
// The threads of the host. run starts task(taskContext, 0) to task(taskContext, count - 1), in
// any order and on any thread, the caller's included, and returns when all of them have. Nothing
// is assumed about how many run together: a run that calls them one after the other is valid.
// What the caller wrote before run must be visible to the tasks, and what they wrote to the
// caller afterwards. A task that waits for another node spins; it never sleeps nor allocates.
struct GraphExecutor {
    using Task = void (*)(void* taskContext, std::size_t index) noexcept;
    void* context = nullptr;
    void (*run)(void* context, Task, void* taskContext, std::size_t count) noexcept = nullptr;
    // Most tasks started for a block: the threads of the team, the caller included.
    std::size_t workers = 1;
};
// The largest graph that prepare accepts. The limits stop a corrupted description before it
// takes the memory of the machine; they reserve nothing.
struct GraphLimits {
    std::size_t nodes = 256, connections = 4096;
    // For each side of a node and of the graph. A bus has at most 64 channels.
    std::size_t buses = 32, channels = 256;
    // Samples held by the buses and by the delays that align the paths.
    std::uint64_t samples = std::uint64_t{1} << 27;
};
struct GraphOptions {
    GraphLimits limits;
    // Without run, the nodes are processed one after the other on the calling thread.
    GraphExecutor executor;
    CpuBackend backend = CpuBackend::automatic;
};
// Prepared DAG with typed bus widths and fixed node timings. Sources, callback
// contexts and callback code are borrowed; topology and bus definitions are copied.
// All input buses (including sidechains) align at each node. All external outputs
// align to the graph's slowest path. Callback errors silence external outputs;
// already executed node states cannot be rolled back.
// With an executor, independent nodes run together and the context of a node must not be shared
// with another one. The samples and the returned status are those of a graph without executor,
// whatever the threads; after a failed callback, the nodes placed later may have run or not.
template <Sample T> class MultiBusGraph {
  public:
    MultiBusGraph();
    ~MultiBusGraph();
    MultiBusGraph(MultiBusGraph&&) noexcept;
    MultiBusGraph& operator=(MultiBusGraph&&) noexcept;
    [[nodiscard]] Status prepare(const ProcessSpec&, std::span<const DspBus> inputs,
                                 std::span<const DspBus> outputs, std::span<const DspNode<T>>,
                                 std::span<const DspConnection>,
                                 CpuBackend = CpuBackend::automatic) noexcept;
    [[nodiscard]] Status prepare(const ProcessSpec&, std::span<const DspBus> inputs,
                                 std::span<const DspBus> outputs, std::span<const DspNode<T>>,
                                 std::span<const DspConnection>, const GraphOptions&) noexcept;
    [[nodiscard]] Status process(std::span<const AudioBlock<const T>> inputs,
                                 std::span<AudioBlock<T>> outputs) noexcept;
    // Processing owner only, between blocks: leads the gain of the connection between these
    // endpoints to connection.gain in a straight line. The same request can be repeated on every
    // block. invalid_argument without such a connection, ambiguous when several have the same
    // endpoints.
    [[nodiscard]] Status setGain(const DspConnection& connection,
                                 std::size_t rampFrames = 64) noexcept;
    [[nodiscard]] Status setBypassed(std::uint32_t node, bool bypassed,
                                     std::size_t fadeFrames = 64) noexcept;
    void reset() noexcept;
    [[nodiscard]] DspTiming timing() const noexcept;
    [[nodiscard]] std::span<const DspBus> inputBuses() const noexcept;
    [[nodiscard]] std::span<const DspBus> outputBuses() const noexcept;
    [[nodiscard]] ProcessSpec specification() const noexcept;
    [[nodiscard]] bool prepared() const noexcept;

  private:
    struct State;
    std::unique_ptr<State> state_;
};
// To rewire a graph whose nodes stay the same, use LiveGraph. This class is for two graphs with
// different processors, such as two qualities.
// Two retained prepared graphs, no graph destruction during processing. Stage is
// non-real-time and owner-serialized; startTransition/process/reset retain storage.
// A fixed latency budget aligns both graphs, also outside transitions. A staged
// graph receives live input during warmup before the fade begins.
template <Sample T> class GraphTransition {
  public:
    GraphTransition();
    ~GraphTransition();
    GraphTransition(GraphTransition&&) noexcept;
    GraphTransition& operator=(GraphTransition&&) noexcept;
    [[nodiscard]] Status prepare(const ProcessSpec&, std::span<const DspBus> inputs,
                                 std::span<const DspBus> outputs, std::size_t latencyBudgetFrames,
                                 CpuBackend = CpuBackend::automatic) noexcept;
    [[nodiscard]] Status setInitial(MultiBusGraph<T>&&) noexcept;
    [[nodiscard]] Status stage(MultiBusGraph<T>&&) noexcept;
    [[nodiscard]] Status startTransition(std::size_t fadeFrames,
                                         std::size_t extraWarmupFrames = 0) noexcept;
    [[nodiscard]] Status process(std::span<const AudioBlock<const T>>,
                                 std::span<AudioBlock<T>>) noexcept;
    void reset() noexcept;
    [[nodiscard]] std::size_t latencyFrames() const noexcept;
    [[nodiscard]] std::size_t transitionRemainingFrames() const noexcept;
    [[nodiscard]] std::size_t warmupRemainingFrames() const noexcept;

  private:
    struct State;
    std::unique_ptr<State> state_;
};
extern template class MultiBusGraph<float>;
extern template class MultiBusGraph<double>;
extern template class GraphTransition<float>;
extern template class GraphTransition<double>;
} // namespace cydsp
