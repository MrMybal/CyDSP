---
id: installation
title: Compiler et lier CyDSP
description: Compiler les bibliothèques statiques et utiliser leurs cibles CMake.
section: Bien démarrer
kind: guide
order: 1
sourceRevision: 9
previous: overview
next: quickstart
parent: overview
---

## Prérequis {#requirements}

Utilisez CMake 3.24 ou ultérieur et un compilateur C++20. Clonez le [dépôt source](https://github.com/MrMybal/CyDSP). Python sert uniquement aux scripts utilitaires du dépôt. Cinq adaptations numériques figées et leurs notices sont incluses ; la configuration ne les télécharge pas.

| Fonctionnalités utilisées | Dépendances |
| --- | --- |
| [Filtres par échantillon](doc:filters#sample), [formes d’onde pilotées en phase](doc:synthesis#phase), enveloppes exponentielles et [cellules de retard](doc:delay#cells) | Les en-têtes C++20 installés suffisent pour ces primitives et leur préparation. |
| Processeurs par blocs, [lecture de clips](doc:playback), [analyse d’un son entier](doc:analysis#whole-sound), [modèles sonores](doc:sound-models) et [réseaux denses](doc:neural-networks) | Liez `CyDSP::CyDSP`. |
| [TimeStretch](doc:pitch#engines) avec réglage des formants | Ajoutez `CyDSP::Stretch`. Cette cible se compile par défaut. Avec `CYDSP_BUILD_STRETCH=OFF`, vous pouvez l’omettre tout en gardant `ClipStretch` et `VariableSpeedPlayer`. |

## Compiler Windows x64 {#build}

Depuis le dépôt avec les outils C++ Visual Studio 2022 :

```sh
git clone https://github.com/MrMybal/CyDSP.git
cd CyDSP
cmake -S . -B build/release -G "Visual Studio 17 2022" -A x64
cmake --build build/release --config Release
cmake --install build/release --config Release --prefix build/install
```

```steps
{"items":[{"title":"Configurer et compiler","body":"Exécutez les deux premières commandes CMake depuis le dépôt. Gardez ce build de production séparé des tests optionnels.","result":"Le build Release crée les bibliothèques statiques CyDSP. Il ne lance ni tests ni exemples.","troubleshooting":"Si le générateur manque, installez les outils C++ Visual Studio ou choisissez un générateur disponible sur votre plateforme."},{"title":"Installer le package","body":"Exécutez la commande d’installation et relevez le chemin absolu de `build/install`.","result":"Le préfixe contient les en-têtes publics, les archives statiques et le package CMake utilisé par `find_package`.","troubleshooting":"Avec un générateur multiconfiguration, utilisez le même `--config Release` pour compiler et installer."}]}
```

Les builds de production créent des bibliothèques statiques ; tests natifs et mesures sont activés explicitement. Choisissez un compilateur/toolchain et une archive distincts pour chaque ABI cible.

## Lier une application {#link}

Faites pointer `CMAKE_PREFIX_PATH` vers le préfixe d’installation absolu. Après définition de la cible de l’application :

```cmake
find_package(CyDSP 0.7.0 CONFIG REQUIRED)
target_link_libraries(MyApplication PRIVATE CyDSP::CyDSP)
# target_link_libraries(MyApplication PRIVATE CyDSP::Stretch)
```

Incluez un en-tête individuel `cydsp/...` ou `cydsp/CyDSP.h`. La compatibilité du paquet se limite à une version mineure. Les constantes de compilation figurent dans `cydsp/core/Version.h`. Consultez la [sélection CPU](doc:simd) et les [limites des cibles](doc:limits).

Une fois l’application liée, continuez avec le [tutoriel de gain stéréo](doc:quickstart). Si `find_package` échoue, faites pointer `CMAKE_PREFIX_PATH` vers le préfixe d’installation, pas vers son dossier `include`.

## Passer à la version 0.7.0 {#upgrade}

1. Recompilez et réinstallez CyDSP. Vous bénéficiez ainsi du correctif qui empêche MSVC avec Ninja de placer des instructions AVX2 ou AVX-512 dans le code générique.
2. Demandez la version `0.7.0` dans `find_package`. Si CMake sélectionne encore une ancienne installation, vérifiez la valeur de `CyDSP_DIR` dans le cache et reconfigurez le projet avec le nouveau préfixe.
3. Si votre projet compilait directement `src/processors/BiquadDesign.cpp`, retirez-le de la liste des sources et incluez `<cydsp/processors/BiquadDesign.h>`. Depuis la 0.6.0, l’implémentation se trouve dans cet en-tête.
4. Recompilez les applications et les plugins avec les en-têtes correspondants. La disposition en mémoire de certaines classes a changé depuis la 0.4.7. Les appels à l’API publique de la 0.6.0 restent valides.

## API publique {#api}

- [cydsp/core/Version.h](doc:api-core-version)
