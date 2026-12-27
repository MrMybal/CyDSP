---
id: installation
title: Build and link CyDSP
description: Build the static libraries and use their CMake targets.
section: Start here
kind: guide
order: 1
revision: 9
previous: overview
next: quickstart
parent: overview
---

## Requirements {#requirements}

Use CMake 3.24 or later and a C++20 compiler. Clone the [source repository](https://github.com/MrMybal/CyDSP). Python is needed only for repository helper scripts. Five pinned numerical adaptations and their notices are included; configuration does not download them.

| What you use | What to link |
| --- | --- |
| [Sample-level filters](doc:filters#sample), [phase waveforms](doc:synthesis#phase), exponential envelopes and [delay cells](doc:delay#cells) | The installed C++20 headers suffice for these primitives and their preparation. |
| Block processors, [clip playback](doc:playback), [whole-sound analysis](doc:analysis#whole-sound), [sound models](doc:sound-models) and [dense networks](doc:neural-networks) | Link `CyDSP::CyDSP`. |
| [TimeStretch](doc:pitch#engines) with formant control | Add `CyDSP::Stretch`. It builds by default. Set `CYDSP_BUILD_STRETCH=OFF` to omit it and keep `ClipStretch` and `VariableSpeedPlayer`. |

## Build Windows x64 {#build}

From the checkout with Visual Studio 2022 C++ tools:

```sh
git clone https://github.com/MrMybal/CyDSP.git
cd CyDSP
cmake -S . -B build/release -G "Visual Studio 17 2022" -A x64
cmake --build build/release --config Release
cmake --install build/release --config Release --prefix build/install
```

```steps
{"items":[{"title":"Configure and build","body":"Run the first two CMake commands from the checkout. Keep this production build separate from opt-in tests.","result":"The Release build creates static CyDSP libraries. It does not launch tests or examples.","troubleshooting":"If the generator is missing, install the Visual Studio C++ tools or select a generator available on your platform."},{"title":"Install the package","body":"Run the install command and note the absolute path to `build/install`.","result":"The prefix contains public headers, static archives and the CMake package used by `find_package`.","troubleshooting":"For a multi-configuration generator, use the same `--config Release` for build and install."}]}
```

Production builds create static libraries; native tests and measurements are opt-in. Select a separate compiler/toolchain and archive for each target ABI.

## Link an application {#link}

Point `CMAKE_PREFIX_PATH` at the absolute install prefix. After defining the application's target:

```cmake
find_package(CyDSP 0.7.0 CONFIG REQUIRED)
target_link_libraries(MyApplication PRIVATE CyDSP::CyDSP)
# target_link_libraries(MyApplication PRIVATE CyDSP::Stretch)
```

Include an individual `cydsp/...` header or `cydsp/CyDSP.h`. Package compatibility is limited to one minor version. Compile-time constants are in `cydsp/core/Version.h`. See [CPU selection](doc:simd) and [target limits](doc:limits).

Once your application links, continue with the [stereo gain tutorial](doc:quickstart). If `find_package` fails, set `CMAKE_PREFIX_PATH` to the install prefix, not to its `include` directory.

## Upgrade to 0.7.0 {#upgrade}

1. Rebuild and reinstall CyDSP. This also picks up the MSVC/Ninja fix that keeps AVX2 and AVX-512 instructions out of generic code.
2. Update the version in `find_package` to `0.7.0`. If CMake still selects an older installation, check the cached `CyDSP_DIR` and reconfigure against the new prefix.
3. If your project compiled `src/processors/BiquadDesign.cpp` directly, remove it from the source list and include `<cydsp/processors/BiquadDesign.h>`. The implementation moved into the header in 0.6.0.
4. Recompile all consumers with the matching headers. Some class layouts changed after 0.4.7. Calls written for the 0.6.0 public API still work.

## Public API {#api}

- [cydsp/core/Version.h](doc:api-core-version)
