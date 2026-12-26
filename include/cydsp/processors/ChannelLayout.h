#pragma once
#include "cydsp/spatial/SpatialMath.h"
#include <cstdint>
#include <string_view>
namespace cydsp {
// Where a channel is heard. The numbers never change meaning; other speakers, such as heights,
// can be added after them.
enum class Speaker : std::uint32_t {
    mono = 0,
    left = 1,
    right = 2,
    centre = 3,
    lfe = 4,
    surroundLeft = 5,
    surroundRight = 6,
    backLeft = 7,
    backRight = 8
};
// "M", "L", "R", "C", "LFE", "Ls", "Rs", "Lb", "Rb"; empty for an unknown value.
[[nodiscard]] std::string_view speakerName(Speaker) noexcept;
// One speaker per channel, in channel order, each at most once. Nothing limits a layout to the
// named ones nor to eight channels: a caller can describe its own over an array it owns.
struct ChannelLayout {
    std::string_view name;
    std::span<const Speaker> speakers;
    [[nodiscard]] constexpr std::size_t channels() const noexcept {
        return speakers.size();
    }
    // The channel of a speaker, or channels() when the layout does not have it.
    [[nodiscard]] constexpr std::size_t find(Speaker speaker) const noexcept {
        std::size_t channel = 0;
        while (channel < speakers.size() && speakers[channel] != speaker)
            ++channel;
        return channel;
    }
};
namespace detail {
template <Speaker... order> inline constexpr Speaker speakerOrder[]{order...};
}
namespace channelLayouts {
using enum Speaker;
inline constexpr ChannelLayout monophonic{"mono", detail::speakerOrder<mono>},
    stereo{"stereo", detail::speakerOrder<left, right>},
    lcr{"lcr", detail::speakerOrder<left, right, centre>},
    quad{"quad", detail::speakerOrder<left, right, surroundLeft, surroundRight>},
    surround50{"5.0", detail::speakerOrder<left, right, centre, surroundLeft, surroundRight>},
    surround51{"5.1", detail::speakerOrder<left, right, centre, lfe, surroundLeft, surroundRight>},
    surround70{"7.0", detail::speakerOrder<left, right, centre, backLeft, backRight, surroundLeft,
                                           surroundRight>},
    surround71{"7.1", detail::speakerOrder<left, right, centre, lfe, backLeft, backRight,
                                           surroundLeft, surroundRight>};
} // namespace channelLayouts
// The eight named layouts, from mono to 7.1. The names and orders are shared with CyAL and
// CyAudioCore.
[[nodiscard]] std::span<const ChannelLayout> namedLayouts() noexcept;
// The layout with exactly this name, or null.
[[nodiscard]] const ChannelLayout* findLayout(std::string_view name) noexcept;
// The gains from one layout to another, output-major as ChannelMatrix expects them. The size
// must be from.channels() * to.channels().
//   - A speaker of both layouts is kept as it is.
//   - A missing centre goes to left and right at -3 dB.
//   - A missing surround or back goes to the other one of its side, else to its front at -3 dB.
//   - The LFE is dropped without an LFE to receive it.
//   - Mono goes to left and right at full level.
//   - To mono, the sound is reduced to stereo and each side counts for half.
// For channels without a position, use defaultChannelMatrix.
[[nodiscard]] Status layoutMatrix(const ChannelLayout& from, const ChannelLayout& to,
                                  std::span<double> coefficients) noexcept;
// Unit directions from the listener, ready for VbapLayout: left and right at 30 degrees, the
// surrounds at 110, or at 90 with backs at 135 (ITU-R BS.2051). Mono is in front. The LFE has no
// direction: it gets the zero vector and does not belong in a VBAP layout.
[[nodiscard]] Status speakerDirections(const ChannelLayout&, std::span<Vec3>) noexcept;
// Channel weights for LoudnessConfig, by the position rule of ITU-R BS.1770: 1.41 between 60 and
// 120 degrees to a side, 0 for the LFE, else 1. The backs of a 7.1 therefore count for 1.
[[nodiscard]] Status loudnessWeights(const ChannelLayout&, std::span<double>) noexcept;
} // namespace cydsp
