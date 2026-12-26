#include "cydsp/processors/ChannelLayout.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
namespace cydsp {
namespace {
using enum Speaker;
constexpr double minus3Db = std::numbers::sqrt2 / 2;
constexpr std::array<ChannelLayout, 8> named{
    channelLayouts::monophonic, channelLayouts::stereo,     channelLayouts::lcr,
    channelLayouts::quad,       channelLayouts::surround50, channelLayouts::surround51,
    channelLayouts::surround70, channelLayouts::surround71};
// What a speaker needs to take part in a layout: a new one is a new line here.
struct Placement {
    std::string_view name;
    // Degrees to the left; alone is the angle of a surround in a layout without backs.
    double azimuth = 0, alone = 0;
    bool directional = true;
    // Another speaker of the same side that replaces it at full level.
    Speaker twin = mono;
    // The front speakers that receive it at -3 dB otherwise.
    std::array<Speaker, 2> front{mono, mono};
};
constexpr std::array<Placement, 9> placements{
    {{"M"},
     {"L", 30, 30},
     {"R", -30, -30},
     {"C", 0, 0, true, mono, {left, right}},
     {"LFE", 0, 0, false},
     {"Ls", 90, 110, true, backLeft, {left, mono}},
     {"Rs", -90, -110, true, backRight, {right, mono}},
     {"Lb", 135, 135, true, surroundLeft, {left, mono}},
     {"Rb", -135, -135, true, surroundRight, {right, mono}}}};
bool known(Speaker speaker) noexcept {
    return std::size_t(speaker) < placements.size();
}
const Placement& placement(Speaker speaker) noexcept {
    return placements[std::size_t(speaker)];
}
bool valid(const ChannelLayout& layout) noexcept {
    if (layout.speakers.empty())
        return false;
    for (std::size_t i = 0; i < layout.channels(); ++i)
        if (!known(layout.speakers[i]) || layout.find(layout.speakers[i]) != i)
            return false;
    return true;
}
double azimuthOf(const ChannelLayout& layout, Speaker speaker) noexcept {
    const bool backs =
        layout.find(backLeft) < layout.channels() || layout.find(backRight) < layout.channels();
    return backs ? placement(speaker).azimuth : placement(speaker).alone;
}
// Calls add(channel, gain) for each channel that receives this speaker.
template <class Add> void spread(Speaker speaker, const ChannelLayout& to, Add add) noexcept {
    const auto give = [&](Speaker target, double gain) {
        const auto channel = to.find(target);
        if (channel == to.channels())
            return false;
        add(channel, gain);
        return true;
    };
    if (give(speaker, 1))
        return;
    if (speaker == mono) {
        (void)give(left, 1);
        (void)give(right, 1);
        return;
    }
    const auto& place = placement(speaker);
    if (place.twin != mono && give(place.twin, 1))
        return;
    for (const auto front : place.front)
        if (front != mono)
            (void)give(front, minus3Db);
}
} // namespace
std::string_view speakerName(Speaker speaker) noexcept {
    return known(speaker) ? placement(speaker).name : std::string_view{};
}
std::span<const ChannelLayout> namedLayouts() noexcept {
    return named;
}
const ChannelLayout* findLayout(std::string_view name) noexcept {
    for (const auto& layout : named)
        if (layout.name == name)
            return &layout;
    return nullptr;
}
Status layoutMatrix(const ChannelLayout& from, const ChannelLayout& to,
                    std::span<double> coefficients) noexcept {
    if (!valid(from) || !valid(to) || coefficients.size() / from.channels() != to.channels() ||
        coefficients.size() % from.channels())
        return Status::invalid_argument;
    std::fill(coefficients.begin(), coefficients.end(), 0.);
    const bool toMono = to.channels() == 1 && to.speakers[0] == mono;
    for (std::size_t source = 0; source < from.channels(); ++source) {
        const auto speaker = from.speakers[source];
        if (toMono && speaker != mono)
            spread(speaker, channelLayouts::stereo,
                   [&](std::size_t, double gain) { coefficients[source] += gain / 2; });
        else
            spread(speaker, to, [&](std::size_t channel, double gain) {
                coefficients[channel * from.channels() + source] += gain;
            });
    }
    return Status::ok;
}
Status speakerDirections(const ChannelLayout& layout, std::span<Vec3> directions) noexcept {
    if (!valid(layout) || directions.size() != layout.channels())
        return Status::invalid_argument;
    for (std::size_t i = 0; i < directions.size(); ++i) {
        const auto speaker = layout.speakers[i];
        const auto angle = azimuthOf(layout, speaker) * std::numbers::pi / 180;
        directions[i] =
            placement(speaker).directional ? Vec3{std::cos(angle), std::sin(angle), 0} : Vec3{};
    }
    return Status::ok;
}
Status loudnessWeights(const ChannelLayout& layout, std::span<double> weights) noexcept {
    if (!valid(layout) || weights.size() != layout.channels())
        return Status::invalid_argument;
    for (std::size_t i = 0; i < weights.size(); ++i) {
        const auto speaker = layout.speakers[i];
        const auto side = std::abs(azimuthOf(layout, speaker));
        weights[i] = !placement(speaker).directional ? 0 : side >= 60 && side <= 120 ? 1.41 : 1;
    }
    return Status::ok;
}
} // namespace cydsp
