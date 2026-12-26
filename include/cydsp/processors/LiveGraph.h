#pragma once
#include "cydsp/processors/MultiBusGraph.h"
namespace cydsp {
struct LiveGraphConfig {
    GraphOptions graph;
    // The crossfade from the wiring before to the new one.
    double fadeSeconds = 0.020;
    // The fade-out of the wiring before, when the two would form a loop together.
    double closeSeconds = 0.008;
    // How long a new node runs unheard before the crossfade, on top of its latency; and the
    // fade-in of what enters it, so that its memory does not start with a jump.
    double settleSeconds = 0.010, openSeconds = 0.003;
};
// The audio of one external bus, by the id of the bus.
template <Sample T> struct LiveGraphInput {
    std::uint32_t bus = 0;
    AudioBlock<const T> audio;
};
template <Sample T> struct LiveGraphOutput {
    std::uint32_t bus = 0;
    AudioBlock<T> audio;
};
// A MultiBusGraph whose nodes, connections and external buses change while it plays.
//
// A version is a whole description, prepared and published by a control thread while the audio
// thread plays the one before. A node with the id, the context and the buses of a node that
// plays goes on: it is processed exactly once per block and never reset. Only the connections
// change: those that go fade out, those that come fade in, the others play on. A new node first
// runs unheard until its latency and the new alignment delays are filled, so the sound has no
// hole. A connection whose alignment delay changes goes from the one to the other in the same
// crossfade.
//
// The wiring before closes ahead of the opening of the new one, with a short silence of what
// changes, when they cannot run together: they would form a loop, or a context moves to a node
// with another id or other buses, since a context is never processed twice in a block.
//
// A version published during a change waits for its end; a newer one takes its place. Once a
// change is over, the graph plays as the same graph prepared directly.
//
// Three kinds of call, each serialized by the host:
//   - prepare, move and destruction: nothing else runs;
//   - publish and the queries under it: one control thread, during playback;
//   - process, setGain, setBypassed, reset: the audio thread. No allocation, no lock.
template <Sample T> class LiveGraph {
  public:
    LiveGraph();
    ~LiveGraph();
    LiveGraph(LiveGraph&&) noexcept;
    LiveGraph& operator=(LiveGraph&&) noexcept;
    // Forgets every version. The first one published afterwards plays from its first sample.
    [[nodiscard]] Status prepare(const ProcessSpec&, const LiveGraphConfig& = {}) noexcept;

    // The rules of MultiBusGraph::prepare, and two connections cannot have the same endpoints.
    // Without a context, the callback identifies the node. The version sets every gain and
    // bypass: only setGain and setBypassed calls made after its publication win over it.
    // After a refusal, the versions published before go on.
    [[nodiscard]] Status publish(std::span<const DspBus> inputs, std::span<const DspBus> outputs,
                                 std::span<const DspNode<T>>,
                                 std::span<const DspConnection>) noexcept;
    // Counts the publications, from 1.
    [[nodiscard]] std::uint64_t publishedRevision() const noexcept;
    // The version heard alone. Once it reaches the revision of a publication, the contexts that
    // this version does not have are no longer called and can be destroyed. It only moves while
    // blocks are processed, or on reset.
    [[nodiscard]] std::uint64_t settledRevision() const noexcept;
    // Of the last version published.
    [[nodiscard]] DspTiming timing() const noexcept;

    // External buses go by id, since they change while blocks are on their way. A bus without
    // block receives silence or is not heard; a block for an unknown bus is ignored or cleared;
    // when the widths differ, the first channels are used and the others are silent. For a clean
    // change, keep giving the old and the new buses until the version is settled.
    // All blocks have the same frames and there is at least one output. An input can share the
    // memory of an output, two outputs cannot.
    [[nodiscard]] Status process(std::span<const LiveGraphInput<T>> inputs,
                                 std::span<const LiveGraphOutput<T>> outputs) noexcept;
    // As for MultiBusGraph, on the version that plays: a connection or a node just published is
    // unknown until its change begins.
    [[nodiscard]] Status setGain(const DspConnection& connection,
                                 std::size_t rampFrames = 64) noexcept;
    [[nodiscard]] Status setBypassed(std::uint32_t node, bool bypassed,
                                     std::size_t fadeFrames = 64) noexcept;
    // Goes to the last version at once, then clears the delays and resets its nodes.
    void reset() noexcept;

  private:
    struct State;
    std::unique_ptr<State> state_;
};
extern template class LiveGraph<float>;
extern template class LiveGraph<double>;
} // namespace cydsp
