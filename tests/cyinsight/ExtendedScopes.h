#pragma once
#include <CyInsightLib/Macros.hpp>
#include <exception>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#if CYINSIGHTLIB_ENABLED
#include <CyInsightLib/Trace.hpp>
#endif

namespace cydsp::insight_validation {
inline void extendedRequire(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

#if CYINSIGHTLIB_ENABLED
struct ExtendedWork {
    void (*process)(void*) noexcept;
    void (*reset)(void*) noexcept;
    void* audio;
    cyi::Track* track;
    const cyi::Site* site;
    cyi::ScopeToken token{};
    bool entered = false;
    static void begin(void* context) noexcept {
        auto& self = *static_cast<ExtendedWork*>(context);
        self.entered = cyi::TrackEnter(self.track);
        if (!self.entered)
            return;
        self.token = cyi::ScopeBegin(self.site);
        self.process(self.audio);
        cyi::TrackLeave(self.track);
    }
    static void resume(void* context) noexcept {
        auto& self = *static_cast<ExtendedWork*>(context);
        self.entered = cyi::TrackEnter(self.track);
        if (!self.entered)
            return;
        self.process(self.audio);
        self.reset(self.audio);
        cyi::ScopeEnd(self.token);
        cyi::TrackLeave(self.track);
    }
};
struct ExtendedCapture : cyi::TraceVisitor {
    std::vector<cyi::TrackInfo> tracks;
    std::vector<cyi::TraceEvent> scopes, runs;
    void Track(const cyi::TrackInfo& value) override { tracks.push_back(value); }
    void Event(const cyi::TraceEvent& value) override {
        if (value.kind == cyi::Kind::Scope)
            scopes.push_back(value);
        if (value.kind == cyi::Kind::TrackRun)
            runs.push_back(value);
    }
};
inline void extendedScopes(void (*process)(void*) noexcept, void (*reset)(void*) noexcept, void* audio) {
    // Both operations may allocate/lock: create the site and track on control.
    const cyi::Site* site = nullptr;
    {
        const std::string transientName = "CyDSP.Host.logical";
        site = cyi::MakeSite(transientName, __FILE__, 1, "CyDSP.validation");
    }
    extendedRequire(site && site == cyi::MakeSite("CyDSP.Host.logical", __FILE__, 1, "CyDSP.validation"),
                    "dynamic site was not copied/deduplicated");
    std::unique_ptr<cyi::Track, decltype(&cyi::TrackDestroy)> track(
        cyi::TrackCreate("CyDSP.logical-work"), &cyi::TrackDestroy);
    extendedRequire(track != nullptr, "cannot prepare logical track");
    cyi::Session session;
    cyi::Config settings;
    settings.file = "extended.cytrace";
    settings.background_thread = false;
    settings.max_threads = 4;
    settings.events_per_thread = 512;
    std::string error;
    extendedRequire(session.Start(settings, error), "cannot start extended scope capture");
    ExtendedWork work{process, reset, audio, track.get(), site};
    std::exception_ptr failure;
    auto audited = [&](auto callback) {
        try {
            assertNoRealtimeAllocations(callback, &work);
        } catch (...) {
            failure = std::current_exception();
        }
    };
    std::jthread first([&] { audited(ExtendedWork::begin); });
    first.join();
    if (failure)
        std::rethrow_exception(failure);
    extendedRequire(work.entered && work.token.identity != 0, "explicit scope did not open on its track");
    std::jthread second([&] { audited(ExtendedWork::resume); });
    second.join();
    if (failure)
        std::rethrow_exception(failure);
    extendedRequire(work.entered, "track could not resume on a different thread");
    session.Pump();
    const auto snapshot = session.Read();
    extendedRequire(snapshot.error.empty() && snapshot.scope_errors == 0 && snapshot.dropped == 0 &&
                        snapshot.live_dropped == 0 && snapshot.tracks.size() == 1,
                    "extended collection lost events or reported scope misuse");
    const auto& logical = snapshot.tracks.front();
    extendedRequire(logical.name == "CyDSP.logical-work" && logical.runs == 2,
                    "logical track did not retain both worker runs");
    std::size_t hostBlocks = 0, roots = 0;
    for (const auto& scope : snapshot.latest_scopes) {
        extendedRequire(scope.track == logical.track, "native CyDSP scope escaped the logical track");
        if (scope.name == "CyDSP.Host.logical") {
            extendedRequire(scope.category == "CyDSP.validation" && scope.count == 1 &&
                                scope.suspended_total_ns <= scope.total_ns,
                            "dynamic scope category/duration is incorrect");
            ++roots;
        }
        if (scope.name == "CyDSP.Host.block")
            hostBlocks += scope.count;
    }
    extendedRequire(roots == 1 && hostBlocks == 2, "logical scope did not contain both audio callbacks");
    session.Stop();
    ExtendedCapture capture;
    cyi::TraceSummary summary;
    extendedRequire(cyi::ReadTrace(settings.file, capture, summary, error, false), "extended trace cannot be read");
    extendedRequire(summary.complete && summary.dropped == 0 && summary.scope_errors == 0 &&
                        summary.version_minor >= 1 && capture.tracks.size() == 1 && capture.runs.size() == 2,
                    "extended file metadata/events are incomplete");
    std::set<std::uint32_t> workers;
    for (const auto& run : capture.runs) {
        extendedRequire(run.track == logical.track, "track run references the wrong logical track");
        workers.insert(run.thread);
    }
    extendedRequire(workers.size() == 2, "logical work was not captured on two producer threads");
    std::size_t children = 0;
    for (const auto& scope : capture.scopes) {
        extendedRequire(scope.track == logical.track && scope.suspended_ns <= scope.end_ns - scope.timestamp_ns,
                        "invalid logical scope timing/association");
        if (scope.parent == work.token.identity && scope.depth == 1)
            ++children;
    }
    // Two Host.block scopes and Gain/Biquad/TimeStretch resets on the resumed worker.
    extendedRequire(children == 5, "native scopes lost their explicit parent across worker migration");
}
#else
inline void extendedScopes(void (*)(void*) noexcept, void (*)(void*) noexcept, void*) {
    assertNoRealtimeAllocations([](void*) noexcept {
        const auto* site = cyi::MakeSite("compiled out", __FILE__, 1, "CyDSP.validation");
        auto* track = cyi::TrackCreate("compiled out");
        const auto token = cyi::ScopeBegin(site);
        const bool entered = cyi::TrackEnter(track);
        cyi::ScopeEnd(token);
        cyi::TrackLeave(track);
        cyi::TrackDestroy(track);
        if (site || track || entered)
            std::terminate();
    }, nullptr);
}
#endif
} // namespace cydsp::insight_validation
