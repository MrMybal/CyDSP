// Explicit measurements of the sample-level primitives; never run by a production build.
// Usage: cydsp_sample_measurements [rounds] [seed]. Writes JSON on the standard output.
// The variants of one group render the same audio, checked at the end. They take turns in a
// shuffled order within each round, so that a busy machine disturbs all of them alike.
#include "../examples/ReferenceVoice.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cydsp/CyDSP.h>
#include <functional>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
using namespace cydsp;
using namespace cydsp::examples;
namespace {
constexpr double renderRate = 48000;
volatile double sink = 0;
void ok(Status status) {
    if (status != Status::ok)
        throw std::runtime_error("sample measurement failed");
}
struct Variant {
    std::string name;
    std::function<void()> block; // One block of `frames` for every voice.
    std::function<std::vector<double>()> output;
    double tolerance = 0; // Against the first variant of the group.
    std::vector<double> times{};
};
std::size_t rounds = 101;
std::mt19937 shuffler(1);
bool firstRow = true;
void measure(const std::string& group, const std::string& type, std::size_t voices,
             std::size_t frames, std::vector<Variant> variants) {
    // About 4096 voice frames per timed sample, for every shape.
    const auto calls = std::max<std::size_t>(1, 4096 / (frames * voices));
    const double units = double(calls) * double(frames) * double(voices);
    std::vector<std::size_t> order(variants.size());
    for (std::size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    constexpr std::size_t warmup = 12;
    for (std::size_t round = 0; round < rounds + warmup; ++round) {
        std::shuffle(order.begin(), order.end(), shuffler);
        for (const auto index : order) {
            auto& variant = variants[index];
            const auto start = std::chrono::steady_clock::now();
            for (std::size_t call = 0; call < calls; ++call)
                variant.block();
            const auto elapsed = std::chrono::steady_clock::now() - start;
            if (round >= warmup)
                variant.times.push_back(std::chrono::duration<double, std::nano>(elapsed).count() /
                                        units);
        }
    }
    const auto reference =
        variants.front().output ? variants.front().output() : std::vector<double>{};
    double direct = 0;
    for (auto& variant : variants) {
        double difference = 0;
        if (variant.output) {
            const auto output = variant.output();
            for (std::size_t i = 0; i < output.size(); ++i)
                difference = std::max(difference, std::abs(output[i] - reference[i]));
            if (!(difference <= variant.tolerance))
                throw std::runtime_error(group + "/" + variant.name +
                                         " renders another signal: " + std::to_string(difference));
        }
        auto& t = variant.times;
        std::sort(t.begin(), t.end());
        const double median = t[t.size() / 2];
        if (&variant == &variants.front())
            direct = median;
        std::cout << (firstRow ? "" : ",\n") << "{\"group\":\"" << group << "\",\"variant\":\""
                  << variant.name << "\",\"sampleType\":\"" << type << "\",\"voices\":" << voices
                  << ",\"frames\":" << frames << ",\"minNs\":" << t.front()
                  << ",\"medianNs\":" << median << ",\"p95Ns\":" << t[t.size() * 95 / 100]
                  << ",\"maxNs\":" << t.back() << ",\"medianRatio\":" << median / direct
                  << ",\"maxDifference\":" << difference << "}";
        firstRow = false;
    }
}
template <class T> std::vector<double> values(const std::vector<T>& samples) {
    return {samples.begin(), samples.end()};
}
BiquadCoefficients lowPass() {
    BiquadCoefficients result;
    ok(designBiquad(BiquadType::lowPass, renderRate, 2400, 2, result));
    return result;
}
// ---- Hand-written loops: what a caller writes without the library.
template <class T> struct DirectFilter {
    T b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
    explicit DirectFilter(const BiquadCoefficients& c)
        : b0(T(c.b0)), b1(T(c.b1)), b2(T(c.b2)), a1(T(c.a1)), a2(T(c.a2)) {}
    T next(T x) noexcept {
        const T y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};
double directSaw(double phase, double increment) noexcept {
    double residual = 0;
    if (phase < increment) {
        const double x = phase / increment;
        residual = x + x - x * x - 1;
    } else if (phase > 1 - increment) {
        const double x = (phase - 1) / increment;
        residual = x * x + x + x + 1;
    }
    return 2 * phase - 1 - residual;
}
struct DirectShape {
    double attack = std::exp(-1 / (0.004 * renderRate)), decay = std::exp(-1 / (0.02 * renderRate)),
           sustain = 0.6, release = std::exp(-1 / (0.006 * renderRate));
};
struct DirectEnvelope {
    double level = 0.6;
    int stage = 3;
    double next(const DirectShape& shape) noexcept {
        if (stage == 1) {
            level = 1.3 + (level - 1.3) * shape.attack;
            if (level >= 1) {
                level = 1;
                stage = 2;
            }
        } else if (stage == 2 || stage == 3) {
            level = shape.sustain + (level - shape.sustain) * shape.decay;
            if (stage == 2 && std::abs(level - shape.sustain) < 1e-4)
                stage = 3;
        } else if (stage == 4) {
            level *= shape.release;
            if (level < 1e-5)
                level = stage = 0;
        }
        return level;
    }
};
constexpr double voiceGain = 0.25;
double increments(std::size_t voice) {
    return 110 * std::pow(2., double(voice % 24) / 12) / renderRate;
}
const ExponentialAdsrParameters shapeParameters{0.004, 0.02, 0.6, 0.006};
// ---- Filter alone.
template <class T> void filters(const std::string& type) {
    const auto design = lowPass();
    for (const std::size_t frames : {1u, 16u, 64u, 512u}) {
        std::mt19937 random(7);
        std::uniform_real_distribution<double> noise(-1, 1);
        auto input = std::make_shared<std::vector<T>>(frames);
        for (auto& value : *input)
            value = T(noise(random));
        std::vector<Variant> variants;
        const auto add = [&](const char* name, auto state, auto body) {
            auto output = std::make_shared<std::vector<T>>(frames);
            variants.push_back({name,
                                [=] {
                                    body(*state, input->data(), output->data());
                                    sink = output->back();
                                },
                                [=] { return values(*output); }});
        };
        add("direct", std::make_shared<DirectFilter<T>>(design),
            [frames](DirectFilter<T>& filter, const T* in, T* out) {
                auto local = filter;
                for (std::size_t i = 0; i < frames; ++i)
                    out[i] = local.next(in[i]);
                filter = local;
            });
        struct Cell {
            PreparedBiquad<T> coefficients;
            BiquadCell<T> cell;
        };
        auto cell = std::make_shared<Cell>();
        ok(cell->coefficients.setCoefficients(design));
        add("cell", cell, [frames](Cell& state, const T* in, T* out) {
            const auto coefficients = state.coefficients;
            auto local = state.cell;
            for (std::size_t i = 0; i < frames; ++i)
                out[i] = local.next(coefficients, in[i]);
            state.cell = local;
        });
        for (const bool whole : {false, true}) {
            auto filter = std::make_shared<Biquad<T>>();
            ok(filter->prepare({renderRate, frames, 1}));
            ok(filter->setCoefficients(design));
            add(whole ? "block" : "oneFrameBlocks", filter,
                [=](Biquad<T>& state, const T* in, T* out) {
                    const std::size_t count = whole ? frames : 1;
                    for (std::size_t i = 0; i < frames; i += count) {
                        const T* source = in + i;
                        T* target = out + i;
                        ok(state.process({&source, 1, count}, {&target, 1, count}));
                    }
                });
        }
        measure("filter", type, 1, frames, std::move(variants));
    }
}
// ---- Whole voice: saw, envelope, filter, gain, mixed into one output.
template <class T> struct Voices {
    std::size_t voices, frames;
    std::vector<T> output;
    VoicePatch<T> patch;
    std::vector<ReferenceVoice<T>> cells;
    std::vector<DirectFilter<T>> directFilters;
    std::vector<DirectEnvelope> directEnvelopes;
    std::vector<ExponentialAdsr> envelopes;
    std::vector<double> phases, steps;
    std::vector<Biquad<T>> filters;
    BiquadBank<T> bank;
    AudioBuffer<T> scratch;
    Voices(std::size_t voiceCount, std::size_t frameCount, std::size_t control, CpuBackend backend)
        : voices(voiceCount), frames(frameCount), output(frameCount), cells(voiceCount),
          envelopes(voiceCount), phases(voiceCount), steps(voiceCount), filters(voiceCount) {
        const auto design = lowPass();
        patch.gain = voiceGain;
        ok(patch.prepare(renderRate, shapeParameters, design, control));
        ok(bank.prepare({renderRate, frames, voices}, backend));
        ok(bank.setAllCoefficients(design));
        ok(scratch.resize(voices, frames));
        directFilters.assign(voices, DirectFilter<T>(design));
        directEnvelopes.resize(voices);
        for (std::size_t v = 0; v < voices; ++v) {
            steps[v] = increments(v);
            ok(filters[v].prepare({renderRate, frames, 1}));
            ok(filters[v].setCoefficients(design));
            // Held notes, already settled on their sustain level.
            VoiceState state = cells[v].saveState();
            state.envelope.stage = EnvelopeStage::sustain;
            state.envelope.level = shapeParameters.sustain;
            state.increment = steps[v];
            ok(cells[v].restoreState(patch, state));
            ok(envelopes[v].restoreState(state.envelope));
        }
    }
    void clear() {
        std::fill(output.begin(), output.end(), T{});
    }
    void direct() {
        static const DirectShape shape;
        clear();
        for (std::size_t v = 0; v < voices; ++v) {
            auto filter = directFilters[v];
            auto envelope = directEnvelopes[v];
            double phase = phases[v];
            const double step = steps[v];
            for (std::size_t i = 0; i < frames; ++i) {
                const double level = envelope.next(shape);
                const T wave = T(directSaw(phase, step));
                phase += step;
                if (phase >= 1)
                    phase -= 1;
                output[i] += T(voiceGain * level * filter.next(wave));
            }
            directFilters[v] = filter;
            directEnvelopes[v] = envelope;
            phases[v] = phase;
        }
    }
    void primitives() {
        clear();
        for (auto& voice : cells)
            ok(voice.render(patch, {}, output));
    }
    // The primitives, except the filter: one block of one frame per sample.
    void oneFrameFilter() {
        clear();
        for (std::size_t v = 0; v < voices; ++v) {
            auto envelope = envelopes[v];
            double phase = phases[v];
            const double step = steps[v];
            for (std::size_t i = 0; i < frames; ++i) {
                const double level = envelope.next(patch.envelope);
                const T wave = T(wrappedSaw(phase, step));
                phase += step;
                if (phase >= 1)
                    phase -= 1;
                T filtered{};
                const T* source = &wave;
                T* target = &filtered;
                ok(filters[v].process({&source, 1, 1}, {&target, 1, 1}));
                output[i] += T(voiceGain * level * filtered);
            }
            envelopes[v] = envelope;
            phases[v] = phase;
        }
    }
    // One pass per operation. Possible here because nothing feeds back from the filter.
    void passes(bool useBank) {
        clear();
        auto block = scratch.block();
        for (std::size_t v = 0; v < voices; ++v) {
            double phase = phases[v];
            const double step = steps[v];
            T* wave = block.channel(v).data();
            for (std::size_t i = 0; i < frames; ++i) {
                wave[i] = T(wrappedSaw(phase, step));
                phase += step;
                if (phase >= 1)
                    phase -= 1;
            }
            phases[v] = phase;
            if (!useBank)
                ok(filters[v].process({&wave, 1, frames}, {&wave, 1, frames}));
        }
        if (useBank)
            ok(bank.process(block, block));
        for (std::size_t v = 0; v < voices; ++v) {
            auto envelope = envelopes[v];
            const T* filtered = block.channel(v).data();
            for (std::size_t i = 0; i < frames; ++i) {
                const double level = envelope.next(patch.envelope);
                output[i] += T(voiceGain * level * filtered[i]);
            }
            envelopes[v] = envelope;
        }
    }
};
template <class T> void voices(const std::string& type) {
    for (const std::size_t count : {1u, 8u, 32u})
        for (const std::size_t frames : {1u, 16u, 64u, 512u}) {
            std::vector<Variant> variants;
            const auto add = [&](const char* name, std::size_t control, CpuBackend backend,
                                 double tolerance, auto body) {
                auto state = std::make_shared<Voices<T>>(count, frames, control, backend);
                variants.push_back({name,
                                    [=] {
                                        body(*state);
                                        sink = state->output.back();
                                    },
                                    [=] { return values(state->output); }, tolerance});
            };
            constexpr auto scalar = CpuBackend::scalar, automatic = CpuBackend::automatic;
            add("direct", 1, scalar, 0, [](auto& s) { s.direct(); });
            add("primitives", 1, scalar, 0, [](auto& s) { s.primitives(); });
            add("oneFrameFilter", 1, scalar, 0, [](auto& s) { s.oneFrameFilter(); });
            add("passes", 1, scalar, 0, [](auto& s) { s.passes(false); });
            add("passesBankScalar", 1, scalar, 0, [](auto& s) { s.passes(true); });
            add("passesBankAutomatic", 1, automatic, 0, [](auto& s) { s.passes(true); });
            // Settled notes: a level per 16 frames and a level per frame are then equal.
            add("primitivesStep16", 16, scalar, 1e-6, [](auto& s) { s.primitives(); });
            measure("voice", type, count, frames, std::move(variants));
        }
}
// ---- Single operations, 64 at a time; the figure is for one operation.
void operations() {
    constexpr std::size_t frames = 64;
    const auto run = [&](const char* group, std::vector<Variant> variants) {
        measure(group, "double", 1, frames, std::move(variants));
    };
    const auto repeat = [](auto body) {
        return std::function<void()>([body]() mutable {
            double sum = 0;
            for (std::size_t i = 0; i < frames; ++i)
                sum += body(i);
            sink = sum;
        });
    };
    const double step = 440 / renderRate;
    const auto phased = [&](auto wave) {
        return repeat([=, phase = 0.](std::size_t) mutable {
            const double value = wave(phase);
            phase += step;
            if (phase >= 1)
                phase -= 1;
            return value;
        });
    };
    const auto oscillator = [&](Waveform waveform) {
        auto object = std::make_shared<Oscillator<double>>();
        ok(object->prepare({renderRate, 64, 1}));
        object->setWaveform(waveform);
        return phased([=](double phase) {
            ok(object->setFrequency(step * renderRate));
            object->reset(phase);
            return object->next();
        });
    };
    run("saw", {{"direct", phased([=](double p) { return directSaw(p, step); }), {}},
                {"wrapped", phased([=](double p) { return wrappedSaw(p, step); }), {}},
                {"function", phased([=](double p) { return sawAtPhase(p, step); }), {}},
                {"oscillatorReset", oscillator(Waveform::saw), {}}});
    run("pulse", {{"function", phased([=](double p) { return pulseAtPhase(p, step, 0.3); }), {}}});
    run("triangle", {{"function", phased([](double p) { return triangleAtPhase(p); }), {}},
                     {"oscillatorReset", oscillator(Waveform::triangle), {}}});
    run("sine", {{"function", phased([](double p) { return sineAtPhase(p); }), {}},
                 {"oscillatorReset", oscillator(Waveform::sine), {}}});
    PreparedExponentialAdsr shape;
    ok(shape.prepare(renderRate, 16));
    ok(shape.setParameters(shapeParameters));
    ExponentialAdsr held;
    held.noteOn();
    run("envelope",
        {{"direct",
          repeat(
              [d = DirectShape{}, e = DirectEnvelope{}](std::size_t) mutable { return e.next(d); }),
          {}},
         {"step", repeat([=](std::size_t) mutable { return held.next(shape); }), {}},
         {"partOfStep", repeat([=](std::size_t) mutable { return held.next(shape, 0.4); }), {}}});
    // Preparation, outside the sample loop.
    const auto design = lowPass();
    run("preparation",
        {{"designBiquad",
          repeat([](std::size_t i) {
              BiquadCoefficients c;
              ok(designBiquad(BiquadType::lowPass, renderRate, 1000 + double(i), 2, c));
              return c.b0;
          }),
          {}},
         {"preparedBiquad",
          repeat([=](std::size_t i) {
              auto c = design;
              c.b0 += double(i) * 1e-9;
              PreparedBiquad<double> prepared;
              ok(prepared.setCoefficients(c));
              return prepared.coefficients().b0;
          }),
          {}},
         {"envelopeParameters",
          repeat([=](std::size_t i) mutable {
              auto p = shapeParameters;
              p.sustain = double(i) / 64;
              ok(shape.setParameters(p));
              return shape.parameters().sustain;
          }),
          {}},
         {"voiceSaveRestore",
          repeat([patch = VoicePatch<double>{}, a = ReferenceVoice<double>{},
                  b = ReferenceVoice<double>{}](std::size_t) mutable {
              ok(b.restoreState(patch, a.saveState()));
              return b.active() ? 1. : 0.;
          }),
          {}}});
}
const char* compiler() {
#if defined(__clang__)
    return "clang " __clang_version__;
#elif defined(_MSC_VER)
#define CYDSP_TEXT_OF(value) #value
#define CYDSP_TEXT(value) CYDSP_TEXT_OF(value)
    return "MSVC " CYDSP_TEXT(_MSC_FULL_VER);
#else
    return "GCC " __VERSION__;
#endif
}
} // namespace
// ---- Delay reads of a large algorithmic reverberator: per frame, 44 cubic reads at moving ages,
// 8 whole ones and 28 writes, over 28 lines.
constexpr std::size_t delayLines = 28, cubicReads = 44, wholeReads = 8, delayMemory = 8192;
template <class T> struct DelayLoad {
    std::array<double, cubicReads> base{}, depth{};
    std::array<std::size_t, wholeReads> whole{};
    std::vector<double> sweep = std::vector<double>(1024);
    std::vector<T> input = std::vector<T>(1024);
    DelayLoad() {
        std::mt19937 random(11);
        std::uniform_real_distribution<double> at(300, 7000), noise(-1, 1);
        for (std::size_t i = 0; i < cubicReads; ++i) {
            base[i] = at(random);
            depth[i] = 2 + 20 * std::abs(noise(random));
        }
        for (auto& age : whole)
            age = std::size_t(at(random));
        for (std::size_t i = 0; i < sweep.size(); ++i) {
            sweep[i] = std::sin(2 * std::numbers::pi * double(i) / double(sweep.size()));
            input[i] = T(noise(random));
        }
    }
};
// Each line stores the input plus a little of what was read from the line before it.
template <class T, class Cubic, class Whole, class Push>
void delayFrame(const DelayLoad<T>& load, std::size_t frame, T& output, Cubic cubic, Whole whole,
                Push push) {
    const double move = load.sweep[frame % load.sweep.size()];
    std::array<T, delayLines> heard{};
    for (std::size_t i = 0; i < cubicReads; ++i)
        heard[i % delayLines] += cubic(i % delayLines, load.base[i] + load.depth[i] * move);
    for (std::size_t i = 0; i < wholeReads; ++i)
        heard[i] += whole(i, load.whole[i]);
    T sum{};
    for (std::size_t line = 0; line < delayLines; ++line) {
        push(line, load.input[frame % load.input.size()] +
                       T(.3) * heard[(line + delayLines - 1) % delayLines]);
        sum += heard[line];
    }
    output = sum;
}
template <class T> void delays(const std::string& type) {
    constexpr std::size_t frames = 64;
    const auto load = std::make_shared<DelayLoad<T>>();
    std::vector<Variant> variants;
    const auto add = [&](const char* name, auto body) {
        auto output = std::make_shared<std::vector<T>>(frames);
        auto position = std::make_shared<std::size_t>(0);
        variants.push_back({name,
                            [=] {
                                body(*load, *position, output->data());
                                *position += frames;
                                sink = double(output->back());
                            },
                            [=] { return values(*output); }});
    };
    struct Direct {
        std::vector<T> memory = std::vector<T>(delayLines * delayMemory);
        std::size_t head = 0;
    };
    const auto direct = std::make_shared<Direct>();
    add("direct", [direct](const DelayLoad<T>& l, std::size_t at, T* out) {
        T* const memory = direct->memory.data();
        auto head = direct->head;
        const auto sample = [&](std::size_t line, std::size_t age) {
            return double(memory[line * delayMemory + ((head - age) & (delayMemory - 1))]);
        };
        for (std::size_t i = 0; i < frames; ++i) {
            const auto next = (head + 1) & (delayMemory - 1);
            delayFrame(
                l, at + i, out[i],
                [&](std::size_t line, double age) {
                    const auto j = std::size_t(age);
                    const double t = age - double(j), a = sample(line, j - 1), b = sample(line, j),
                                 c = sample(line, j + 1), d = sample(line, j + 2);
                    return T(b + .5 * t *
                                     (c - a +
                                      t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a))));
                },
                [&](std::size_t line, std::size_t age) { return T(sample(line, age)); },
                [&](std::size_t line, T value) { memory[line * delayMemory + next] = value; });
            head = next;
        }
        direct->head = head;
    });
    struct Cells {
        std::vector<T> memory = std::vector<T>(delayLines * delayMemory);
        std::array<DelayCell<T>, delayLines> lines{};
    };
    const auto cells = std::make_shared<Cells>();
    for (std::size_t line = 0; line < delayLines; ++line)
        ok(cells->lines[line].attach({cells->memory.data() + line * delayMemory, delayMemory}));
    add("cell", [cells](const DelayLoad<T>& l, std::size_t at, T* out) {
        auto lines = cells->lines;
        for (std::size_t i = 0; i < frames; ++i)
            delayFrame(
                l, at + i, out[i],
                [&](std::size_t line, double age) { return lines[line].readCubic(age); },
                [&](std::size_t line, std::size_t age) { return lines[line].read(age); },
                [&](std::size_t line, T value) { lines[line].push(value); });
        cells->lines = lines;
    });
    const auto histories = std::make_shared<std::vector<CircularHistory<T>>>(delayLines);
    for (auto& history : *histories)
        ok(history.prepare(1, delayMemory));
    add("CircularHistory", [histories](const DelayLoad<T>& l, std::size_t at, T* out) {
        auto& lines = *histories;
        for (std::size_t i = 0; i < frames; ++i)
            delayFrame(
                l, at + i, out[i],
                [&](std::size_t line, double age) {
                    return lines[line].read(0, age, HistoryInterpolation::catmullRom);
                },
                [&](std::size_t line, std::size_t age) {
                    return lines[line].read(0, double(age), HistoryInterpolation::nearest);
                },
                [&](std::size_t line, T value) { (void)lines[line].pushFrame({&value, 1}); });
    });
    measure("reverbDelays", type, 1, frames, std::move(variants));
}
int main(int argc, char** argv) {
    try {
        if (argc > 1)
            rounds = std::max<std::size_t>(11, std::stoul(argv[1]));
        const auto seed = argc > 2 ? unsigned(std::stoul(argv[2])) : 1u;
        shuffler.seed(seed);
        VectorOps automatic;
        ok(VectorOps::create(CpuBackend::automatic, automatic));
        std::cout << "{\"compiler\":\"" << compiler() << "\",\"automaticBackend\":\""
                  << backendName(automatic.backend()) << "\",\"sampleRate\":" << renderRate
                  << ",\"rounds\":" << rounds << ",\"seed\":" << seed
                  << ",\"unit\":\"ns per voice and frame, or per operation\",\"cases\":[\n";
        filters<float>("float");
        filters<double>("double");
        voices<float>("float");
        voices<double>("double");
        delays<float>("float");
        delays<double>("double");
        operations();
        std::cout << "\n]}\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
