# Building & Integrating

Recast is designed to be integrated into your project as source files and built with whatever build system you use.

Use [CMake](https://cmake.org/) (3.22 or newer) to build RecastDemo, the libraries, and the tests. The repository ships CMake presets for common platforms.

## Building RecastDemo

Recast and Detour have no dependencies. RecastDemo requires SDL3 and OpenGL. The tests use Catch2, which CMake downloads automatically with FetchContent. You can also point CMake at a system Catch2 package with `find_package`.

The steps below build RecastDemo with a CMake preset. Install SDL3 first. See `.github/workflows/Build.yaml` for examples of specific platform and toolchain combinations.

### Windows

- Install SDL3 and set `SDL3_ROOT_DIR` to its location, or place it under `RecastDemo/Contrib/SDL`.
- Run `cmake --preset windows-release`.
- Run `cmake --build build/windows-release`.
- Run the executable in `build/windows-release/bin`, or open the generated solution in Visual Studio 2022.

### macOS

- Install SDL3, for example with `brew install sdl3`.
- Run `cmake --preset macos-release`.
- Run `cmake --build build/macos-release`.
- Run `build/macos-release/bin/RecastDemo`.

### Linux

- Install SDL3 and the OpenGL development packages for your distribution, for example `libsdl3-dev libgl1-mesa-dev libglu1-mesa-dev`.
- Run `cmake --preset linux-release`.
- Run `cmake --build build/linux-release`.
- Run `build/linux-release/bin/RecastDemo`.

## Preprocessor Defines

There are a few symbols you may wish to define when building Recast.

| Symbol                  | Usage                                                                                                                    |
|-------------------------|--------------------------------------------------------------------------------------------------------------------------|
| `RC_DISABLE_ASSERTS`    | Disables assertion macros. Useful for release builds that need to maximize performance. You can also customize Recasts's assetion behavior with your own assertion handler.  See `RecastAssert.h` and `DetourAssert.h`.
| `DT_POLYREF64`          | Use 64 bit (rather than 32 bit) polygon ID references. Generally not needed, but sometimes useful for very large worlds. |
| `DT_VIRTUAL_QUERYFILTER`| Define this if you plan to sub-class `dtQueryFilter`. Enables the virtual destructor in `dtQueryFilter`.                 |

## Running Unit tests

- Configure and build the `Tests` target, for example `cmake --preset linux-release` then `cmake --build build/linux-release --target Tests`.
- Run the tests with CTest: `ctest --preset linux-release`. You can also run the `Tests` executable in `build/linux-release/bin` directly.
- The executable runs all the unit tests, reports the failures, and counts the passes. Check the [Catch2 documentation](https://github.com/catchorg/Catch2/blob/devel/docs/command-line.md) for command line options.

## Integration

There are a few ways to integrate Recast and Detour into your project.  Source integration is the most popular and most flexible, and is what the project was designed for from the beginning.

### Source Integration

It is recommended to add the source directories `DebugUtils`, `Detour`, `DetourCrowd`, `DetourTileCache`, and `Recast` directly into your project depending on which parts of the project you need. For example your level building tool could include `DebugUtils`, `Recast`, and `Detour`, and your game runtime could just include `Detour`.

- *Recast*: Core navmesh building system.
- *Detour*: Runtime navmesh interface and query system
- *DetourCrowd*: Runtime movement, obstacle avoidance and crowd sim systems
- *DetourTileCache*: Runtime navmesh dynamic obstacle and re-baking system

### Installation through vcpkg

If you are using the [vcpkg](https://github.com/Microsoft/vcpkg/) dependency manager you can alternatively download, build, and install Recast with:

```
vcpkg install recast
```

## Customizing Allocation Behavior

Recast and Detour strive to avoid heap allocations whenever possible.  In the cases where they are needed, all allocations are routed through allocation functions that by default just wrap `malloc` and `free`.  Additionally, the `rcAllocHint` enum gives some coarse-grained information about the intended lifetime of the allocation.  

You can specify your own `rcAllocFunc` and `rcFreeFunc` in `RecastAlloc.cpp` (and similarly in `DetourAlloc.cpp`) to tune heap usage to your specific needs.

## A Note on DLL exports and C API

Recast does not yet provide a stable C API for use in a DLL or as bindings for another language.  The design of Recast relies on some C++ specific features, so providing a stable API is not easy without a few significant changes to Recast.  

There are a number of projects that offer unofficial language bindings for Recast, but official support for a C API is currently on our [development roadmap](_99_Roadmap.md).