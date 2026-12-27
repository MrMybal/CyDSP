// From CyDaw's deck player, by the same author, relicensed as MIT.
#include "cydsp/processors/VariableSpeedPlayer.h"
#include "cydsp/core/AudioBuffer.h"
#include "detail/Analysis.h"
#include "detail/MovingSinc.h"
#include "detail/VectorTable.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>
#include <vector>
namespace cydsp {
namespace {
constexpr double farthest = 0x1p52;
bool validFrame(double frame) noexcept {
    return isFinite(frame) && std::abs(frame) <= farthest;
}
} // namespace
template <Sample T>
    requires(!std::is_const_v<T>)
struct VariableSpeedPlayer<T>::State {
    static constexpr std::size_t chunk = 128, before = 32;
    enum class Reading { silent, direct, stretched };
    // One way through the source. Every change fades from one head to another.
    struct Head {
        Reading reading = Reading::silent;
        double position = 0;
        // Set when the head no longer follows the player: a stopped sound fades out in motion.
        bool freed = false;
        double ownSpeed = 0;
        // Stretched: two grains read at the pitch of the source, the sound going from one to the
        // other over a hop. `grain` counts the frames since it began.
        double leaving = 0, entering = 0;
        std::size_t grain = 0;
    };
    // Where to go once no fade is under way.
    struct Move {
        bool asked = false, loops = false;
        double frame = 0;
    };
    ProcessSpec spec;
    VariableSpeedConfig config;
    VectorOps ops;
    detail::MovingSinc<T> sinc;
    WindowReader<T> reader;
    double step = 1; // Source frames per output frame at speed 1.
    double loopFirst = 0, loopEnd = 0;
    Head head, old;
    Move move;
    std::size_t fadeLength = 0, fadeLeft = 0;
    double lastSpeed = 0;
    bool moving = false; // False: the next block is at its speed at once.
    // What was last heard fades out under a new source.
    std::array<T, 64> lastHeard{}, residue{};
    std::size_t residueLeft = 0;
    Status failure = Status::ok;

    std::size_t hop = 0;
    std::vector<T> rising;
    AudioBuffer<T> window, fading, second;
    std::vector<T> weights, reference, around, coarseReference, coarseAround;
    // Per output frame: the player's speed, the source frame read, source frames per frame.
    std::array<double, chunk> speeds{}, places{}, rates{};

    [[nodiscard]] const detail::Kernels<T>& kernels() const noexcept {
        return detail::VectorAccess::kernels<T>(ops);
    }
    [[nodiscard]] static std::size_t searchFrames(double sourceRate) noexcept {
        return std::max<std::size_t>(64, std::size_t(std::llround(sourceRate * .012)));
    }
    [[nodiscard]] static std::size_t groupFrames(double step) noexcept {
        return std::max<std::size_t>(4, std::size_t(std::llround(4 * step)));
    }

    // ---- Source
    // Its frames from `first` on, in `window`.
    void load(std::int64_t first, std::size_t frames) noexcept {
        const auto into = window.block().subBlock(0, frames);
        auto status = reader.read ? reader.read(reader.context, first, into) : Status::ok;
        for (std::size_t ch = 0; ch < spec.channels && reader.read && status == Status::ok; ++ch)
            if (!detail::boundedSamples(std::span<const T>(into.channel(ch))))
                status = Status::invalid_argument;
        if (reader.read && status == Status::ok)
            return;
        if (failure == Status::ok)
            failure = status;
        for (std::size_t ch = 0; ch < spec.channels; ++ch)
            std::fill_n(into.channel(ch).data(), frames, T{});
    }
    // The source at places[0, count).
    void read(std::size_t count, AudioBlock<T> into) noexcept {
        const auto& k = kernels();
        const auto first = places[0];
        const auto fastest =
            std::max(1., *std::max_element(rates.begin(), rates.begin() + std::ptrdiff_t(count)));
        bool whole = fastest == 1 && first == std::floor(first);
        for (std::size_t i = 1; i < count && whole; ++i)
            whole = places[i] == first + double(i);
        if (whole) {
            load(std::int64_t(first), count);
            for (std::size_t ch = 0; ch < spec.channels; ++ch)
                k.copy(window.block().channel(ch).data(), into.channel(ch).data(), count);
            return;
        }
        const auto [low, high] =
            std::minmax_element(places.begin(), places.begin() + std::ptrdiff_t(count));
        const auto reach = std::int64_t(detail::MovingSinc<T>::reach(1 / fastest));
        const auto begin = std::int64_t(std::floor(*low)) - reach;
        load(begin, std::size_t(std::int64_t(std::ceil(*high)) + reach + 1 - begin));
        for (std::size_t i = 0; i < count; ++i) {
            const auto range = sinc.weights(places[i], 1 / std::max(1., rates[i]), weights.data());
            for (std::size_t ch = 0; ch < spec.channels; ++ch)
                into.channel(ch)[i] =
                    k.dot(window.block().channel(ch).data() + (range.first - begin), weights.data(),
                          range.count);
        }
    }

    // ---- Kept pitch
    // Every channel added up; the odd ones taken away when they cancel each other out, which the
    // first call, with a negative `opposed`, finds out.
    void mix(std::int64_t first, std::size_t frames, T* into, int& opposed) noexcept {
        load(first, frames);
        const auto& k = kernels();
        const auto add = [&](bool alternate) {
            std::fill_n(into, frames, T{});
            for (std::size_t ch = 0; ch < spec.channels; ++ch)
                k.addScaled(window.block().channel(ch).data(), into, frames,
                            alternate && ch % 2 ? T{-1} : T{1});
        };
        add(opposed > 0);
        if (opposed >= 0)
            return;
        double energy = 0;
        for (std::size_t ch = 0; ch < spec.channels; ++ch) {
            const auto* data = window.block().channel(ch).data();
            energy += double(k.dot(data, data, frames));
        }
        opposed = spec.channels > 1 && double(k.dot(into, into, frames)) < .1 * energy;
        if (opposed)
            add(true);
    }
    // The shift in [from, to] where `among` looks most like `wanted`; of equal ones, the nearest
    // to `centre`.
    [[nodiscard]] std::size_t likest(const T* wanted, const T* among, std::size_t count,
                                     std::size_t from, std::size_t to,
                                     double centre) const noexcept {
        const auto& k = kernels();
        const auto energy = std::max(1e-12, double(k.dot(wanted, wanted, count)));
        double power = double(k.dot(among + from, among + from, count)), best = -1e30;
        auto chosen = from;
        for (auto shift = from; shift <= to; ++shift) {
            const auto away = double(shift) / centre - 1;
            const auto alike = double(k.dot(wanted, among + shift, count)) /
                                   std::sqrt(energy * std::max(1e-12, power)) -
                               .2 * away * away;
            if (alike > best) {
                best = alike;
                chosen = shift;
            }
            if (shift < to)
                power += double(among[shift + count]) * double(among[shift + count]) -
                         double(among[shift]) * double(among[shift]);
        }
        return chosen;
    }
    // Where the next grain starts: near `target`, where the source best goes on from `natural`.
    [[nodiscard]] double nextGrain(double natural, double target) noexcept {
        if (std::abs(natural - target) < 1)
            return natural;
        const auto going = std::int64_t(std::llround(natural));
        const auto length = std::max<std::size_t>(32, std::size_t(double(hop) * step)),
                   search = searchFrames(step * spec.sampleRate), group = groupFrames(step);
        const auto first = std::int64_t(std::llround(target)) - std::int64_t(search);
        const auto start = [&](std::size_t shift) {
            return double(first + std::int64_t(shift)) + (natural - double(going));
        };
        int opposed = -1;
        mix(going, length, reference.data(), opposed);
        if (double(kernels().dot(reference.data(), reference.data(), length)) < 1e-9)
            return start(search);
        mix(first, length + 2 * search, around.data(), opposed);
        // On groups of frames first, then frame by frame around the best one.
        const auto gather = [&](const T* from, T* into, std::size_t groups) {
            for (std::size_t i = 0; i < groups; ++i) {
                T sum{};
                for (std::size_t j = 0; j < group; ++j)
                    sum += from[i * group + j];
                into[i] = sum / T(group);
            }
        };
        const auto groups = length / group, shifts = 2 * search / group;
        gather(reference.data(), coarseReference.data(), groups);
        gather(around.data(), coarseAround.data(), groups + shifts);
        const auto coarse = group * likest(coarseReference.data(), coarseAround.data(), groups, 0,
                                           shifts, double(search) / double(group));
        return start(likest(reference.data(), around.data(), length,
                            coarse > group ? coarse - group : 0,
                            std::min(2 * search, coarse + group), double(search)));
    }

    // ---- Heads
    // The next `count` frames of a head; a stretched one does not go past the end of its hop.
    void play(Head& h, std::size_t count, AudioBlock<T> into) noexcept {
        const auto speed = [&](std::size_t i) { return h.freed ? h.ownSpeed : speeds[i]; };
        if (h.reading == Reading::silent) {
            for (std::size_t ch = 0; ch < spec.channels; ++ch)
                std::fill_n(into.channel(ch).data(), count, T{});
            return;
        }
        if (h.reading == Reading::direct) {
            for (std::size_t i = 0; i < count; ++i) {
                places[i] = h.position;
                rates[i] = std::abs(speed(i)) * step;
                h.position += speed(i) * step;
            }
            read(count, into);
            return;
        }
        if (h.grain == 0)
            // Halfway through its two hops, a grain plays what the position has reached.
            h.entering = nextGrain(h.leaving, h.position + (speed(0) - 1) * double(hop) * step);
        const auto line = [&](double from, AudioBlock<T> block) {
            for (std::size_t i = 0; i < count; ++i) {
                places[i] = from + double(h.grain + i) * step;
                rates[i] = step;
            }
            read(count, block);
        };
        line(h.leaving, into);
        if (h.entering != h.leaving) {
            line(h.entering, second.block());
            for (std::size_t ch = 0; ch < spec.channels; ++ch) {
                auto* out = into.channel(ch).data();
                const auto* in = second.block().channel(ch).data();
                for (std::size_t i = 0; i < count; ++i)
                    out[i] += (in[i] - out[i]) * rising[h.grain + i];
            }
        }
        for (std::size_t i = 0; i < count; ++i)
            h.position += speed(i) * step;
        h.grain += count;
        if (h.grain == hop) {
            h.leaving = h.entering + double(hop) * step;
            h.grain = 0;
        }
    }
    // From here on another head is heard, the current one fading out.
    void change(Reading reading, double position, bool backwards) noexcept {
        old = head;
        head = {};
        head.reading = reading;
        head.position = head.leaving = position;
        fadeLeft = fadeLength;
        if (old.reading != Reading::silent)
            return;
        // A sound that begins there needs no fade.
        bool sounding = false;
        if (reading != Reading::silent) {
            load(backwards ? std::int64_t(std::floor(position)) + 1
                           : std::int64_t(std::ceil(position)) - std::int64_t(before),
                 before);
            for (std::size_t ch = 0; ch < spec.channels; ++ch)
                for (std::size_t i = 0; i < before; ++i)
                    sounding = sounding || window.block().channel(ch)[i] != T{};
        }
        if (!sounding)
            fadeLeft = 0;
    }
    [[nodiscard]] double wrapped(double frame) const noexcept {
        if (loopEnd <= loopFirst || (frame >= loopFirst && frame < loopEnd))
            return frame;
        const auto length = loopEnd - loopFirst, offset = std::fmod(frame - loopFirst, length);
        return loopFirst + (offset < 0 ? offset + length : offset);
    }
    void render(double from, double to, bool keepPitch, AudioBlock<T> out) noexcept {
        const auto frames = out.frames();
        const auto wanted =
            from == 0 && to == 0 ? Reading::silent
            : keepPitch && std::min(from, to) > slowestKept && std::max(from, to) < fastestKept
                ? Reading::stretched
                : Reading::direct;
        for (std::size_t done = 0; done < frames;) {
            const auto speedAt = [&](std::size_t i) {
                return from == to ? to : from + (to - from) * double(done + i) / double(frames);
            };
            if (!fadeLeft && (move.asked || head.reading != wanted)) {
                change(wanted, move.asked ? move.frame : head.position, speedAt(0) < 0);
                move = {};
            }
            auto count = std::min(chunk, frames - done);
            if (head.reading == Reading::stretched)
                count = std::min(count, hop - head.grain);
            if (fadeLeft) {
                count = std::min(count, fadeLeft);
                if (old.reading == Reading::stretched)
                    count = std::min(count, hop - old.grain);
            }
            // Up to the end of the loop. Only an end that is crossed counts.
            // Frame by frame, as heads move: the blocks must not change the rounding.
            Move turn;
            auto next = head.position;
            for (std::size_t i = 0; i < count; ++i) {
                speeds[i] = speedAt(i);
                const auto now = next;
                next += speeds[i] * step;
                if (move.asked) {
                    move.frame += speeds[i] * step;
                    if (move.loops)
                        move.frame = wrapped(move.frame);
                }
                if (loopEnd > loopFirst && !move.asked && head.reading != Reading::silent &&
                    ((speeds[i] > 0 && now < loopEnd && next >= loopEnd) ||
                     (speeds[i] < 0 && now >= loopFirst && next < loopFirst))) {
                    turn = {true, true, wrapped(next)};
                    count = i + 1;
                }
            }
            const auto part = out.subBlock(done, count);
            play(head, count, part);
            if (fadeLeft) {
                play(old, count, fading.block());
                for (std::size_t ch = 0; ch < spec.channels; ++ch) {
                    auto* into = part.channel(ch).data();
                    const auto* leaving = fading.block().channel(ch).data();
                    for (std::size_t i = 0; i < count; ++i)
                        into[i] += (leaving[i] - into[i]) * T(fadeLeft - i) / T(fadeLength + 1);
                }
                fadeLeft -= count;
            }
            if (turn.asked)
                move = turn;
            done += count;
        }
    }
    // Another speed from now on; what is heard leaves at its own.
    void takeSpeed(double speed) noexcept {
        if (!head.freed) {
            head.freed = true;
            head.ownSpeed = lastSpeed;
        }
        lastSpeed = speed;
        moving = true;
    }
    void silence() noexcept {
        const auto at = move.asked ? move.frame : head.position;
        head = {};
        head.position = at;
        move = {};
        fadeLeft = residueLeft = 0;
        lastSpeed = 0;
        moving = false;
        lastHeard = {};
    }
};
template <Sample T>
    requires(!std::is_const_v<T>)
VariableSpeedPlayer<T>::VariableSpeedPlayer() = default;
template <Sample T>
    requires(!std::is_const_v<T>)
VariableSpeedPlayer<T>::~VariableSpeedPlayer() = default;
template <Sample T>
    requires(!std::is_const_v<T>)
VariableSpeedPlayer<T>::VariableSpeedPlayer(VariableSpeedPlayer&&) noexcept = default;
template <Sample T>
    requires(!std::is_const_v<T>)
VariableSpeedPlayer<T>& VariableSpeedPlayer<T>::operator=(VariableSpeedPlayer&&) noexcept = default;
template <Sample T>
    requires(!std::is_const_v<T>)
Status VariableSpeedPlayer<T>::prepare(const ProcessSpec& spec, const VariableSpeedConfig& config,
                                       CpuBackend backend) noexcept {
    if (!spec.isValid() || spec.sampleRate < 8000 || spec.sampleRate > 768000 || spec.channels > 64)
        return Status::invalid_spec;
    const auto fastest = config.maximumSpeed * config.maximumSourceRate / spec.sampleRate;
    if (!(config.maximumSourceRate >= 1000 && config.maximumSourceRate <= 768000) ||
        !(config.maximumSpeed > 0 && fastest <= 64) || config.transitionFrames > 65536)
        return Status::invalid_argument;
    try {
        auto next = std::make_unique<State>();
        auto& s = *next;
        auto status = VectorOps::create(backend, s.ops);
        if (status != Status::ok)
            return status;
        s.spec = spec;
        s.config = config;
        s.fadeLength = config.transitionFrames
                           ? config.transitionFrames
                           : std::max<std::size_t>(16, std::size_t(spec.sampleRate * .003));
        s.sinc.prepare();
        const auto rate = std::max({1., fastest, config.maximumSourceRate / spec.sampleRate});
        s.weights.resize(detail::MovingSinc<T>::maximumWeights(1 / rate) + 1);
        s.hop = std::max<std::size_t>(128, std::size_t(std::llround(spec.sampleRate * .021)));
        s.rising.resize(s.hop);
        for (std::size_t i = 0; i < s.hop; ++i)
            s.rising[i] = T(.5 - .5 * std::cos(std::numbers::pi * double(i) / double(s.hop)));
        // What the longest search compares.
        const auto length = std::max<std::size_t>(
                       32, std::size_t(std::ceil(double(s.hop) * config.maximumSourceRate /
                                                 spec.sampleRate))),
                   searched = length + 2 * State::searchFrames(config.maximumSourceRate);
        s.reference.resize(length);
        s.around.resize(searched);
        s.coarseReference.resize(length / 4 + 1);
        s.coarseAround.resize(searched / 4 + 2);
        const auto direct = std::size_t(std::ceil(double(State::chunk) * rate)) +
                            2 * detail::MovingSinc<T>::reach(1 / rate) + 4;
        for (auto [buffer, frames] :
             {std::pair{&s.window, std::max({searched, direct, State::before})},
              std::pair{&s.fading, State::chunk}, std::pair{&s.second, State::chunk}}) {
            status = buffer->resize(spec.channels, frames);
            if (status != Status::ok)
                return status;
        }
        s.step = 1;
        state_ = std::move(next);
        return Status::ok;
    } catch (...) {
        return Status::allocation_failed;
    }
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status VariableSpeedPlayer<T>::setSource(const WindowReader<T>& reader,
                                         double sourceRate) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    if (!(sourceRate >= 1000 && sourceRate <= s.config.maximumSourceRate))
        return Status::invalid_argument;
    const auto heard = s.lastHeard;
    s.silence();
    s.residue = heard;
    s.residueLeft = s.fadeLength;
    s.reader = reader;
    s.step = sourceRate / s.spec.sampleRate;
    s.loopFirst = s.loopEnd = s.head.position = 0;
    return Status::ok;
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status VariableSpeedPlayer<T>::jump(double frame) noexcept {
    if (!state_)
        return Status::not_prepared;
    if (!validFrame(frame))
        return Status::invalid_argument;
    state_->move = {true, false, frame};
    return Status::ok;
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status VariableSpeedPlayer<T>::start(double frame, double speed) noexcept {
    if (!state_)
        return Status::not_prepared;
    if (!validFrame(frame) || !isFinite(speed) || std::abs(speed) > state_->config.maximumSpeed)
        return Status::invalid_argument;
    state_->move = {true, false, frame};
    state_->takeSpeed(speed);
    return Status::ok;
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status VariableSpeedPlayer<T>::stop(double frame) noexcept {
    return start(frame, 0);
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status VariableSpeedPlayer<T>::setLoop(double first, double end) noexcept {
    if (!state_)
        return Status::not_prepared;
    if (!validFrame(first) || !validFrame(end) || end - first < 16)
        return Status::invalid_argument;
    state_->move.loops = false;
    state_->loopFirst = first;
    state_->loopEnd = end;
    return Status::ok;
}
template <Sample T>
    requires(!std::is_const_v<T>)
void VariableSpeedPlayer<T>::clearLoop() noexcept {
    if (state_) {
        state_->move.loops = false;
        state_->loopFirst = state_->loopEnd = 0;
    }
}
template <Sample T>
    requires(!std::is_const_v<T>)
Status VariableSpeedPlayer<T>::process(double speed, bool keepPitch,
                                       AudioBlock<T> output) noexcept {
    if (!state_)
        return Status::not_prepared;
    auto& s = *state_;
    if (!output.isValid() || !isFinite(speed) || std::abs(speed) > s.config.maximumSpeed)
        return Status::invalid_argument;
    if (output.channels() != s.spec.channels)
        return Status::channel_mismatch;
    if (output.frames() > s.spec.maxBlockFrames)
        return Status::block_too_large;
    if (!output.frames())
        return Status::ok;
    s.failure = Status::ok;
    s.render(s.moving ? s.lastSpeed : speed, speed, keepPitch, output);
    s.lastSpeed = speed;
    s.moving = true;
    const auto left = std::min(s.residueLeft, output.frames());
    for (std::size_t ch = 0; ch < s.spec.channels; ++ch) {
        const auto out = output.channel(ch);
        for (std::size_t i = 0; i < left; ++i)
            out[i] += s.residue[ch] * T(s.residueLeft - i) / T(s.fadeLength + 1);
        s.lastHeard[ch] = out[out.size() - 1];
    }
    s.residueLeft -= left;
    return s.failure;
}
template <Sample T>
    requires(!std::is_const_v<T>)
double VariableSpeedPlayer<T>::position() const noexcept {
    return !state_ ? 0 : state_->move.asked ? state_->move.frame : state_->head.position;
}
template <Sample T>
    requires(!std::is_const_v<T>)
double VariableSpeedPlayer<T>::speed() const noexcept {
    return state_ ? state_->lastSpeed : 0;
}
template <Sample T>
    requires(!std::is_const_v<T>)
void VariableSpeedPlayer<T>::reset() noexcept {
    if (state_)
        state_->silence();
}
template <Sample T>
    requires(!std::is_const_v<T>)
CpuBackend VariableSpeedPlayer<T>::backend() const noexcept {
    return state_ ? state_->ops.backend() : CpuBackend::scalar;
}
template class VariableSpeedPlayer<float>;
template class VariableSpeedPlayer<double>;
} // namespace cydsp
