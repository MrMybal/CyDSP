#include <CyInsightLib/Macros.hpp>
#if CYINSIGHTLIB_ENABLED
#include <CyInsightLib/Trace.hpp>
#endif
#include <cydsp/CyDSP.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cfenv>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

// Reuse CyDSP's existing thread-local new/delete audit, including aligned forms.
void assertNoRealtimeAllocations(void (*)(void*) noexcept, void*);
#if CYDSP_INSIGHT_HAS_TRACKS
#include "ExtendedScopes.h"
#endif

namespace cydsp::insight_validation {
CYI_COUNTER_DEFINE(blocks, "CyDSP.validation.blocks", "blocks");
CYI_VALUE_DEFINE(blockFrames, "CyDSP.validation.frames", "frames", UInt64);
constexpr std::size_t frames = 256, iterations = 64;
void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
void ok(Status status) {
    require(status == Status::ok, "audio processing failed");
}

template <class T> struct Chain {
    AudioBuffer<T> input, work, stretched;
    std::array<std::complex<T>, frames / 2 + 1> spectrum{};
    std::array<T, frames> restored{};
    Gain<T> gain;
    Biquad<T> biquad;
    RealFft<T> fft;
    TimeStretch<T> stretch;
    Status status = Status::ok;

    Chain() {
        const ProcessSpec spec{48000, frames, 2};
        ok(input.resize(2, frames));
        ok(work.resize(2, frames));
        ok(stretched.resize(2, frames));
        for (std::size_t ch = 0; ch < 2; ++ch)
            for (std::size_t i = 0; i < frames; ++i)
                input.block().channel(ch)[i] = T(static_cast<int>((i + ch * 7) % 31) - 15) / T{32};
        ok(gain.prepare(spec));
        ok(gain.setGain(T{0.5}));
        ok(biquad.prepare(spec));
        ok(biquad.setCoefficients({0.5, 0.125, 0.0625, -0.25, 0.125}));
        ok(fft.prepare(frames));
        ok(stretch.prepare(spec, frames, true));
    }
    static void callback(void* context) noexcept {
        auto& self = *static_cast<Chain*>(context);
        CYI_SCOPE("CyDSP.Host.block");
        self.status = self.gain.process(self.input.block(), self.work.block());
        if (self.status == Status::ok)
            self.status = self.biquad.process(self.work.block(), self.work.block());
        if (self.status == Status::ok)
            self.status = self.fft.forward(self.work.block().channel(0), self.spectrum);
        if (self.status == Status::ok)
            self.status = self.fft.inverse(self.spectrum, self.restored);
        if (self.status == Status::ok)
            self.status = self.stretch.process(self.work.block(), self.stretched.block());
        CYI_COUNTER_ADD(blocks, 1);
        CYI_VALUE_SET(blockFrames, frames);
    }
    static void reset(void* context) noexcept {
        auto& self = *static_cast<Chain*>(context);
        self.gain.reset();
        self.biquad.reset();
        self.fft.reset();
        self.stretch.reset();
    }
    void verify() const {
        ok(status);
        const auto tolerance = std::same_as<T, float> ? 1e-6 : 1e-12;
        for (std::size_t i = 0; i < frames; ++i)
            require(std::abs(static_cast<double>(restored[i] - work.block().channel(0)[i])) < tolerance,
                    "FFT roundtrip changed the audio");
        for (std::size_t ch = 0; ch < 2; ++ch)
            for (const auto sample : stretched.block().channel(ch))
                require(std::isfinite(sample), "non-finite stretched audio");
    }
};

struct Timing { std::int64_t median, p95; };
template <class T, class Collect>
Timing runChain(Chain<T>& chain, std::uint64_t firstFrame, Collect collect, std::ofstream* audio = nullptr) {
    std::array<std::int64_t, iterations> elapsed{};
    for (std::size_t i = 0; i < iterations; ++i) {
        CYI_FRAME_BEGIN(firstFrame + i);
        const auto rounding = std::fegetround();
        const auto begin = std::chrono::steady_clock::now();
        assertNoRealtimeAllocations(Chain<T>::callback, &chain);
        elapsed[i] = std::chrono::duration_cast<std::chrono::nanoseconds>(
                         std::chrono::steady_clock::now() - begin).count();
        require(std::fegetround() == rounding, "processing changed the rounding mode");
        CYI_FRAME_END();
        chain.verify();
        if (audio) {
            for (std::size_t ch = 0; ch < 2; ++ch) {
                const auto work = chain.work.block().channel(ch);
                const auto stretched = chain.stretched.block().channel(ch);
                audio->write(reinterpret_cast<const char*>(work.data()), work.size_bytes());
                audio->write(reinterpret_cast<const char*>(stretched.data()), stretched.size_bytes());
            }
            audio->write(reinterpret_cast<const char*>(chain.restored.data()), sizeof(chain.restored));
        }
        collect(); // Collection, snapshots and file I/O stay outside the measured callback.
    }
    assertNoRealtimeAllocations(Chain<T>::reset, &chain);
    std::sort(elapsed.begin(), elapsed.end());
    return {elapsed[iterations / 2], elapsed[iterations * 95 / 100]};
}

#if CYINSIGHTLIB_ENABLED
cyi::Config config() {
    cyi::Config result;
    result.max_threads = 4;
    result.events_per_thread = 4096;
    result.history_frames = iterations * 2;
    result.background_thread = false;
    return result;
}
void start(cyi::Session& session, const cyi::Config& settings) {
    std::string error;
    if (!session.Start(settings, error))
        throw std::runtime_error("session start failed: " + error);
}
std::uint64_t scopeCount(const cyi::Snapshot& snapshot, const char* name) {
    std::uint64_t count = 0;
    for (const auto& scope : snapshot.latest_scopes)
        if (scope.name == name)
            count += scope.count;
    return count;
}
void complete(const cyi::Snapshot& snapshot) {
    require(snapshot.error.empty(), "collector reported an error");
#if CYDSP_INSIGHT_HAS_TRACKS
    require(snapshot.scope_errors == 0, "collector reported malformed scopes");
#endif
    require(snapshot.events > 0 && snapshot.dropped == 0 && snapshot.oversized == 0 &&
                snapshot.live_dropped == 0 && snapshot.history_misses == 0,
            "normal capture lost events");
    for (const auto* name : {"CyDSP.Host.block", "CyDSP.Gain.process", "CyDSP.Biquad.process",
                             "CyDSP.RealFft.forward", "CyDSP.RealFft.inverse", "CyDSP.TimeStretch.process"})
        require(scopeCount(snapshot, name) == iterations * 2, "missing application/library scopes");
    require(snapshot.frames.size() == iterations * 2, "missing audio frames");
    for (const auto& frame : snapshot.frames)
        require(frame.complete && frame.end_ns >= frame.begin_ns, "incomplete audio frame");
    bool counter = false, size = false;
    for (const auto& value : snapshot.values) {
        if (value.name == "CyDSP.validation.blocks")
            counter = value.value.AsSigned() == iterations * 2;
        if (value.name == "CyDSP.validation.frames")
            size = value.value.AsUnsigned() == frames;
    }
    require(counter && size && snapshot.pending_metrics == 0, "incorrect collected metrics");
}
struct Capture : cyi::TraceVisitor {
    std::map<std::uint64_t, std::string> sites;
    std::vector<cyi::TraceEvent> scopes;
    void Site(const cyi::SiteInfo& site) override { sites[site.id] = site.name; }
    void Event(const cyi::TraceEvent& event) override {
        if (event.kind == cyi::Kind::Scope)
            scopes.push_back(event);
    }
};
void verifyFile() {
    Capture capture;
    cyi::TraceSummary summary;
    std::string error;
    require(cyi::ReadTrace("integration.cytrace", capture, summary, error, false), "trace cannot be read");
    require(summary.complete && summary.dropped == 0 && summary.warning.empty(), "incomplete trace file");
    std::map<std::pair<std::uint32_t, std::uint64_t>, const cyi::TraceEvent*> roots;
    for (const auto& event : capture.scopes)
        if (capture.sites.at(event.site) == "CyDSP.Host.block")
            roots[{event.thread, event.scope}] = &event;
    require(roots.size() == iterations * 2, "missing host roots in trace file");
    std::size_t children = 0;
    for (const auto& event : capture.scopes) {
        if (!event.parent)
            continue; // Preparation/reset scopes are outside Host.block.
        const auto found = roots.find({event.thread, event.parent});
        if (found == roots.end())
            continue; // Nested FFT preparation inside TimeStretch preparation.
        const auto& parent = *found->second;
        require(event.frame == parent.frame && event.depth == parent.depth + 1 &&
                    event.timestamp_ns >= parent.timestamp_ns && event.end_ns <= parent.end_ns,
                "library scope escaped its application parent");
        ++children;
    }
    require(children == iterations * 2 * 5, "incorrect cross-library hierarchy");
}
struct Losses { std::uint64_t ring, threads; };
Losses stress() {
    cyi::Session session;
    auto settings = config();
    settings.background_thread = true;
    start(session, settings);
    Chain<float> a;
    Chain<double> b;
    std::atomic<unsigned> finished{0};
    std::atomic<bool> valid{true};
    auto worker = [&](auto& chain) {
        // First producer event on this thread is inside the allocation audit.
        try {
            for (std::size_t i = 0; i < iterations; ++i) {
                assertNoRealtimeAllocations(std::remove_reference_t<decltype(chain)>::callback, &chain);
                chain.verify();
            }
            assertNoRealtimeAllocations(std::remove_reference_t<decltype(chain)>::reset, &chain);
        } catch (...) {
            valid.store(false);
        }
        ++finished;
    };
    std::jthread first([&] { worker(a); });
    std::jthread second([&] { worker(b); });
    while (finished.load() != 2) {
        require(session.Read().error.empty(), "concurrent snapshot failed");
        std::this_thread::yield();
    }
    first.join();
    second.join();
    session.Stop();
    const auto concurrent = session.Read();
    require(valid.load() && concurrent.dropped == 0 && concurrent.error.empty() &&
                scopeCount(concurrent, "CyDSP.Host.block") == iterations * 2,
            "concurrent producers failed");

    settings.background_thread = false;
    settings.events_per_thread = 2;
    start(session, settings); // Same Session, new generation and thread registrations.
    runChain(a, 0, [] {});
    session.Stop();
    const auto ringLoss = session.Read().dropped;
    require(ringLoss > 0, "ring saturation did not report dropped events");

    settings = config();
    settings.max_threads = 1;
    start(session, settings);
    CYI_THREAD_NAME("Control"); // Exhaust the single available thread slot.
    std::jthread exhausted([&] { worker(a); });
    exhausted.join();
    session.Stop();
    const auto threadLoss = session.Read().dropped;
    require(valid.load() && threadLoss > 0, "thread capacity loss was not reported");

    std::ofstream("not-a-directory").put('x');
    settings = config();
    settings.file = "not-a-directory/capture.cytrace";
    std::string error;
    require(!session.Start(settings, error) && !error.empty(), "invalid trace path was accepted");
    // Audio must still work when tracing fails or is stopped.
    runChain(a, 0, [] {});
    start(session, config());
    cyi::Session competing;
    require(!competing.Start(config(), error) && !error.empty(), "two sessions acquired one runtime");
    assertNoRealtimeAllocations(Chain<float>::callback, &a);
    session.Stop();
    require(scopeCount(session.Read(), "CyDSP.Host.block") == 1, "session restart lost its producer");
    return {ringLoss, threadLoss};
}
#endif

int run() {
    std::ofstream audio("samples.bin", std::ios::binary);
    require(audio.good(), "cannot create audio comparison artifact");
#if CYINSIGHTLIB_ENABLED
    cyi::Session session;
    auto settings = config();
    settings.file = "integration.cytrace";
    start(session, settings);
    CYI_THREAD_NAME("Audio");
    auto collect = [&] { session.Pump(); };
#else
    int effects = 0;
    CYI_COUNTER_ADD(blocks, ++effects);
    CYI_LOG(Info, "disabled", (++effects, "disabled"));
    CYI_FRAME_BEGIN(++effects);
    require(effects == 0, "disabled macro evaluated its arguments");
    auto collect = [] {};
#endif
    Chain<float> single;
    Chain<double> dual;
    const auto f32 = runChain(single, 0, collect, &audio);
    const auto f64 = runChain(dual, iterations, collect, &audio);
    audio.close();
    require(audio.good(), "audio artifact write failed");
#if CYINSIGHTLIB_ENABLED
    session.Stop();
    complete(session.Read());
    verifyFile();
    const auto inactiveF32 = runChain(single, 0, [] {});
    const auto inactiveF64 = runChain(dual, 0, [] {});
    const auto losses = stress();
#endif
#if CYDSP_INSIGHT_HAS_TRACKS
    extendedScopes(Chain<float>::callback, Chain<float>::reset, &single);
#endif
    std::cout << "{\"enabled\":" << CYINSIGHTLIB_ENABLED
              << ",\"blocks\":" << iterations * 2
              << ",\"framesPerBlock\":" << frames
              << ",\"floatMedianNs\":" << f32.median << ",\"floatP95Ns\":" << f32.p95
              << ",\"doubleMedianNs\":" << f64.median << ",\"doubleP95Ns\":" << f64.p95
              << ",\"extendedScopes\":" << CYDSP_INSIGHT_HAS_TRACKS
#if CYINSIGHTLIB_ENABLED
              << ",\"inactiveFloatMedianNs\":" << inactiveF32.median
              << ",\"inactiveDoubleMedianNs\":" << inactiveF64.median
              << ",\"ringSaturationDropped\":" << losses.ring
              << ",\"threadCapacityDropped\":" << losses.threads
#endif
              << ",\"allocationAudit\":\"passed\"}\n";
    return 0;
}
} // namespace cydsp::insight_validation

int main() {
    try {
        return cydsp::insight_validation::run();
    } catch (const std::exception& error) {
        std::cerr << "FAIL CyInsightLib integration: " << error.what() << '\n';
        return 1;
    }
}
