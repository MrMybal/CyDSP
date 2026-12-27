---
id: api-processors-channellayout
title: ChannelLayout
description: Named speaker layouts, conversion matrices, speaker directions and loudness weights.
section: API reference
kind: api
order: 1139
revision: 1
parent: api-processors
symbol: cydsp::ChannelLayout
---

Named speaker layouts, conversion matrices, speaker directions and loudness weights.

## Include {#include}

```cpp
#include <cydsp/processors/ChannelLayout.h>
```

[Usage and contracts](doc:mixing) · [Common processing rules](doc:contracts)

## `Speaker` {#symbol-speaker}

```cpp
enum class Speaker { mono = 0, left = 1, right = 2, centre = 3, lfe = 4, surroundLeft = 5, surroundRight = 6, backLeft = 7, backRight = 8 };
```

## `speakerName` {#symbol-speakername}

```cpp
std::string_view speakerName(Speaker) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `Speaker` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `std::string_view` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `ChannelLayout` {#symbol-channellayout}

```cpp
struct ChannelLayout;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | `std::string_view` | — | Value/configuration in the declared type; apply the linked module contract. |
| `speakers` | `std::span<const Speaker>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |

### `ChannelLayout::channels` {#symbol-channellayout-channels}

```cpp
constexpr std::size_t channels() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `std::size_t` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `ChannelLayout::find` {#symbol-channellayout-find}

```cpp
constexpr std::size_t find(Speaker speaker) const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `speaker` | `Speaker` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `std::size_t` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `channelLayouts::monophonic` {#symbol-channellayouts-monophonic}

```cpp
inline constexpr ChannelLayout monophonic = {"mono", detail::speakerOrder<mono>};
```

## `channelLayouts::stereo` {#symbol-channellayouts-stereo}

```cpp
inline constexpr ChannelLayout stereo = {"stereo", detail::speakerOrder<left, right>};
```

## `channelLayouts::lcr` {#symbol-channellayouts-lcr}

```cpp
inline constexpr ChannelLayout lcr = {"lcr", detail::speakerOrder<left, right, centre>};
```

## `channelLayouts::quad` {#symbol-channellayouts-quad}

```cpp
inline constexpr ChannelLayout quad = {"quad", detail::speakerOrder<left, right, surroundLeft, surroundRight>};
```

## `channelLayouts::surround50` {#symbol-channellayouts-surround50}

```cpp
inline constexpr ChannelLayout surround50 = {"5.0", detail::speakerOrder<left, right, centre, surroundLeft, surroundRight>};
```

## `channelLayouts::surround51` {#symbol-channellayouts-surround51}

```cpp
inline constexpr ChannelLayout surround51 = {"5.1", detail::speakerOrder<left, right, centre, lfe, surroundLeft, surroundRight>};
```

## `channelLayouts::surround70` {#symbol-channellayouts-surround70}

```cpp
inline constexpr ChannelLayout surround70 = {"7.0", detail::speakerOrder<left, right, centre, backLeft, backRight, surroundLeft, surroundRight>};
```

## `channelLayouts::surround71` {#symbol-channellayouts-surround71}

```cpp
inline constexpr ChannelLayout surround71 = {"7.1", detail::speakerOrder<left, right, centre, lfe, backLeft, backRight, surroundLeft, surroundRight>};
```

## `namedLayouts` {#symbol-namedlayouts}

```cpp
std::span<const ChannelLayout> namedLayouts() noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `std::span<const ChannelLayout>` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `findLayout` {#symbol-findlayout}

```cpp
const ChannelLayout* findLayout(std::string_view name) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | `std::string_view` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `const ChannelLayout *` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `layoutMatrix` {#symbol-layoutmatrix}

```cpp
Status layoutMatrix(const ChannelLayout& from, const ChannelLayout& to, std::span<double> coefficients) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `from` | `const ChannelLayout &` | — | Value/configuration in the declared type; apply the linked module contract. |
| `to` | `const ChannelLayout &` | — | Value/configuration in the declared type; apply the linked module contract. |
| `coefficients` | `std::span<double>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |

Return: `Status` — Check Status; ok reports success.

## `speakerDirections` {#symbol-speakerdirections}

```cpp
Status speakerDirections(const ChannelLayout&, std::span<Vec3>) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const ChannelLayout &` | — | Value/configuration in the declared type; apply the linked module contract. |
| `argument 2` | `std::span<Vec3>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |

Return: `Status` — Check Status; ok reports success.

## `loudnessWeights` {#symbol-loudnessweights}

```cpp
Status loudnessWeights(const ChannelLayout&, std::span<double>) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const ChannelLayout &` | — | Value/configuration in the declared type; apply the linked module contract. |
| `argument 2` | `std::span<double>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |

Return: `Status` — Check Status; ok reports success.
