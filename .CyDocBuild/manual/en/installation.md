---
id: installation
title: Build and link CyDSP
description: Build the static libraries and use their CMake targets.
section: Start here
kind: guide
order: 1
revision: 7
previous: overview
next: quickstart
parent: overview
---

## Requirements {#requirements}

Use CMake 3.24 or later and a C++20 compiler. Clone the [source repository](https://github.com/MrMybal/CyDSP). Python is needed only for repository helper scripts. Five pinned numerical adaptations and their notices are included; configuration does not download them.

The main target is `CyDSP::CyDSP`. `CyDSP::Stretch` adds optional time/pitch/formant processing and is built by default. Set `CYDSP_BUILD_STRETCH=OFF` when unnecessary.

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
find_package(CyDSP 0.6.0 CONFIG REQUIRED)
target_link_libraries(MyApplication PRIVATE CyDSP::CyDSP)
# target_link_libraries(MyApplication PRIVATE CyDSP::Stretch)
```

Include an individual `cydsp/...` header or `cydsp/CyDSP.h`. Package compatibility is limited to one minor version. Compile-time constants are in `cydsp/core/Version.h`. See [CPU selection](doc:simd) and [target limits](doc:limits).

**Upgrading from 0.5.0.** Version 0.6.0 moves the filter designs and the exponential envelope into the headers, and adds fields to `DspNode`. Request `CyDSP 0.6.0` in `find_package`: a request for 0.5 rejects this package. Rebuild and reinstall the static library, then recompile all applications and plugins against the matching headers.

Once your application links, continue with the [stereo gain tutorial](doc:quickstart). If `find_package` fails, set `CMAKE_PREFIX_PATH` to the install prefix, not to its `include` directory.

## Public API {#api}

- [cydsp/core/Version.h](doc:api-core-version)
