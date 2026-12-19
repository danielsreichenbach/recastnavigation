# Fuzz Targets

This directory holds libFuzzer targets for Recast and Detour. They feed untrusted bytes into the parser and generation paths that a game would normally load from disk or network.

Fuzzing already found a real bug: an out-of-bounds write in `dtNavMesh::addTile` when a tile header has `maxLinkCount == 0`. See entry 8 in `BUGS_FOUND_DURING_TESTING.md`.

## Requirements

- Clang. libFuzzer needs Clang's `-fsanitize=fuzzer`.
- The `linux-fuzz` CMake preset, which turns on `RECASTNAVIGATION_FUZZ` and adds the sanitizer flags.

GCC and MSVC are skipped automatically. The `Fuzz/CMakeLists.txt` prints a warning and defines no targets.

## Build

```bash
cmake --preset linux-fuzz
cmake --build build/linux-fuzz --target fuzz_detour_navmesh fuzz_recast_pipeline
```

The binaries land in `build/linux-fuzz/bin/`.

## Run

Run a target against the seed corpus:

```bash
./build/linux-fuzz/bin/fuzz_detour_navmesh Fuzz/corpus/detour_navmesh
./build/linux-fuzz/bin/fuzz_recast_pipeline Fuzz/corpus/recast_pipeline
```

Add `-max_total_time=60` to run for 60 seconds. Add `-runs=10000` for a fixed count.

When a target crashes, libFuzzer writes the input to a `crash-<hash>` file and prints a stack trace. Reproduce a single crash by passing the file as the only argument:

```bash
./build/linux-fuzz/bin/fuzz_detour_navmesh crash-<hash>
```

## Targets

| Target | Surface | Notes |
|--------|---------|-------|
| `fuzz_detour_navmesh` | `dtNavMesh::init`, `addTile`, tile parsing, queries | Covers the `maxLinkCount` bug and the `connectIntLinks` class of bugs. |
| `fuzz_recast_pipeline` | Triangle soup through the full generation pipeline to `rcBuildPolyMeshDetail` | Covers the detail-mesh stack overflow (bug 1). |

## Corpus

`corpus/detour_navmesh` and `corpus/recast_pipeline` hold seed inputs. A valid seed gets the fuzzer past the magic and version checks faster than random bytes.

When you fix a crash, minimize the input and add it to the matching corpus directory. This keeps the fix covered and stops the fuzzer from rediscovering it.

## CI

`.github/workflows/Fuzz.yaml` builds the targets and replays the committed corpus on every push and pull request. It fails if a seed crashes. This catches parser regressions on known-good inputs.

The CI job does not run random fuzzing. The Detour parser still has open findings, so a random session would fail on inputs that are not fixed yet. Run longer sessions locally or on a schedule to find new bugs.