---
id: api-processors-generators
title: Generators
description: Oscillators, linear and exponential ADSR envelopes, with sample and block processing.
section: API reference
kind: api
order: 1154
revision: 1
parent: api-processors
symbol: cydsp::AdsrParameters
---

Oscillators, linear and exponential ADSR envelopes, with sample and block processing.

## Include {#include}

```cpp
#include <cydsp/processors/Generators.h>
```

[Usage and contracts](doc:synthesis) · [Common processing rules](doc:contracts)

## `AdsrParameters` {#symbol-adsrparameters}

```cpp
struct AdsrParameters;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `attackSeconds` | `double` | `0.01` | Duration or position in seconds. |
| `decaySeconds` | `double` | `0.1` | Duration or position in seconds. |
| `sustain` | `double` | `0.7` | Value/configuration in the declared type; apply the linked module contract. |
| `releaseSeconds` | `double` | `0.2` | Duration or position in seconds. |

## `Adsr` {#symbol-adsr}

```cpp
class Adsr;
```

### `Adsr::prepare` {#symbol-adsr-prepare}

```cpp
Status prepare(double sampleRate) noexcept;
```

Prepare outside the audio callback; check Status before using the new configuration.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sampleRate` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |

Return: `Status` — Check Status; ok reports success.

### `Adsr::setParameters` {#symbol-adsr-setparameters}

```cpp
Status setParameters(const AdsrParameters&) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const AdsrParameters &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `Adsr::reset` {#symbol-adsr-reset}

```cpp
void reset() noexcept;
```

Clear/restart signal history while retaining prepared storage; parameters and transition behavior follow the module contract.

### `Adsr::noteOn` {#symbol-adsr-noteon}

```cpp
void noteOn() noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

### `Adsr::noteOff` {#symbol-adsr-noteoff}

```cpp
void noteOff() noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

### `Adsr::next` {#symbol-adsr-next}

```cpp
double next() noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `Adsr::process` {#symbol-adsr-process}

```cpp
void process(std::span<float> output) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `output` | `std::span<float>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |

### `Adsr::process` {#symbol-adsr-process-2}

```cpp
void process(std::span<double> output) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `output` | `std::span<double>` | — | Borrowed contiguous range with the element type and constness shown; preserve its lifetime. |

### `Adsr::active` {#symbol-adsr-active}

```cpp
bool active() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `bool` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `Adsr::value` {#symbol-adsr-value}

```cpp
double value() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `ExponentialAdsrParameters` {#symbol-exponentialadsrparameters}

```cpp
struct ExponentialAdsrParameters;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `attackTimeConstant` | `double` | `0.007` | Value/configuration in the declared type; apply the linked module contract. |
| `decayTimeConstant` | `double` | `0.02` | Value/configuration in the declared type; apply the linked module contract. |
| `sustain` | `double` | `0.7` | Value/configuration in the declared type; apply the linked module contract. |
| `releaseTimeConstant` | `double` | `0.04` | Value/configuration in the declared type; apply the linked module contract. |
| `attackTarget` | `double` | `1.3` | Value/configuration in the declared type; apply the linked module contract. |
| `decayTolerance` | `double` | `1e-4` | Value/configuration in the declared type; apply the linked module contract. |
| `releaseFloor` | `double` | `1e-5` | Value/configuration in the declared type; apply the linked module contract. |

## `PreparedExponentialAdsr` {#symbol-preparedexponentialadsr}

```cpp
class PreparedExponentialAdsr;
```

### `PreparedExponentialAdsr::prepare` {#symbol-preparedexponentialadsr-prepare}

```cpp
Status prepare(double sampleRate, std::size_t stepFrames = 1) noexcept;
```

Prepare outside the audio callback; check Status before using the new configuration.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sampleRate` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `stepFrames` | `std::size_t` | `1` | Frame count or offset; one frame contains one sample per channel. |

Return: `Status` — Check Status; ok reports success.

### `PreparedExponentialAdsr::setParameters` {#symbol-preparedexponentialadsr-setparameters}

```cpp
Status setParameters(const ExponentialAdsrParameters&) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const ExponentialAdsrParameters &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

### `PreparedExponentialAdsr::parameters` {#symbol-preparedexponentialadsr-parameters}

```cpp
const ExponentialAdsrParameters& parameters() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `const ExponentialAdsrParameters &` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `PreparedExponentialAdsr::stepFrames` {#symbol-preparedexponentialadsr-stepframes}

```cpp
std::size_t stepFrames() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `std::size_t` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `EnvelopeStage` {#symbol-envelopestage}

```cpp
enum class EnvelopeStage { idle, attack, decay, sustain, release };
```

## `ExponentialAdsrState` {#symbol-exponentialadsrstate}

```cpp
struct ExponentialAdsrState;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `format` | `StateFormat` | — | Value/configuration in the declared type; apply the linked module contract. |
| `stage` | `EnvelopeStage` | `EnvelopeStage::idle` | Value/configuration in the declared type; apply the linked module contract. |
| `level` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |

## `ExponentialAdsr` {#symbol-exponentialadsr}

```cpp
class ExponentialAdsr;
```

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `stateFormat` | `StateFormat` | `{StateKind::exponentialAdsr, StatePrecision::float64, 1}` | Value/configuration in the declared type; apply the linked module contract. |

### `ExponentialAdsr::noteOn` {#symbol-exponentialadsr-noteon}

```cpp
void noteOn() noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

### `ExponentialAdsr::noteOff` {#symbol-exponentialadsr-noteoff}

```cpp
void noteOff() noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

### `ExponentialAdsr::reset` {#symbol-exponentialadsr-reset}

```cpp
void reset() noexcept;
```

Clear/restart signal history while retaining prepared storage; parameters and transition behavior follow the module contract.

### `ExponentialAdsr::next` {#symbol-exponentialadsr-next}

```cpp
CYDSP_ALWAYS_INLINE double next(const PreparedExponentialAdsr& prepared) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `prepared` | `const PreparedExponentialAdsr &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `ExponentialAdsr::next` {#symbol-exponentialadsr-next-2}

```cpp
double next(const PreparedExponentialAdsr&, double fraction) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const PreparedExponentialAdsr &` | — | Value/configuration in the declared type; apply the linked module contract. |
| `fraction` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `ExponentialAdsr::value` {#symbol-exponentialadsr-value}

```cpp
double value() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `ExponentialAdsr::stage` {#symbol-exponentialadsr-stage}

```cpp
EnvelopeStage stage() const noexcept;
```

Stage outside realtime processing; retained assets/contexts must satisfy the transition lifetime.

Return: `EnvelopeStage` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `ExponentialAdsr::active` {#symbol-exponentialadsr-active}

```cpp
bool active() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `bool` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `ExponentialAdsr::saveState` {#symbol-exponentialadsr-savestate}

```cpp
ExponentialAdsrState saveState() const noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

Return: `ExponentialAdsrState` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `ExponentialAdsr::restoreState` {#symbol-exponentialadsr-restorestate}

```cpp
Status restoreState(const ExponentialAdsrState&) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const ExponentialAdsrState &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

## `prepare` {#symbol-prepare}

```cpp
inline Status PreparedExponentialAdsr::prepare(double sampleRate, std::size_t stepFrames) noexcept;
```

Prepare outside the audio callback; check Status before using the new configuration.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sampleRate` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |
| `stepFrames` | `std::size_t` | `1` | Frame count or offset; one frame contains one sample per channel. |

Return: `Status` — Check Status; ok reports success.

## `setParameters` {#symbol-setparameters}

```cpp
inline Status PreparedExponentialAdsr::setParameters(const ExponentialAdsrParameters& p) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `p` | `const ExponentialAdsrParameters &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

## `next` {#symbol-next}

```cpp
inline double ExponentialAdsr::next(const PreparedExponentialAdsr& prepared, double fraction) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `prepared` | `const PreparedExponentialAdsr &` | — | Value/configuration in the declared type; apply the linked module contract. |
| `fraction` | `double` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `double` — Returned value/view; respect borrowed lifetime and the units named by this API.

## `restoreState` {#symbol-restorestate}

```cpp
inline Status ExponentialAdsr::restoreState(const ExponentialAdsrState& state) noexcept;
```

Use the declared inputs and returned type with the module contract below; getters do not synchronize access.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `state` | `const ExponentialAdsrState &` | — | Value/configuration in the declared type; apply the linked module contract. |

Return: `Status` — Check Status; ok reports success.

## `Waveform` {#symbol-waveform}

```cpp
enum class Waveform { sine, triangle, saw, square, whiteNoise };
```

## `Oscillator` {#symbol-oscillator}

```cpp
template <Sample T> class Oscillator;
```

### `Oscillator::prepare` {#symbol-oscillator-prepare}

```cpp
Status prepare(const ProcessSpec&) noexcept;
```

Prepare outside the audio callback; check Status before using the new configuration.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `argument 1` | `const ProcessSpec &` | — | Prepared rate, maximum block size and channel count. |

Return: `Status` — Check Status; ok reports success.

### `Oscillator::setFrequency` {#symbol-oscillator-setfrequency}

```cpp
Status setFrequency(double hz) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `hz` | `double` | — | Frequency in Hz; use the supported sample-rate/Nyquist range. |

Return: `Status` — Check Status; ok reports success.

### `Oscillator::setWaveform` {#symbol-oscillator-setwaveform}

```cpp
void setWaveform(Waveform value) noexcept;
```

Apply control on the processing owner between calls, or under the explicit producer contract. Check any returned Status.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `value` | `Waveform` | — | Value/configuration in the declared type; apply the linked module contract. |

### `Oscillator::reset` {#symbol-oscillator-reset}

```cpp
void reset(double phase = 0) noexcept;
```

Clear/restart signal history while retaining prepared storage; parameters and transition behavior follow the module contract.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `phase` | `double` | `0` | Value/configuration in the declared type; apply the linked module contract. |

### `Oscillator::next` {#symbol-oscillator-next}

```cpp
T next() noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

Return: `T` — Returned value/view; respect borrowed lifetime and the units named by this API.

### `Oscillator::process` {#symbol-oscillator-process}

```cpp
Status process(AudioBlock<T> output, bool add = false) noexcept;
```

Advances signal state for the supplied samples. Respect prepared dimensions, alias rules and owner serialization.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `output` | `AudioBlock<T>` | — | Borrowed planar audio view; its sample constness determines writable access. |
| `add` | `bool` | `false` | Explicit true/false option or predicate. |

Return: `Status` — Check Status; ok reports success.
