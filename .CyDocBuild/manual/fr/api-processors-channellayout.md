---
id: api-processors-channellayout
title: ChannelLayout
description: Formats d’enceintes nommés, matrices de conversion, directions des enceintes et poids de sonie.
section: Référence API
kind: api
order: 1136
sourceRevision: 1
parent: api-processors
symbol: cydsp::ChannelLayout
---

Formats d’enceintes nommés, matrices de conversion, directions des enceintes et poids de sonie.

## Inclusion {#include}

```cpp
#include <cydsp/processors/ChannelLayout.h>
```

[Utilisation et contrats](doc:mixing) · [Règles communes de traitement](doc:contracts)

## `Speaker` {#symbol-speaker}

```cpp
enum class Speaker { mono = 0, left = 1, right = 2, centre = 3, lfe = 4, surroundLeft = 5, surroundRight = 6, backLeft = 7, backRight = 8 };
```

## `speakerName` {#symbol-speakername}

```cpp
std::string_view speakerName(Speaker) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `Speaker` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `std::string_view` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `ChannelLayout` {#symbol-channellayout}

```cpp
struct ChannelLayout;
```

| Champ | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `name` | `std::string_view` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `speakers` | `std::span<const Speaker>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |

### `ChannelLayout::channels` {#symbol-channellayout-channels}

```cpp
constexpr std::size_t channels() const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `std::size_t` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

### `ChannelLayout::find` {#symbol-channellayout-find}

```cpp
constexpr std::size_t find(Speaker speaker) const noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `speaker` | `Speaker` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `std::size_t` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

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

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

Retour : `std::span<const ChannelLayout>` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `findLayout` {#symbol-findlayout}

```cpp
const ChannelLayout* findLayout(std::string_view name) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `name` | `std::string_view` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |

Retour : `const ChannelLayout *` — Valeur/vue retournée ; respecter la durée de vie empruntée et les unités indiquées par l’API.

## `layoutMatrix` {#symbol-layoutmatrix}

```cpp
Status layoutMatrix(const ChannelLayout& from, const ChannelLayout& to, std::span<double> coefficients) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `from` | `const ChannelLayout &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `to` | `const ChannelLayout &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `coefficients` | `std::span<double>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

## `speakerDirections` {#symbol-speakerdirections}

```cpp
Status speakerDirections(const ChannelLayout&, std::span<Vec3>) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `const ChannelLayout &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `argument 2` | `std::span<Vec3>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |

Retour : `Status` — Vérifier Status ; ok indique le succès.

## `loudnessWeights` {#symbol-loudnessweights}

```cpp
Status loudnessWeights(const ChannelLayout&, std::span<double>) noexcept;
```

Utiliser les entrées et le type retourné selon le contrat du module lié ; les getters ne synchronisent pas les accès.

| Paramètre | Type | Défaut | Sens |
| --- | --- | --- | --- |
| `argument 1` | `const ChannelLayout &` | — | Valeur/configuration du type déclaré ; appliquer le contrat du module lié. |
| `argument 2` | `std::span<double>` | — | Plage contiguë empruntée de type/constance indiqués ; conserver sa durée de vie. |

Retour : `Status` — Vérifier Status ; ok indique le succès.
