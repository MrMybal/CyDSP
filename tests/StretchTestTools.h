#pragma once
// Feeds a stretcher as a read-ahead host does, whatever the block sizes.
#include <algorithm>
#include <cmath>
#include <cydsp/CyDSP.h>
#include <random>
#include <stdexcept>
#include <vector>
namespace stretchtest {
using namespace cydsp;
template <class T> using Sound = std::vector<std::vector<T>>;
enum class Feed { latency, needed, plenty };
struct Blocks {
    std::uint64_t first = 0;
    std::size_t frames = 48000, largest = 512;
    bool irregular = false;
    Feed feed = Feed::latency;
};
template <class T> T sampleOf(const std::vector<T>& channel, std::int64_t frame) {
    return frame >= 0 && frame < std::int64_t(channel.size()) ? channel[std::size_t(frame)] : T{};
}
template <class T> struct Pointers {
    explicit Pointers(Sound<T>& sound, std::size_t offset = 0) {
        for (auto& channel : sound)
            data.push_back(channel.data() + offset);
    }
    std::vector<T*> data;
};
// Frames [first, first + count) of a sound, silent outside it.
template <class T> Sound<T> window(const Sound<T>& sound, std::int64_t first, std::size_t count) {
    Sound<T> result(sound.size(), std::vector<T>(count));
    for (std::size_t ch = 0; ch < sound.size(); ++ch)
        for (std::size_t i = 0; i < count; ++i)
            result[ch][i] = sampleOf(sound[ch], first + std::int64_t(i));
    return result;
}
inline void check(Status status, const char* message) {
    if (status != Status::ok)
        throw std::runtime_error(std::string("clip stretch: ") + message + ", status " +
                                 std::to_string(int(status)));
}
// Adds to `output` what one run of blocks gives. `jump`: prime() first.
template <class T>
void play(ClipStretch<T>& stretch, const Sound<T>& sound, const StretchTimeline& timeline,
          const Blocks& blocks, Sound<T>& output, bool jump = true) {
    std::mt19937 random(blocks.irregular ? 5 : 1);
    const auto end = [&](std::uint64_t outputEnd) {
        if (blocks.feed == Feed::needed)
            return std::int64_t(stretch.inputNeeded(timeline, outputEnd));
        const auto at =
            timeline.at(timeline.context, double(outputEnd + stretch.outputLatency())).sourceFrame;
        return std::int64_t(std::floor(at)) + (blocks.feed == Feed::plenty ? 3000 : 0);
    };
    if (jump) {
        const auto target = std::int64_t(
            std::floor(timeline.at(timeline.context, double(blocks.first)).sourceFrame));
        const auto first = target - std::int64_t(stretch.inputLatency());
        auto history =
            window(sound, first, std::size_t(std::max(end(blocks.first), target) - first));
        check(stretch.prime({Pointers<T>(history).data.data(), history.size(), history[0].size()},
                            timeline, blocks.first),
              "prime");
    }
    output.resize(sound.size());
    const auto start = output[0].size();
    for (auto& channel : output)
        channel.resize(start + blocks.frames);
    for (std::size_t done = 0; done < blocks.frames;) {
        const auto count =
            std::min(blocks.frames - done,
                     blocks.irregular ? 1 + random() % blocks.largest : blocks.largest);
        const auto from = stretch.nextInputFrame();
        const auto to = std::max(from, end(stretch.nextOutputFrame() + count));
        auto input = window(sound, from, std::size_t(to - from));
        check(stretch.process({Pointers<T>(input).data.data(), input.size(), input[0].size()},
                              {Pointers<T>(output, start + done).data.data(), output.size(), count},
                              timeline),
              "process");
        done += count;
    }
}
inline double rms(const double* data, std::size_t count) {
    double sum = 0;
    for (std::size_t i = 0; i < count; ++i)
        sum += data[i] * data[i];
    return std::sqrt(sum / double(count));
}
// Short decaying bursts at regular places: a drum loop reduced to its attacks.
template <class T>
Sound<T> bursts(std::size_t channels, std::size_t frames, const std::vector<std::size_t>& attacks,
                unsigned seed = 3) {
    Sound<T> sound(channels, std::vector<T>(frames));
    for (std::size_t hit = 0; hit < attacks.size(); ++hit) {
        std::mt19937 random(seed + unsigned(hit));
        std::uniform_real_distribution<double> noise(-1, 1);
        for (std::size_t i = 0; i < 6000 && attacks[hit] + i < frames; ++i) {
            const auto value = (i ? .5 * noise(random) : .8) * std::exp(-double(i) / 900);
            for (std::size_t ch = 0; ch < channels; ++ch)
                sound[ch][attacks[hit] + i] += T(value * (1 - .1 * double(ch)));
        }
    }
    return sound;
}
// The first sample past a fifth of the peak, around a place; -1 without any sound.
template <class T>
std::int64_t attackNear(const std::vector<T>& channel, double place, std::int64_t reach) {
    double peak = 0;
    const auto first = std::int64_t(place) - reach, last = std::int64_t(place) + reach;
    for (auto i = first; i <= last; ++i)
        peak = std::max(peak, std::abs(double(sampleOf(channel, i))));
    for (auto i = first; i <= last && peak > 0; ++i)
        if (std::abs(double(sampleOf(channel, i))) > .2 * peak)
            return i;
    return -1;
}
} // namespace stretchtest
