---
id: installation
title: Compiler et lier CyDSP
description: Compiler les bibliothèques statiques et utiliser leurs cibles CMake.
section: Bien démarrer
kind: guide
order: 1
sourceRevision: 7
previous: overview
next: quickstart
parent: overview
---

## Prérequis {#requirements}

Utilisez CMake 3.24 ou ultérieur et un compilateur C++20. Clonez le [dépôt source](https://github.com/MrMybal/CyDSP). Python sert uniquement aux scripts utilitaires du dépôt. Cinq adaptations numériques figées et leurs notices sont incluses ; la configuration ne les télécharge pas.

La cible principale est `CyDSP::CyDSP`. `CyDSP::Stretch` ajoute le traitement optionnel de durée/hauteur/formants et se compile par défaut. Définissez `CYDSP_BUILD_STRETCH=OFF` s’il est inutile.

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
find_package(CyDSP 0.6.0 CONFIG REQUIRED)
target_link_libraries(MyApplication PRIVATE CyDSP::CyDSP)
# target_link_libraries(MyApplication PRIVATE CyDSP::Stretch)
```

Incluez un en-tête individuel `cydsp/...` ou `cydsp/CyDSP.h`. La compatibilité du paquet se limite à une version mineure. Les constantes de compilation figurent dans `cydsp/core/Version.h`. Consultez la [sélection CPU](doc:simd) et les [limites des cibles](doc:limits).

**Mise à jour depuis la 0.5.0.** La version 0.6.0 déplace la conception des filtres et l’enveloppe exponentielle dans les en-têtes, et ajoute des champs à `DspNode`. Demandez `CyDSP 0.6.0` dans `find_package` : une demande en 0.5 refuse ce paquet. Recompilez et réinstallez la bibliothèque statique, puis recompilez toutes les applications et tous les plugins avec les en-têtes correspondants.

Une fois l’application liée, continuez avec le [tutoriel de gain stéréo](doc:quickstart). Si `find_package` échoue, faites pointer `CMAKE_PREFIX_PATH` vers le préfixe d’installation, pas vers son dossier `include`.

## API publique {#api}

- [cydsp/core/Version.h](doc:api-core-version)
