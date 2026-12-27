// Whole-sound analysis: click trains from 60 to 200 a minute with and without noise, drum bars,
// sounds without a pulse, place of the attacks, keys and tunings, pieces of any size,
// interruption, refused calls, allocations.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cydsp/CyDSP.h>
#include <limits>
#include <numbers>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
void runRealtimeAudit(void (*function)(void*) noexcept, void* context);
namespace {
using namespace cydsp;
void require(bool value, const std::string& message) {
    if (!value)
        throw std::runtime_error("sound analysis: " + message);
}
void check(Status status, const char* message) {
    require(status == Status::ok, std::string(message) + ", status " + std::to_string(int(status)));
}
constexpr double rate = 48000, tau = 2 * std::numbers::pi;
template <class T> using Sound = std::vector<std::vector<T>>;
class Random {
  public:
    explicit Random(unsigned seed) : engine_(seed) {}
    double operator()() {
        return std::uniform_real_distribution<double>(-1, 1)(engine_);
    }

  private:
    std::mt19937 engine_;
};
// A decaying burst of noise, or a falling tone when `tone` is given.
template <class T>
void hit(Sound<T>& sound, double at, double level, double decay, double tone, Random& random,
         double sampleRate = rate) {
    const auto first = std::size_t(at);
    for (std::size_t i = 0; i < std::size_t(decay * 8) && first + i < sound[0].size(); ++i) {
        const double t = double(i);
        const auto value = tone > 0
                               ? std::cos(tau * tone * t / sampleRate * (1 + std::exp(-t / 600)))
                           : i ? random()
                               : 1;
        for (auto& channel : sound)
            channel[first + i] += T(level * std::exp(-t / decay) * value);
    }
}
template <class T>
void feed(SoundAnalyzer<T>& analyzer, const Sound<T>& sound, std::size_t piece = 4096) {
    std::vector<const T*> pointers(sound.size());
    for (std::size_t done = 0; done < sound[0].size(); done += piece) {
        for (std::size_t ch = 0; ch < sound.size(); ++ch)
            pointers[ch] = sound[ch].data() + done;
        check(analyzer.process(
                  {pointers.data(), sound.size(), std::min(piece, sound[0].size() - done)}),
              "process");
    }
}
template <class T>
SoundAnalyzer<T> heard(const Sound<T>& sound, double sampleRate = rate, std::size_t piece = 4096) {
    SoundAnalyzer<T> analyzer;
    check(analyzer.prepare({sampleRate, 4096, sound.size()}, sound[0].size()), "prepare");
    feed(analyzer, sound, piece);
    return analyzer;
}
template <class T> SoundAnalysis analyzed(const Sound<T>& sound, double sampleRate = rate) {
    auto analyzer = heard(sound, sampleRate);
    SoundAnalysis result;
    check(analyzer.analyze(result), "analyze");
    return result;
}
std::string told(const SoundAnalysis& r) {
    return std::to_string(r.bpm) + " a minute, confidence " + std::to_string(r.confidence);
}
void isTempo(const SoundAnalysis& r, double bpm, double first, double sampleRate,
             const std::string& what, double beatError = .002) {
    const auto period = 60 * sampleRate / bpm;
    require(std::abs(r.bpm / bpm - 1) < .0005,
            what + " at " + std::to_string(bpm) + ": " + told(r));
    require(std::abs(std::remainder(r.firstBeat - first, period)) < beatError * sampleRate,
            what + ", first beat off by " +
                std::to_string(std::remainder(r.firstBeat - first, period)) + " frames");
    require(r.firstBeat >= 0 && r.firstBeat < period, what + ": first beat in the first beat");
}
// Every case in float, one of each kind in double: only the arithmetic differs.
template <class T> constexpr bool every = std::same_as<T, float>;
template <class T> void clicks() {
    for (const double noise : {0., .02, .2})
        for (const double bpm :
             {60., 66.6, 75., 87.5, 100., 120., 133., 140.3, 160., 174., 186., 200.}) {
            if (bpm != 140.3 && !every<T>)
                continue;
            Random random{unsigned(bpm)};
            Sound<T> sound(1, std::vector<T>(std::size_t(14 * rate)));
            for (double at = 5000; at < 14 * rate; at += 60 * rate / bpm)
                hit(sound, at, .8, 200, 0, random);
            for (auto& sample : sound[0])
                sample += T(noise * random());
            const auto result = analyzed(sound);
            isTempo(result, bpm, 5000, rate, "clicks in noise " + std::to_string(noise));
            require(result.confidence > (noise < .1 ? .9 : .35), "confidence, " + told(result));
        }
}
template <class T> void drums() {
    for (const double sampleRate : {44100., 48000., 96000.})
        for (const double bpm : {70., 92., 124., 150., 172.}) {
            if (bpm != 92 && (!every<T> || sampleRate == 96000))
                continue;
            Random random(3);
            Sound<T> sound(2, std::vector<T>(std::size_t(14 * sampleRate)));
            const auto eighth = 30 * sampleRate / bpm;
            int k = 0;
            // Played by hand: up to 4 ms early or late.
            for (double at = .05 * sampleRate; at < 14 * sampleRate; at += eighth, ++k) {
                const auto place = at + .004 * sampleRate * random();
                hit(sound, place, .12, 60, 0, random, sampleRate);
                if (k % 8 == 0 || k % 8 == 5 || (bpm > 100 && k % 2 == 0))
                    hit(sound, place, .8, 3000, 55, random, sampleRate);
                if (k % 8 == 2 || k % 8 == 6)
                    hit(sound, place, .5, 1200, 0, random, sampleRate);
            }
            isTempo(analyzed(sound, sampleRate), bpm, .05 * sampleRate, sampleRate, "drums", .003);
        }
    // Loops of two bars, from their first beat.
    for (const double bpm : {95., 120., 174.}) {
        Random random(5);
        const auto beat = 60 * rate / bpm;
        Sound<T> sound(1, std::vector<T>(std::size_t(8 * beat)));
        for (int k = 0; k < 8; ++k) {
            hit(sound, k * beat, .8, k % 2 ? 1200 : 3000, k % 2 ? 0 : 55, random);
            hit(sound, (k + .5) * beat, .15, 60, 0, random);
        }
        isTempo(analyzed(sound), bpm, 0, rate, "loop");
    }
}
template <class T> void noPulse() {
    const auto none = [](const Sound<T>& sound, const std::string& what) {
        const auto r = analyzed(sound);
        require(r.bpm == 0 && r.confidence == 0 && r.firstBeat == 0, what + ": " + told(r));
        return r;
    };
    Sound<T> sound(2, std::vector<T>(std::size_t(12 * rate)));
    auto silent = none(sound, "silence");
    require(!silent.hasKey, "silence has no key");
    Random random(8);
    for (auto& channel : sound)
        for (auto& sample : channel)
            sample = T(.3 * random());
    require(!none(sound, "noise").hasKey, "noise has no key");
    // A pad of three notes, slowly coming and going.
    for (std::size_t i = 0; i < sound[0].size(); ++i) {
        const double t = double(i) / rate, swell = 1 + .4 * std::sin(tau * .3 * t);
        sound[0][i] = sound[1][i] = T(
            .15 * swell *
            (std::sin(tau * 220 * t) + std::sin(tau * 261.626 * t) + std::sin(tau * 329.628 * t)));
    }
    const auto pad = none(sound, "pad");
    require(pad.hasKey && pad.keyMinor && pad.keyPitchClass == 9, "the pad is in A minor");
    // Hits at random moments: a tempo would be chance.
    int wrong = 0;
    for (unsigned seed = 1; seed <= (every<T> ? 40u : 4u); ++seed) {
        Random times(seed);
        Sound<T> hits(1, std::vector<T>(std::size_t(12 * rate)));
        for (double at = 3000; at < 12 * rate; at += rate * (.12 + .5 * (times() + 1)))
            hit(hits, at, .8, 300, 0, times);
        wrong += analyzed(hits).bpm != 0;
    }
    require(wrong <= 1, "a tempo in " + std::to_string(wrong) + " random sounds");
}
template <class T> void attackPlaces() {
    Random random(6);
    Sound<T> sound(2, std::vector<T>(std::size_t(12 * rate)));
    for (std::size_t i = 0; i < sound[0].size(); ++i)
        for (auto& channel : sound)
            channel[i] = T(.05 * std::sin(tau * 130 * double(i) / rate) + .002 * random());
    std::vector<std::size_t> places;
    for (double at = 0; at < 11.8 * rate; at += rate * (.06 + .2 * (random() + 1))) {
        places.push_back(std::size_t(at));
        hit(sound, at, .3 + .2 * random(), 400, 0, random);
    }
    // Opposed channels hide nothing.
    for (auto& sample : sound[1])
        sample = -sample;
    const auto analyzer = heard(sound);
    const auto attacks = analyzer.attacks();
    std::size_t found = 0;
    for (const auto place : places)
        for (const auto& attack : attacks)
            if (std::abs(double(attack.frame) - double(place)) <= 16) {
                ++found;
                break;
            }
    require(double(found) >= .97 * double(places.size()) &&
                double(attacks.size()) <= 1.03 * double(places.size()),
            std::to_string(found) + " attacks of " + std::to_string(places.size()) + ", " +
                std::to_string(attacks.size()) + " given");
    for (std::size_t i = 1; i < attacks.size(); ++i)
        require(attacks[i].frame >= attacks[i - 1].frame + 1920, "attacks in order, 40 ms apart");
}
template <class T> void keys() {
    // I-IV-V-I or i-iv-v-i in every key, off tune.
    for (unsigned tonic = 0; tonic < 12; ++tonic)
        for (const bool minor : {false, true}) {
            if (tonic != 7 && !every<T>)
                continue;
            const double cents = double(tonic) * 7 - 40;
            const std::array<int, 4> roots{0, 5, 7, 0};
            const int third = minor ? 3 : 4;
            Sound<T> sound(1, std::vector<T>(std::size_t(8 * rate)));
            for (std::size_t i = 0; i < sound[0].size(); ++i) {
                const auto second = i / 48000;
                const double t = double(i % 48000) / rate,
                             level = .15 * std::min(1., t * 50) * std::exp(-t);
                double value = 0;
                for (const int note : {0, third, 7}) {
                    const auto semitones = double(tonic) + roots[second % 4] + note + cents / 100;
                    const auto f = 261.6255653 * std::exp2(semitones / 12);
                    for (int h = 1; h < 5; ++h)
                        value += std::sin(tau * f * h * double(i) / rate) / h;
                }
                sound[0][i] = T(level * value);
            }
            const auto r = analyzed(sound);
            require(r.hasKey && r.keyPitchClass == tonic && r.keyMinor == minor &&
                        r.keyConfidence > .7,
                    "key " + std::to_string(r.keyPitchClass) + (r.keyMinor ? " minor" : " major") +
                        " for " + std::to_string(tonic));
            require(std::abs(r.tuningCents - cents) < 4, "tuning");
        }
}
bool same(const SoundAnalysis& a, const SoundAnalysis& b) {
    return a.bpm == b.bpm && a.firstBeat == b.firstBeat && a.confidence == b.confidence &&
           a.halfConfidence == b.halfConfidence && a.doubleConfidence == b.doubleConfidence &&
           a.hasKey == b.hasKey && a.keyMinor == b.keyMinor && a.keyPitchClass == b.keyPitchClass &&
           a.keyConfidence == b.keyConfidence && a.tuningCents == b.tuningCents &&
           a.frames == b.frames;
}
template <class T> void piecesAndCancel() {
    Random random(2);
    Sound<T> sound(3, std::vector<T>(std::size_t(10 * rate)));
    for (double at = 700; at < 10 * rate; at += 60 * rate / 111)
        hit(sound, at, .5, 900, 220, random);
    auto whole = heard(sound);
    SoundAnalysis reference;
    check(whole.analyze(reference), "analyze");
    isTempo(reference, 111, 700, rate, "three channels");
    for (const std::size_t piece : {1021u, 64u}) {
        auto other = heard(sound, rate, piece);
        // Asked again, or stopped and asked again, nothing changes.
        std::atomic<bool> cancel{true};
        SoundAnalysis result;
        result.bpm = 5;
        require(other.analyze(result, &cancel) == Status::would_block && result.bpm == 5,
                "cancelled");
        cancel = false;
        check(other.analyze(result, &cancel), "after cancelling");
        require(same(result, reference), "pieces change the analysis");
        check(other.analyze(result), "again");
        require(same(result, reference), "asking again changes the analysis");
    }
    // Asked halfway, then to the end.
    SoundAnalyzer<T> live;
    check(live.prepare({rate, 1 << 16, 3}, sound[0].size()), "prepare");
    SoundAnalysis result;
    check(live.analyze(result), "of nothing");
    require(result.bpm == 0 && !result.hasKey && result.frames == 0, "nothing in nothing");
    std::array<const T*, 3> data{sound[0].data(), sound[1].data(), sound[2].data()};
    const AudioBlock<const T> all{data.data(), 3, sound[0].size()};
    for (std::size_t done = 0; done < all.frames(); done += 48000) {
        check(live.process(all.subBlock(done, 48000)), "process");
        check(live.analyze(result), "so far");
        require(result.frames == done + 48000, "frames so far");
    }
    require(same(result, reference), "asking on the way changes nothing");
    require(live.process(all.subBlock(0, 1)) == Status::block_too_large, "longer than prepared");
    live.reset();
    require(live.attacks().empty(), "reset");
    feed(live, sound);
    check(live.analyze(result), "another sound");
    require(same(result, reference), "reset starts again");
}
template <class T> void refusals() {
    SoundAnalyzer<T> analyzer;
    SoundAnalysis result;
    std::array<T, 64> data{};
    const T* in = data.data();
    require(analyzer.process({&in, 1, 64}) == Status::not_prepared &&
                analyzer.analyze(result) == Status::not_prepared && analyzer.attacks().empty(),
            "not prepared");
    require(
        analyzer.prepare({rate, 64, 1}, 0) == Status::invalid_spec &&
            analyzer.prepare({4000, 64, 1}, 100) == Status::invalid_spec &&
            analyzer.prepare({rate, 64, 1}, 100, {100, 200}) == Status::invalid_argument &&
            analyzer.prepare({rate, 64, 1}, 100, {10, 200}) == Status::invalid_argument &&
            analyzer.prepare({rate, 64, 1}, 100, {std::numeric_limits<double>::quiet_NaN(), 200}) ==
                Status::invalid_argument,
        "refused configuration");
    check(analyzer.prepare({rate, 64, 1}, 1000), "prepare");
    data[3] = std::numeric_limits<T>::quiet_NaN();
    require(analyzer.process({&in, 1, 64}) == Status::invalid_argument, "not a number");
    std::array<const T*, 2> two{in, in};
    require(analyzer.process({two.data(), 2, 64}) == Status::channel_mismatch, "channels");
}
template <class T> void allocationFree() {
    struct Audit {
        SoundAnalyzer<T> analyzer;
        Sound<T> sound;
        std::vector<const T*> data;
        bool failed = false;
    } audit;
    Random random(1);
    audit.sound.assign(2, std::vector<T>(200000));
    for (double at = 0; at < 200000; at += 20000)
        hit(audit.sound, at, .5, 500, 0, random);
    for (const auto& channel : audit.sound)
        audit.data.push_back(channel.data());
    check(audit.analyzer.prepare({rate, 1000, 2}, 200000), "prepare");
    runRealtimeAudit(
        [](void* context) noexcept {
            auto& a = *static_cast<Audit*>(context);
            const AudioBlock<const T> all{a.data.data(), 2, 200000};
            for (int turn = 0; turn < 2; ++turn) {
                for (std::size_t done = 0; done < 200000; done += 1000)
                    a.failed |= a.analyzer.process(all.subBlock(done, 1000)) != Status::ok;
                SoundAnalysis result;
                a.failed |= a.analyzer.analyze(result) != Status::ok || result.bpm == 0;
                a.analyzer.reset();
            }
        },
        &audit);
    require(!audit.failed, "audited calls");
}
template <class T> void typed() {
    clicks<T>();
    drums<T>();
    noPulse<T>();
    attackPlaces<T>();
    keys<T>();
    piecesAndCancel<T>();
    refusals<T>();
    allocationFree<T>();
}
} // namespace
void soundAnalyzerRegression() {
    typed<float>();
    typed<double>();
}
