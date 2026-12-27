#pragma once
#include "cydsp/core/Types.h"
#include <cstdint>
namespace cydsp {
// A saved state holds the plain values needed to continue a signal in another instance: no
// pointer, no object bytes. The numbers below never change meaning, so a host may write the
// fields one by one outside the module; restoreState checks them again on the way back.
enum class StateKind : std::uint32_t { biquad = 1, exponentialAdsr = 2, delay = 3 };
enum class StatePrecision : std::uint32_t { float32 = 1, float64 = 2 };
// The default format matches no processor: a state has to come from saveState or be filled in.
struct StateFormat {
    StateKind kind{};
    StatePrecision precision{};
    std::uint32_t version = 0;
};
template <Sample T>
inline constexpr StatePrecision statePrecision =
    std::same_as<std::remove_const_t<T>, float> ? StatePrecision::float32 : StatePrecision::float64;
// unsupported_format: another kind of processor or another precision.
// incompatible_version: same processor, but its fields changed meaning since.
[[nodiscard]] constexpr Status checkStateFormat(const StateFormat& saved,
                                                const StateFormat& expected) noexcept {
    if (saved.kind != expected.kind || saved.precision != expected.precision)
        return Status::unsupported_format;
    return saved.version == expected.version ? Status::ok : Status::incompatible_version;
}
} // namespace cydsp
