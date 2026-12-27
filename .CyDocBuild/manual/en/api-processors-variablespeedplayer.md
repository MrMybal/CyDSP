---
id: api-processors-variablespeedplayer
title: VariableSpeedPlayer
description: Plays a sound at any speed, backwards included, with the pitch kept or not.
section: API reference
kind: api
order: 1179
revision: 1
parent: api-processors
symbol: cydsp::VariableSpeedPlayer
---

Plays a sound at any speed, backwards included, with the pitch kept or not.

## Include {#include}

```cpp
#include <cydsp/processors/VariableSpeedPlayer.h>
```

[Usage and contracts](doc:playback) · [Common processing rules](doc:contracts)

## `WindowReader` {#symbol-windowreader}

```cpp
template <Sample T> struct WindowReader;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `context` | `void *` | `nullptr` | Borrowed callback context; the application owns lifetime and synchronization. |
| `read` | `Status (*)(void *, std::int64_t, AudioBlock<T>) noexcept` | `nullptr` | Borrowed planar audio view; its sample constness determines writable access. |

## `VariableSpeedConfig` {#symbol-variablespeedconfig}

```cpp
struct VariableSpeedConfig;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `maximumSourceRate` | `double` | `192000` | Value/configuration in the declared type; apply the linked module contract. |
| `maximumSpeed` | `double` | `8` | Value/configuration in the declared type; apply the linked module contract. |
| `transitionFrames` | `std::size_t` | `0` | Frame count or offset; one frame contains one sample per channel. |

## `VariableSpeedPlayer` {#symbol-variablespeedplayer}

```cpp
template <Sample T> requires(!std::is_const_v<T>) class VariableSpeedPlayer;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `slowestKept` | `double` | `0.3` | Value/configuration in the declared type; apply the linked module contract. |
| `fastestKept` | `double` | `3` | Value/configuration in the declared type; apply the linked module contract. |

### `VariableSpeedPlayer::VariableSpeedPlayer<T>` {#symbol-variablespeedplayer-variablespeedplayer-t}

```cpp
VariableSpeedPlayer();
```

Construct an instance; prepare it before processing when the API requires preparation.

### `VariableSpeedPlayer::~VariableSpeedPlayer<T>` {#symbol-variablespeedplayer-variablespeedplayer-t-2}

```cpp
~VariableSpeedPlayer();
```

Destroy only when no processing or borrowed users remain; destruction may release storage.

### `VariableSpeedPlayer::VariableSpeedPlayer<T>` {#symbol-variablespeedplayer-variablespeedplayer-t-3}

```cpp
VariableSpeedPlayer(VariableSpeedPlayer&&) noexcept;
```

Construct an instance; prepare it before processing when the API requires preparation.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `VariableSpeedPlayer<T> &&` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

### `VariableSpeedPlayer::operator=` {#symbol-variablespeedplayer-operator}

```cpp
VariableSpeedPlayer& operator=(VariableSpeedPlayer&&) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `VariableSpeedPlayer<T> &&` | — | Mutable reference; inspect the declaration and guide for output/state ownership. |

Return: `VariableSpeedPlayer<T> &` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `VariableSpeedPlayer::prepare` {#symbol-variablespeedplayer-prepare}

```cpp
Status prepare(const ProcessSpec& output, const VariableSpeedConfig& = {}, CpuBackend = CpuBackend::automatic) noexcept;
```

Prepare outside the audio callback; check Status before using the new configuration.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `output` | `const ProcessSpec &` | — | Prepared rate, maximum block size and channel count. |
| `argument 2` | `const VariableSpeedConfig &` | `{}` | Value/configuration in the declared type; apply the linked module contract. |
| `argument 3` | `CpuBackend` | `CpuBackend::automatic` | Compiled CPU/OS-supported kernel choice; automatic selects during preparation. |

Return: `Status` — Check Status; ok reports success.

### `VariableSpeedPlayer::setSource` {#symbol-variablespeedplayer-setsource}

```cpp
Status setSource(const WindowReader<T>&, double sourceRate) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const WindowReader<T> &` | — | Value/configuration in the declared type; apply the linked module contract. |
| `sourceRate` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `VariableSpeedPlayer::jump` {#symbol-variablespeedplayer-jump}

```cpp
Status jump(double frame) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `frame` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `VariableSpeedPlayer::start` {#symbol-variablespeedplayer-start}

```cpp
Status start(double frame, double speed) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `frame` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `speed` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `VariableSpeedPlayer::stop` {#symbol-variablespeedplayer-stop}

```cpp
Status stop(double frame) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `frame` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `VariableSpeedPlayer::setLoop` {#symbol-variablespeedplayer-setloop}

```cpp
Status setLoop(double first, double end) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `first` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `end` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `VariableSpeedPlayer::clearLoop` {#symbol-variablespeedplayer-clearloop}

```cpp
void clearLoop() noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

### `VariableSpeedPlayer::process` {#symbol-variablespeedplayer-process}

```cpp
Status process(double speed, bool keepPitch, AudioBlock<T> output) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `speed` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |
| `keepPitch` | `bool` | — | Explicit true/false option or predicate. |
| `output` | `AudioBlock<T>` | — | Borrowed planar audio view; its sample constness determines writable access. |

Return: `Status` — Check Status; ok reports success.

### `VariableSpeedPlayer::position` {#symbol-variablespeedplayer-position}

```cpp
double position() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `VariableSpeedPlayer::speed` {#symbol-variablespeedplayer-speed}

```cpp
double speed() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `VariableSpeedPlayer::reset` {#symbol-variablespeedplayer-reset}

```cpp
void reset() noexcept;
```

Clear/restart signal history while retaining prepared storage; parameters and transition behavior follow the module contract.

### `VariableSpeedPlayer::backend` {#symbol-variablespeedplayer-backend}

```cpp
CpuBackend backend() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `CpuBackend` — Returned value/view; respect borrowed lifetime and the units named by this API.
