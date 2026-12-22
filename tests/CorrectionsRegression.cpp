#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cydsp/CyDSP.h>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>
void runRealtimeAudit(void (*)(void*) noexcept, void*);
// One case per defect corrected after 0.4.7. Each fails on the 0.4.7 library, except the
// double precision hum notch (always deep enough) and the wavetable phase, whose read past the
// end only shows under AddressSanitizer.
namespace {
using namespace cydsp;
constexpr double tau = 2 * std::numbers::pi;
void require(bool value, const char* why) {
    if (!value)
        throw std::runtime_error(why);
}
void ok(Status status) {
    require(status == Status::ok, "corrections status");
}
double decibels(double gain) {
    return 20 * std::log10(std::max(1e-30, gain));
}
template <class T> struct Block {
    AudioBuffer<T> buffer;
    Block(std::size_t channels, std::size_t frames, T value = T{}) {
        ok(buffer.resize(channels, frames));
        fill(value);
    }
    void fill(T value) {
        for (std::size_t ch = 0; ch < buffer.block().channels(); ++ch)
            std::fill(buffer.block().channel(ch).begin(), buffer.block().channel(ch).end(), value);
    }
    template <class F> void generate(std::size_t first, F f) {
        for (std::size_t ch = 0; ch < buffer.block().channels(); ++ch)
            for (std::size_t i = 0; i < buffer.block().frames(); ++i)
                buffer.block().channel(ch)[i] = T(f(first + i));
    }
    AudioBlock<T> view() {
        return buffer.block();
    }
    double peak(std::size_t ch = 0) {
        double value = 0;
        for (const T sample : buffer.block().channel(ch))
            value = std::max(value, std::abs(double(sample)));
        return value;
    }
};
// Amplitude of the component at `cyclesPerFrame` in a window holding whole periods.
double amplitude(const std::vector<double>& x, double cyclesPerFrame) {
    std::complex<double> sum{};
    for (std::size_t i = 0; i < x.size(); ++i)
        sum += x[i] * std::polar(1., -tau * std::fmod(cyclesPerFrame * double(i), 1.));
    return 2 * std::abs(sum) / double(x.size());
}

void adsrParametersKeepStageProgress() {
    // A host sends the same parameters on every block.
    Adsr repeated, reference;
    const AdsrParameters p{.05, .05, .5, .1};
    for (auto* envelope : {&repeated, &reference}) {
        ok(envelope->prepare(48000));
        ok(envelope->setParameters(p));
        envelope->noteOn();
    }
    std::array<float, 64> a{}, b{};
    for (int block = 0; block < 400; ++block) {
        if (block == 200) {
            repeated.noteOff();
            reference.noteOff();
        }
        ok(repeated.setParameters(p));
        repeated.process(a);
        reference.process(b);
        require(a == b, "identical ADSR parameters change nothing");
    }
    require(!repeated.active(), "ADSR release ends under constant automation");
    // Halfway through a 100 ms attack, a 200 ms attack leaves 100 ms to go.
    Adsr edited;
    ok(edited.prepare(48000));
    ok(edited.setParameters({.1, .1, .5, .1}));
    edited.noteOn();
    std::array<float, 2400> half{};
    edited.process(half);
    const double before = edited.value();
    ok(edited.setParameters({.2, .1, .5, .1}));
    std::array<float, 1> one{};
    edited.process(one);
    require(std::abs(double(one[0]) - before) < 1e-3, "ADSR edit is continuous");
    std::array<float, 4700> rest{};
    edited.process(rest);
    require(edited.value() > .95 && edited.value() < 1, "ADSR edit keeps the stage progress");
}
template <class T> void removedEqualizerBand() {
    DynamicEqualizer<T> equalizer;
    ok(equalizer.prepare({48000, 256, 1}, 2));
    const DynamicEqBand band{60, 8, -24, 0, 10, 100, 24};
    ok(equalizer.setBands({&band, 1}));
    Block<T> in(1, 256), out(1, 256);
    for (std::size_t block = 0; block < 100; ++block) {
        in.generate(block * 256, [](std::size_t n) { return .5 * std::sin(tau * n / 800); });
        ok(equalizer.process(in.view(), out.view()));
    }
    ok(equalizer.setBands({}));
    in.fill(T{});
    ok(equalizer.process(in.view(), out.view()));
    ok(equalizer.setBands({&band, 1}));
    ok(equalizer.process(in.view(), out.view()));
    require(out.peak() == 0, "a band added back starts from silence");
}
template <class T> void multibandModeChange() {
    const auto run = [](bool charged) {
        MultibandDynamics<T> processor;
        ok(processor.prepare({48000, 256, 1}, std::array{1000.}));
        DynamicsParameters p;
        p.thresholdDb = -40;
        p.ratio = 20;
        p.attackMs = 1;
        p.releaseMs = 2000;
        for (std::size_t band = 0; band < 2; ++band)
            ok(processor.setBand(band, MultibandMode::compressor, p));
        Block<T> in(1, 256), out(1, 256);
        in.fill(charged ? T(.9) : T(.001));
        for (int block = 0; block < 40; ++block)
            ok(processor.process(in.view(), out.view()));
        for (std::size_t band = 0; band < 2; ++band)
            ok(processor.setBand(band, MultibandMode::bypass, p));
        in.fill(T(.001));
        // Long enough for the crossover itself to forget the loud part.
        for (int block = 0; block < 40; ++block)
            ok(processor.process(in.view(), out.view()));
        for (std::size_t band = 0; band < 2; ++band)
            ok(processor.setBand(band, MultibandMode::compressor, p));
        ok(processor.process(in.view(), out.view()));
        return double(out.view().channel(0)[128]);
    };
    require(std::abs(run(true) / run(false) - 1) < 1e-3,
            "a band processor switched back in has no old gain reduction");
}
void newPitchVoice() {
    PitchEffects<float> effects;
    ok(effects.prepareSpectral({48000, 256, 1}, 2));
    const std::array<HarmonyVoice, 2> voices{{{0, 1, 0, 0}, {7, 1, 0, 0}}};
    ok(effects.setVoices(voices));
    Block<float> in(1, 256), out(1, 256);
    for (std::size_t block = 0; block < 60; ++block) {
        in.generate(block * 256, [](std::size_t n) { return .5 * std::sin(tau * n / 218); });
        ok(effects.process(in.view(), out.view()));
    }
    ok(effects.setVoices(std::span(voices).first(1)));
    in.fill(0);
    for (int block = 0; block < 60; ++block)
        ok(effects.process(in.view(), out.view()));
    ok(effects.setVoices(voices));
    for (int block = 0; block < 30; ++block) {
        ok(effects.process(in.view(), out.view()));
        require(out.peak() < 1e-6, "a voice enabled on silence stays silent");
    }
}
template <class T> void filterValidationAndPrecision() {
    TptFilter<T> filter;
    ok(filter.prepare({48000, 64, 1}));
    require(filter.setParameters(1000, .7, static_cast<TptFilterMode>(200)) ==
                Status::invalid_argument,
            "unknown TPT mode is rejected");
    // Rounded to float, this crossover lost several decibels in its passband.
    LinkwitzRiley<T> crossover;
    ok(crossover.prepare({192000, 512, 1}));
    ok(crossover.setFrequency(20));
    Block<T> in(1, 512, T{1}), low(1, 512), high(1, 512);
    for (int block = 0; block < 192000 / 512; ++block)
        ok(crossover.process(in.view(), low.view(), high.view()));
    require(std::abs(double(low.view().channel(0)[511]) - 1) < 1e-4 && high.peak() < 1e-4,
            "low crossover gain at a high sample rate");
    // The outputs may replace the input.
    LinkwitzRiley<T> separate, replaced;
    for (auto* processor : {&separate, &replaced}) {
        ok(processor->prepare({48000, 512, 1}));
        ok(processor->setFrequency(900));
    }
    in.generate(0, [](std::size_t n) { return .4 * std::sin(.21 * double(n)); });
    ok(separate.process(in.view(), low.view(), high.view()));
    Block<T> other(1, 512);
    ok(replaced.process(in.view(), other.view(), in.view()));
    for (std::size_t i = 0; i < 512; ++i)
        require(in.view().channel(0)[i] == high.view().channel(0)[i] &&
                    other.view().channel(0)[i] == low.view().channel(0)[i],
                "crossover in-place branch");
}
template <class T> void humNotchDepth() {
    // A 50 Hz notch keeps its depth whatever the sample rate and sample type.
    Dehum<T> filter;
    ok(filter.prepare({192000, 512, 1}, 1));
    DehumParameters p;
    p.fundamentalHz = 50;
    p.harmonics = 1;
    p.reductionDb = 60;
    ok(filter.setParameters(p));
    Block<T> in(1, 512), out(1, 512);
    std::vector<double> tail;
    for (std::size_t block = 0; block < 1500; ++block) { // 4 s, about ten time constants
        in.generate(block * 512,
                    [](std::size_t n) { return .5 * std::sin(tau * (n % 3840) / 3840); });
        ok(filter.process(in.view(), out.view()));
        if (block >= 1470)
            for (const T v : out.view().channel(0))
                tail.push_back(v);
    }
    const double gain = decibels(amplitude(tail, 1. / 3840) / .5);
    require(gain < -50 && gain > -70, "hum notch depth at 192 kHz");
}
template <class T> void echoInPlace() {
    EchoCanceller<T> separate, replaced;
    for (auto* processor : {&separate, &replaced})
        ok(processor->prepare({48000, 64, 1}));
    Block<T> far(1, 64), microphone(1, 64), residual(1, 64);
    for (std::size_t block = 0; block < 50; ++block) {
        far.generate(block * 64, [](std::size_t n) { return .3 * std::sin(.13 * double(n)); });
        microphone.generate(block * 64,
                            [](std::size_t n) { return .1 * std::sin(.13 * double(n) - .5); });
        ok(separate.process(far.view(), microphone.view(), residual.view()));
        ok(replaced.process(far.view(), microphone.view(), microphone.view()));
        for (std::size_t i = 0; i < 64; ++i)
            require(microphone.view().channel(0)[i] == residual.view().channel(0)[i],
                    "echo canceller replaces the microphone");
    }
    require(separate.process(far.view(), microphone.view(), far.view()) == Status::partial_overlap,
            "echo canceller keeps the far end apart");
}
void duckingFollowsSampleRate() {
    const auto recovery = [](double rate) {
        DelayEffect<double> effect;
        ok(effect.prepare({rate, 64, 1}, 100));
        DelayEffectParameters p;
        p.delayMs = 10;
        p.duckDb = 24;
        p.feedback = 0;
        p.wet = 1;
        p.dry = 0;
        p.lowPassHz = 10000;
        ok(effect.setParameters(p));
        Block<double> in(1, 64, 1.), out(1, 64);
        for (int block = 0; block < rate / 64; ++block)
            ok(effect.process(in.view(), out.view()));
        in.fill(.1);
        std::size_t frames = 0;
        for (;;) {
            ok(effect.process(in.view(), out.view()));
            for (const double v : out.view().channel(0))
                if (++frames > std::size_t(.011 * rate) && decibels(v / .1) > -12)
                    return double(frames) / rate;
            require(frames < std::size_t(4 * rate), "ducking recovers");
        }
    };
    const double reference = recovery(48000);
    require(std::abs(recovery(192000) / reference - 1) < .02, "ducking time is a duration");
}
template <class T> SampleData<T> sine(double period, std::size_t frames) {
    Block<T> source(1, frames);
    source.generate(0, [&](std::size_t n) { return std::sin(tau * double(n) / period); });
    SampleData<T> data;
    ok(data.prepare(source.view(), 48000));
    return data;
}
template <class T> void sampleLoops() {
    // Beyond the loop, interpolation reads the neighbouring samples, not the loop start.
    auto data = sine<T>(240, 8000);
    const double free = data.value(0, 5000.5, 1, SampleInterpolation::linear);
    ok(data.setLoop(100, 1000));
    require(std::abs(double(data.value(0, 5000.5, 1, SampleInterpolation::linear)) - free) < 1e-6,
            "interpolation outside the loop");
    // A grain wraps after the crossfade instead of jumping back into its beginning.
    auto faded = sine<T>(473.8, 8000);
    ok(faded.setLoop(1000, 5000, 1000));
    Granulator<T> granulator;
    ok(granulator.prepare({48000, 512, 1}, faded));
    GrainParameters grain;
    grain.positionSeconds = 3000. / 48000;
    grain.durationMs = 16384 * 1000. / 48000;
    grain.envelope = GrainEnvelope::rectangular;
    grain.wrap = true;
    grain.interpolation = SampleInterpolation::linear;
    ok(granulator.trigger(grain));
    Block<T> out(1, 512);
    double previous = std::sin(tau * 2999 / 473.8), step = 0;
    for (int block = 0; block < 32; ++block) {
        ok(granulator.process(out.view()));
        for (const T v : out.view().channel(0)) {
            step = std::max(step, std::abs(double(v) - previous));
            previous = v;
        }
    }
    require(step < .03, "a looped grain crosses the seam without a click");
    // A batched grain longer than its looped sample keeps sounding.
    Block<T> constant(1, 2000, T{1});
    SampleData<T> level;
    ok(level.prepare(constant.view(), 48000));
    ok(level.setLoop(0, 2000));
    const std::array<const SampleData<T>*, 1> samples{&level};
    SourceBatch<T> batch;
    ok(batch.prepare({48000, 512, 1}, 1, {}, samples));
    BatchSource source;
    source.kind = BatchSourceKind::grain;
    source.durationFrames = 8192;
    ok(batch.start(0, source));
    for (int block = 0; block < 9; ++block)
        ok(batch.process(out.view()));
    require(std::abs(double(out.view().channel(0)[0]) - 1) < 1e-3, "a batched grain follows loops");
    // Started past the loop, it plays the rest of the sample instead.
    auto tail = sine<T>(240, 8000);
    ok(tail.setLoop(0, 100));
    const std::array<const SampleData<T>*, 1> tails{&tail};
    ok(batch.prepare({48000, 512, 1}, 1, {}, tails));
    source.samplePosition = 200;
    source.durationFrames = 1000;
    ok(batch.start(0, source));
    ok(batch.process(out.view()));
    for (std::size_t i = 100; i < 512; ++i)
        require(std::abs(double(out.view().channel(0)[i]) -
                         std::sin(tau * double(200 + i) / 240) *
                             (.5 - .5 * std::cos(tau * double(i) / 1000))) < 2e-3,
                "a grain started past the loop ignores it");
}
template <class T> void wavetablePhaseLimit() {
    // -1e-17 wraps to 1 after rounding: that phase is the table start, not one past its end.
    std::vector<T> cycle(4096);
    for (std::size_t i = 0; i < cycle.size(); ++i)
        cycle[i] = T(double(i % 7) - 3);
    Wavetable<T> table;
    ok(table.prepare(cycle));
    for (double hz : {1., 20., 200., 2000., 20000.})
        require(table.value(-1e-17, hz, 48000) == table.value(0, hz, 48000),
                "wavetable phase just below zero");
}
template <class T> void removedMode() {
    ModalResonator<T> modal;
    ok(modal.prepare({48000, 512, 1}, 1, 2));
    const std::array<ResonantMode, 2> modes{{{300, 5, 1, 0}, {1000, 5, 1, 0}}};
    ok(modal.setModes(modes));
    Block<T> in(1, 512), out(1, 512);
    in.view().channel(0)[0] = 1;
    ok(modal.process(in.view(), out.view()));
    in.fill(T{});
    ok(modal.setModes({}));
    ok(modal.process(in.view(), out.view()));
    ok(modal.setModes(modes));
    ok(modal.process(in.view(), out.view()));
    require(out.peak() == 0, "a mode added back starts at rest");
}
void waveguideTuning() {
    for (auto model : {WaveguideModel::string, WaveguideModel::tube})
        for (double hz : {220., 440., 880.}) {
            Waveguide<double> guide;
            ok(guide.prepare({48000, 512, 1}));
            WaveguideParameters p;
            p.model = model;
            p.frequencyHz = hz;
            p.decaySeconds = 8;
            ok(guide.setParameters(p));
            guide.pluck(.5, 3);
            Block<double> out(1, 512);
            std::vector<double> sound;
            for (int block = 0; block < 80; ++block) {
                ok(guide.render(out.view()));
                if (block >= 16)
                    for (const double v : out.view().channel(0))
                        sound.push_back(v);
            }
            for (std::size_t i = 0; i < sound.size(); ++i)
                sound[i] *= .5 - .5 * std::cos(tau * double(i) / double(sound.size()));
            double best = 0, found = 0;
            for (double cents = -100; cents <= 100; cents += 1) {
                const double level = amplitude(sound, hz * std::exp2(cents / 1200) / 48000);
                if (level > best) {
                    best = level;
                    found = cents;
                }
            }
            require(std::abs(found) <= 3, "waveguide plays the requested pitch");
        }
}
void hardSyncFraction() {
    // Twelve sync cycles last exactly 463 frames, and no cycle ends on a frame. If the phase
    // restarts at the sync instant, everything in that period is a harmonic of the sync rate.
    constexpr std::size_t period = 463, cycles = 12;
    ModulatedOscillator<double> oscillator;
    ok(oscillator.prepare({48000, period, 1}));
    ModulatedOscillatorParameters p;
    p.waveform = Waveform::sine;
    p.syncHz = 48000. * cycles / period;
    p.frequencyHz = p.syncHz * 1.5;
    ok(oscillator.setParameters(p));
    Block<double> out(1, period);
    for (int block = 0; block < 4; ++block)
        ok(oscillator.process(out.view()));
    const std::vector<double> x(out.view().channel(0).begin(), out.view().channel(0).end());
    double harmonic = 0, other = 0;
    for (std::size_t bin = 1; bin <= period / 2; ++bin) {
        const double level = amplitude(x, double(bin) / double(period));
        (bin % cycles ? other : harmonic) += level * level;
    }
    require(10 * std::log10(other / harmonic) < -60, "hard sync keeps the fractional phase");
}
void spectralPitchLevel() {
    for (double ratio : {.9, 1.1, 1.5}) {
        SpectralPitchShifter<double> shifter;
        ok(shifter.prepare({48000, 512, 1}));
        SpectralPitchParameters p;
        p.ratio = ratio;
        p.preserveFormants = false;
        ok(shifter.setParameters(p));
        Block<double> data(1, 512);
        double energy = 0;
        std::size_t count = 0;
        for (std::size_t block = 0; block < 120; ++block) {
            data.generate(block * 512, [](std::size_t n) {
                double value = 0;
                for (int h = 1; h <= 8; ++h)
                    value += .1 * std::sin(tau * 220 * h * double(n) / 48000 + h);
                return value;
            });
            ok(shifter.process(data.view(), data.view()));
            if (block > 40)
                for (const double v : data.view().channel(0)) {
                    energy += v * v;
                    ++count;
                }
        }
        const double level = 10 * std::log10(energy / double(count) / (8 * .005));
        require(std::abs(level) < 1.3, "spectral pitch keeps the level");
    }
}
struct Tone {
    static Status process(void*, std::span<const AudioBlock<const float>> in,
                          std::span<AudioBlock<float>> out) noexcept {
        for (std::size_t i = 0; i < in[0].frames(); ++i)
            out[0].channel(0)[i] = in[0].channel(0)[i] * 3;
        return Status::ok;
    }
};
void repeatedBypass() {
    const std::array<DspBus, 1> io{{{0, 1}}};
    const std::array<DspNode<float>, 1> nodes{{{1, nullptr, Tone::process, io, io, {}, nullptr}}};
    const std::array<DspConnection, 2> edges{{{0, 0, 1, 0, 1}, {1, 0, graphOutputNode, 0, 1}}};
    MultiBusGraph<float> graph;
    ok(graph.prepare({48000, 32, 1}, io, io, nodes, edges));
    Block<float> in(1, 32, 1.f), out(1, 32);
    const std::array<AudioBlock<const float>, 1> inputs{in.view()};
    std::array<AudioBlock<float>, 1> outputs{out.view()};
    // A host repeats the bypass state on every block, with a fade longer than the block.
    for (int block = 0; block < 4; ++block) {
        ok(graph.setBypassed(1, true, 64));
        ok(graph.process(inputs, outputs));
    }
    require(std::abs(out.view().channel(0)[31] - 1) < 1e-6f, "repeated bypass completes its fade");
    ok(graph.setBypassed(1, false, 0));
    ok(graph.process(inputs, outputs));
    require(out.view().channel(0)[0] == 3, "immediate bypass release");
}
void nominalRateAfterRatio() {
    Resampler<float> resampler;
    ResampleSpec spec{48000, 48000, 1, 64, 64};
    spec.minimumRatio = .5;
    spec.maximumRatio = 2;
    ok(resampler.prepare(spec));
    ok(resampler.setRatio(1.5));
    ok(resampler.setRates(48000, 48000));
    require(resampler.ratio() == 1, "setRates restores the nominal ratio");
}
void metersRecover() {
    LoudnessMeter<float> loudness;
    ok(loudness.prepare({48000, 480, 1}));
    LevelMeter<float> level;
    ok(level.prepare({48000, 480, 2}, 2048));
    Block<float> data(1, 480), pair(2, 480);
    for (std::size_t block = 0; block < 900; ++block) { // 1 s extreme, then 8 s at -20 dBFS
        const double gain = block < 100 ? 1e15 : .1;
        const auto signal = [&](std::size_t n) {
            const double noise = std::sin(12.9898 * double(n % 100003)) * 43758.5453;
            return gain * (block < 100 ? noise - std::floor(noise) - .5
                                       : std::sin(tau * 1000 * double(n % 48000) / 48000));
        };
        data.generate(block * 480, signal);
        pair.generate(block * 480, signal);
        ok(loudness.process(data.view()));
        ok(level.process(pair.view()));
    }
    const auto levels = loudness.levels();
    require(std::abs(levels.momentaryLufs + 23) < .1 && std::abs(levels.shortTermLufs + 23) < .1,
            "loudness recovers from an extreme peak");
    require(std::abs(level.levels(0).rms - .1 / std::numbers::sqrt2) < 1e-3 &&
                std::abs(level.stereoCorrelation() - 1) < 1e-6,
            "level meter recovers from an extreme peak");
}
struct Correction {
    const char* name;
    void (*run)();
};
constexpr Correction corrections[]{
    {"adsr", adsrParametersKeepStageProgress},
    {"dynamic-eq.float", removedEqualizerBand<float>},
    {"dynamic-eq.double", removedEqualizerBand<double>},
    {"multiband.float", multibandModeChange<float>},
    {"multiband.double", multibandModeChange<double>},
    {"pitch-voice", newPitchVoice},
    {"filters.float", filterValidationAndPrecision<float>},
    {"filters.double", filterValidationAndPrecision<double>},
    {"dehum.float", humNotchDepth<float>},
    {"dehum.double", humNotchDepth<double>},
    {"echo.float", echoInPlace<float>},
    {"echo.double", echoInPlace<double>},
    {"ducking", duckingFollowsSampleRate},
    {"loops.float", sampleLoops<float>},
    {"loops.double", sampleLoops<double>},
    {"wavetable.float", wavetablePhaseLimit<float>},
    {"wavetable.double", wavetablePhaseLimit<double>},
    {"modal.float", removedMode<float>},
    {"modal.double", removedMode<double>},
    {"waveguide", waveguideTuning},
    {"hard-sync", hardSyncFraction},
    {"spectral-pitch", spectralPitchLevel},
    {"graph-bypass", repeatedBypass},
    {"resampler", nominalRateAfterRatio},
    {"meters", metersRecover},
};

// The faster paths must agree with their definitions for every block pattern.
template <class T> void firBlocks() {
    const double tolerance = std::same_as<T, float> ? 2e-6 : 1e-14;
    for (std::size_t taps : {1u, 2u, 7u, 33u, 200u}) {
        std::vector<T> h(taps), x(2000);
        for (std::size_t i = 0; i < taps; ++i)
            h[i] = T(std::cos(1.7 * double(i)) / double(i + 1));
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = T(.5 * std::sin(.37 * double(i)) + .2 * std::cos(2.1 * double(i)));
        std::vector<T> y = x;
        Fir<T> filter;
        ok(filter.prepare({48000, 512, 1}, h));
        for (int pass = 0; pass < 2; ++pass) { // reset() restores the initial state
            y = x;
            filter.reset();
            std::size_t offset = 0, turn = 0;
            constexpr std::array<std::size_t, 7> sizes{1, 16, 64, 5, 129, 17, 512};
            while (offset < y.size()) {
                const auto count = std::min(sizes[turn++ % sizes.size()], y.size() - offset);
                T* channel[]{y.data() + offset};
                ok(filter.process(AudioBlock<const T>{channel, 1, count},
                                  AudioBlock<T>{channel, 1, count}));
                offset += count;
            }
            for (std::size_t i = 0; i < y.size(); ++i) {
                double expected = 0;
                for (std::size_t k = 0; k < taps && k <= i; ++k)
                    expected += double(h[k]) * double(x[i - k]);
                require(std::abs(double(y[i]) - expected) < tolerance * 10, "FIR block pattern");
            }
        }
    }
}
template <class T> void oversamplerBlocks() {
    for (auto mode : {OversamplingMode::fir, OversamplingMode::halfBandFir})
        for (unsigned factor : {1u, 2u, 4u, 8u, 16u}) {
            Oversampler<T> whole, cut;
            ok(whole.prepare({48000, 96, 2}, factor, mode));
            ok(cut.prepare({48000, 96, 2}, factor, mode));
            Block<T> in(2, 96), a(2, 96), b(2, 96);
            const auto latency = whole.latencyFrames();
            for (std::size_t block = 0; block < 6; ++block) {
                const auto signal = [](double n) { return .5 * std::sin(.2 * n); };
                in.generate(block * 96, [&](std::size_t n) { return signal(double(n)); });
                AudioBlock<T> high;
                ok(whole.processUp(in.view(), high));
                require(high.frames() == 96 * factor, "oversampled frames");
                ok(whole.processDown(a.view()));
                for (std::size_t at = 0; at < 96; at += 32) {
                    ok(cut.processUp(in.view().subBlock(at, 32), high));
                    ok(cut.processDown(b.view().subBlock(at, 32)));
                }
                for (std::size_t ch = 0; ch < 2; ++ch)
                    for (std::size_t i = 0; i < 96; ++i) {
                        require(a.view().channel(ch)[i] == b.view().channel(ch)[i],
                                "oversampling does not depend on the block size");
                        if (block > 2)
                            require(std::abs(double(a.view().channel(ch)[i]) -
                                             signal(double(block * 96 + i - latency))) < 2e-3,
                                    "oversampling passes the audio band at its latency");
                    }
            }
        }
}
template <class T> void tapsMatchHistory() {
    constexpr std::size_t maximum = 300, frames = 1500;
    std::vector<DelayTap> taps;
    std::size_t index = 0;
    for (auto interpolation : {HistoryInterpolation::nearest, HistoryInterpolation::linear,
                               HistoryInterpolation::lagrange3, HistoryInterpolation::catmullRom})
        for (double delay : {0., .4, 1., 63.5, 299.}) {
            DelayTap tap;
            tap.delayFrames = delay;
            tap.gain = .3 + .1 * double(++index % 5);
            tap.interpolation = interpolation;
            taps.push_back(tap);
        }
    MultiTapDelay<T> delay;
    ok(delay.prepare({48000, 200, 1}, 1, maximum, taps.size()));
    ok(delay.setTaps(taps, 0));
    std::vector<T> x(frames), y(frames);
    for (std::size_t i = 0; i < frames; ++i)
        x[i] = T(std::sin(.05 * double(i)) + .3 * std::sin(1.9 * double(i)));
    constexpr std::array<std::size_t, 5> sizes{1, 200, 64, 65, 31};
    std::size_t turn = 0;
    for (std::size_t offset = 0; offset < frames;) {
        const auto count = std::min(sizes[turn++ % sizes.size()], frames - offset);
        const T* in[]{x.data() + offset};
        T* out[]{y.data() + offset};
        ok(delay.process({in, 1, count}, {out, 1, count}));
        offset += count;
    }
    CircularHistory<T> history;
    ok(history.prepare(1, maximum + 4));
    for (std::size_t i = 0; i < frames; ++i) {
        ok(history.pushFrame({&x[i], 1}));
        double expected = 0;
        for (const auto& tap : taps)
            expected += double(history.read(0, tap.delayFrames, tap.interpolation)) * tap.gain;
        require(std::abs(double(y[i]) - expected) < (std::same_as<T, float> ? 1e-5 : 1e-13),
                "multi-tap delay matches single history reads");
    }
}
void parameterIntervals() {
    ParameterDescriptor a, b;
    a.id = 1;
    b.id = 2;
    a.minimum = b.minimum = 0;
    a.maximum = b.maximum = 10;
    a.initial = b.initial = 1;
    const std::array<ParameterDescriptor, 2> descriptors{a, b};
    ParameterBank bank;
    ok(bank.prepare(descriptors, 64));
    const std::array<ParameterEvent, 3> events{{{1, 0, 5, 4}, {2, 10, 3, 0}, {1, 20, 1, 8}}};
    Block<double> out(2, 64);
    ok(bank.render(events, out.view()));
    const auto first = out.view().channel(0), second = out.view().channel(1);
    require(first[0] == 2 && first[3] == 5 && first[19] == 5 && first[20] == 4.5 &&
                first[27] == 1 && first[63] == 1,
            "parameter ramps between events");
    require(second[9] == 1 && second[10] == 3 && second[63] == 3, "parameter jump at its frame");
    // The multiplicative ramp has a constant ratio and lands exactly on its target.
    SmoothedValue value;
    ok(value.reset(.001, SmoothingCurve::multiplicative));
    ok(value.setTarget(1000, 6000));
    for (std::size_t i = 1; i <= 6000; ++i) {
        const double expected = .001 * std::pow(10., 6. * double(i) / 6000);
        require(std::abs(value.next() / expected - 1) < 1e-11, "multiplicative ramp");
    }
    require(value.current() == 1000 && !value.smoothing(), "multiplicative ramp target");
}
struct AuditedProcessors {
    Fir<float> fir;
    Oversampler<float> oversampler;
    LinkwitzRiley<float> crossover;
    Dehum<float> dehum;
    Declicker<float> declicker;
    MultiTapDelay<float> taps;
    LevelMeter<float> level;
    LoudnessMeter<float> loudness;
    Block<float> in{1, 512, .2f}, out{1, 512}, other{1, 512};
    bool passed = true;
    void check(Status status) noexcept {
        passed = passed && status == Status::ok;
    }
    static void run(void* raw) noexcept {
        auto& s = *static_cast<AuditedProcessors*>(raw);
        const auto in = s.in.view(), out = s.out.view();
        for (int pass = 0; pass < 3; ++pass) {
            AudioBlock<float> high;
            s.check(s.fir.process(in, out));
            s.check(s.oversampler.processUp(in, high));
            s.check(s.oversampler.processDown(out));
            s.check(s.crossover.setFrequency(100 + 50 * pass));
            s.check(s.crossover.process(in, out, s.other.view()));
            s.check(s.dehum.setParameters({50, 30, 60, std::size_t(pass + 1)}));
            s.check(s.dehum.process(in, out));
            s.check(s.declicker.process(in, out));
            s.check(s.taps.process(in, out));
            s.check(s.level.process(in));
            s.check(s.loudness.process(in));
        }
        s.fir.reset();
        s.oversampler.reset();
        s.crossover.reset();
        s.dehum.reset();
        s.declicker.reset();
        s.taps.reset();
        s.level.reset();
        s.loudness.reset();
    }
};
void allocationFree() {
    const ProcessSpec spec{48000, 512, 1};
    AuditedProcessors s;
    ok(s.fir.prepare(spec, std::vector<float>(100, .01f)));
    ok(s.oversampler.prepare(spec, 4));
    ok(s.crossover.prepare(spec));
    ok(s.dehum.prepare(spec, 4));
    ok(s.declicker.prepare(spec));
    ok(s.taps.prepare(spec, 1, 1000, 4));
    DelayTap tap;
    tap.delayFrames = 100.5;
    ok(s.taps.setTaps({&tap, 1}, 0));
    ok(s.level.prepare(spec, 700));
    ok(s.loudness.prepare(spec));
    runRealtimeAudit(AuditedProcessors::run, &s);
    require(s.passed, "corrected processors run without allocation");
}
} // namespace
void correctionsRegression() {
    for (const auto& correction : corrections)
        try {
            correction.run();
        } catch (const std::exception& error) {
            throw std::runtime_error(std::string(correction.name) + ": " + error.what());
        }
    firBlocks<float>();
    firBlocks<double>();
    oversamplerBlocks<float>();
    oversamplerBlocks<double>();
    tapsMatchHistory<float>();
    tapsMatchHistory<double>();
    parameterIntervals();
    allocationFree();
}
