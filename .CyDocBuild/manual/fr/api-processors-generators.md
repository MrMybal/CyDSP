---
id: api-processors-generators
title: Generators
description: Oscillateurs, enveloppes ADSR linéaires et exponentielles, avec traitement par échantillon et par bloc.
section: Référence API
kind: api
order: 1149
sourceRevision: 1
parent: api-processors
symbol: cydsp::AdsrParameters
---

Oscillateurs, enveloppes ADSR linéaires et exponentielles, avec traitement par échantillon et par bloc.

## Inclusion {#include}

```cpp
#include <cydsp/processors/Generators.h>
```

[Utilisation et contrats](doc:synthesis) · [Règles communes de traitement](doc:contracts)

## `AdsrParameters` {#symbol-adsrparameters}

```cpp
struct AdsrParameters;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `attackSeconds` | `double` | `0.01` | Durée ou position en secondes. |
| `decaySeconds` | `double` | `0.1` | Durée ou position en secondes. |
| `sustain` | `double` | `0.7` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `releaseSeconds` | `double` | `0.2` | Durée ou position en secondes. |

## `Adsr` {#symbol-adsr}

```cpp
class Adsr;
```

### `Adsr::prepare` {#symbol-adsr-prepare}

```cpp
Status prepare(double sampleRate) noexcept;
```

Préparer hors callback audio ; vérifier Status avant d’utiliser la nouvelle configuration.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `sampleRate` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `Adsr::setParameters` {#symbol-adsr-setparameters}

```cpp
Status setParameters(const AdsrParameters&) noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `const AdsrParameters &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `Adsr::reset` {#symbol-adsr-reset}

```cpp
void reset() noexcept;
```

Effacer/redémarrer l’historique en conservant le stockage préparé ; paramètres et transitions suivent le contrat du module.

### `Adsr::noteOn` {#symbol-adsr-noteon}

```cpp
void noteOn() noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

### `Adsr::noteOff` {#symbol-adsr-noteoff}

```cpp
void noteOff() noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

### `Adsr::next` {#symbol-adsr-next}

```cpp
double next() noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `Adsr::process` {#symbol-adsr-process}

```cpp
void process(std::span<float> output) noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `output` | `std::span<float>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |

### `Adsr::process` {#symbol-adsr-process-2}

```cpp
void process(std::span<double> output) noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `output` | `std::span<double>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |

### `Adsr::active` {#symbol-adsr-active}

```cpp
bool active() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `bool` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `Adsr::value` {#symbol-adsr-value}

```cpp
double value() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `ExponentialAdsrParameters` {#symbol-exponentialadsrparameters}

```cpp
struct ExponentialAdsrParameters;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `attackTimeConstant` | `double` | `0.007` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `decayTimeConstant` | `double` | `0.02` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `sustain` | `double` | `0.7` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `releaseTimeConstant` | `double` | `0.04` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `attackTarget` | `double` | `1.3` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `decayTolerance` | `double` | `1e-4` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `releaseFloor` | `double` | `1e-5` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

## `PreparedExponentialAdsr` {#symbol-preparedexponentialadsr}

```cpp
class PreparedExponentialAdsr;
```

### `PreparedExponentialAdsr::prepare` {#symbol-preparedexponentialadsr-prepare}

```cpp
Status prepare(double sampleRate, std::size_t stepFrames = 1) noexcept;
```

Préparer hors callback audio ; vérifier Status avant d’utiliser la nouvelle configuration.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `sampleRate` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `stepFrames` | `std::size_t` | `1` | Compte ou offset de frames ; une frame contient un échantillon par canal. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `PreparedExponentialAdsr::setParameters` {#symbol-preparedexponentialadsr-setparameters}

```cpp
Status setParameters(const ExponentialAdsrParameters&) noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `const ExponentialAdsrParameters &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `PreparedExponentialAdsr::parameters` {#symbol-preparedexponentialadsr-parameters}

```cpp
const ExponentialAdsrParameters& parameters() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `const ExponentialAdsrParameters &` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `PreparedExponentialAdsr::stepFrames` {#symbol-preparedexponentialadsr-stepframes}

```cpp
std::size_t stepFrames() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `std::size_t` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `EnvelopeStage` {#symbol-envelopestage}

```cpp
enum class EnvelopeStage { idle, attack, decay, sustain, release };
```

## `ExponentialAdsrState` {#symbol-exponentialadsrstate}

```cpp
struct ExponentialAdsrState;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `format` | `StateFormat` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `stage` | `EnvelopeStage` | `EnvelopeStage::idle` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `level` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

## `ExponentialAdsr` {#symbol-exponentialadsr}

```cpp
class ExponentialAdsr;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `stateFormat` | `StateFormat` | `{StateKind::exponentialAdsr, StatePrecision::float64, 1}` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

### `ExponentialAdsr::noteOn` {#symbol-exponentialadsr-noteon}

```cpp
void noteOn() noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

### `ExponentialAdsr::noteOff` {#symbol-exponentialadsr-noteoff}

```cpp
void noteOff() noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

### `ExponentialAdsr::reset` {#symbol-exponentialadsr-reset}

```cpp
void reset() noexcept;
```

Effacer/redémarrer l’historique en conservant le stockage préparé ; paramètres et transitions suivent le contrat du module.

### `ExponentialAdsr::next` {#symbol-exponentialadsr-next}

```cpp
CYDSP_ALWAYS_INLINE double next(const PreparedExponentialAdsr& prepared) noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `prepared` | `const PreparedExponentialAdsr &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `ExponentialAdsr::next` {#symbol-exponentialadsr-next-2}

```cpp
double next(const PreparedExponentialAdsr&, double fraction) noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `const PreparedExponentialAdsr &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `fraction` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `ExponentialAdsr::value` {#symbol-exponentialadsr-value}

```cpp
double value() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `ExponentialAdsr::stage` {#symbol-exponentialadsr-stage}

```cpp
EnvelopeStage stage() const noexcept;
```

Préparer le stage hors traitement temps réel ; respecter la durée de vie des données/contextes de transition.

Retour : `EnvelopeStage` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `ExponentialAdsr::active` {#symbol-exponentialadsr-active}

```cpp
bool active() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `bool` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `ExponentialAdsr::saveState` {#symbol-exponentialadsr-savestate}

```cpp
ExponentialAdsrState saveState() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `ExponentialAdsrState` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `ExponentialAdsr::restoreState` {#symbol-exponentialadsr-restorestate}

```cpp
Status restoreState(const ExponentialAdsrState&) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `const ExponentialAdsrState &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

## `prepare` {#symbol-prepare}

```cpp
inline Status PreparedExponentialAdsr::prepare(double sampleRate, std::size_t stepFrames) noexcept;
```

Préparer hors callback audio ; vérifier Status avant d’utiliser la nouvelle configuration.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `sampleRate` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |
| `stepFrames` | `std::size_t` | `1` | Compte ou offset de frames ; une frame contient un échantillon par canal. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

## `setParameters` {#symbol-setparameters}

```cpp
inline Status PreparedExponentialAdsr::setParameters(const ExponentialAdsrParameters& p) noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `p` | `const ExponentialAdsrParameters &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

## `next` {#symbol-next}

```cpp
inline double ExponentialAdsr::next(const PreparedExponentialAdsr& prepared, double fraction) noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `prepared` | `const PreparedExponentialAdsr &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `fraction` | `double` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `double` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `restoreState` {#symbol-restorestate}

```cpp
inline Status ExponentialAdsr::restoreState(const ExponentialAdsrState& state) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `state` | `const ExponentialAdsrState &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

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

Préparer hors callback audio ; vérifier Status avant d’utiliser la nouvelle configuration.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `const ProcessSpec &` | — | Taux, bloc maximal et nombre de canaux préparés. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `Oscillator::setFrequency` {#symbol-oscillator-setfrequency}

```cpp
Status setFrequency(double hz) noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `hz` | `double` | — | Fréquence en Hz ; respecter la plage de taux/Nyquist autorisée. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

### `Oscillator::setWaveform` {#symbol-oscillator-setwaveform}

```cpp
void setWaveform(Waveform value) noexcept;
```

Appliquer le contrôle sur le propriétaire entre appels, ou selon le contrat producteur explicite. Vérifier le Status éventuel.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `value` | `Waveform` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

### `Oscillator::reset` {#symbol-oscillator-reset}

```cpp
void reset(double phase = 0) noexcept;
```

Effacer/redémarrer l’historique en conservant le stockage préparé ; paramètres et transitions suivent le contrat du module.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `phase` | `double` | `0` | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

### `Oscillator::next` {#symbol-oscillator-next}

```cpp
T next() noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

Retour : `T` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `Oscillator::process` {#symbol-oscillator-process}

```cpp
Status process(AudioBlock<T> output, bool add = false) noexcept;
```

Avance l’état du signal pour les échantillons fournis. Respecter dimensions préparées, alias autorisés et sérialisation du propriétaire.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `output` | `AudioBlock<T>` | — | Vue audio planaire empruntée ; la constance des échantillons détermine l’accès en écriture. |
| `add` | `bool` | `false` | Option ou prédicat vrai/faux explicite. |

Retour : `Status` — Vérifier Status ; ok indique le succès.
