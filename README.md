# TerrainSystem

A standalone C++17 terrain library for discrete terrain deformation and continuous world-space height sampling. Designed to explore data-oriented storage, numerical safety, and the memory/performance tradeoff between dense and sparse representations. No renderer, ECS, physics engine, or third-party dependencies are required.

## Features

- Fixed-size rectangular, row-major terrain grid with compact 6-byte base tiles.
- Sparse, 24-byte detail records containing four subtile offsets and signed deformation remainders; unused records are removed automatically.
- Integer deformation with 64-bit intermediates, range validation, and validate-before-commit mutation.
- Biome and material classification, and local dirty-neighborhood tracking for downstream consumers.
- Continuous XY world coordinates, raw height lookup, bilinear sampling across tiles, and Z-axis transform grounding.
- Custom vector, quaternion, and mathematical functions retained from the original design, with finite-value and overflow guards.
- Standalone console demonstration, correctness and stress tests, and five performance tools.

## Architecture

```text
TerrainMap                   TerrainSpatial (non-owning view)
  vector<TerrainTile> <-------  coordinate conversion
  unordered_map<index,         raw / interpolated height
                TerrainDetail> transform grounding
                                |
                                v
                            Math / Transform
```

Every parent tile stores the integer mean of its four visible subtile heights, truncated toward zero. The detail record stores relative offsets that preserve the exact integer heights, plus sub-height deformation accumulation. The map stays independent of spatial math. The spatial view samples a virtual grid at quarter-tile centers and clamps the interpolation at the map's outer edges.

## Build and run

Requirements: CMake 3.20+, a C++17 compiler (GCC, Clang, or MSVC), and a conventional platform with the enforced tile/detail sizes. Use precise/default floating-point semantics; do not enable fast-math or flush-to-zero modes.

From the repository root (works with Visual Studio and single-configuration generators):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

For Visual Studio on Windows, launch the demo with `./build/Release/TerrainDemo.exe` in PowerShell. For single-configuration generators on Linux/macOS, use `./build/TerrainDemo` (or the executable in the configured output directory). The demo prints a small height grid, dirty flags, a continuous walk across an edited tile, and sparse detail reclamation after reversing the edit.

### Quick API example

```cpp
#include "Terrain/TerrainMap.h"
#include "Spatial/TerrainSpatial.h"
#include "Spatial/Transform.h"

int main() {
    Terrain::TerrainMap map(64, 64);
    map.setHeight({3, 4}, 10);
    map.applyDeformation({{3, 4}, Terrain::SubTileIndex::NorthWest}, 1500);

    Spatial::TerrainSpatial surface(map, 1.0f, 0.1f);
    Spatial::Transform entity;
    entity.position = {3.25f, 4.75f, 0.0f};
    surface.groundTransform(entity); // z ≈ 1.1
}
```

Link consumers to the `TerrainCore` CMake target. It exports the `include/` directory. Maps cannot be copied or moved; a spatial view must not outlive its map. Mutations and queries are not thread-safe without external synchronization.

## Correctness verification

| CTest target | Scope |
| --- | --- |
| TerrainMapTests | Dimensions, enum validation, sparse storage, deformation, rollback, dirty flags, randomized dense reference model |
| TerrainSpatialTests | Coordinates, analytical height surface, interpolation, boundaries, grounding |
| SpatialHardeningTests | Custom math validation, transform operations, numerical and lifetime constraints |
| TerrainStressTests | 4096 × 4096 grid, 262,144 distinct detail creation/reversal cycles, full-grid invariant scans |
| TerrainDemoSmoke | End-to-end console demo |

All five passed in a GCC 14.2 Release build and a Clang 17 Debug build with AddressSanitizer, UndefinedBehaviorSanitizer, and float-cast-overflow checks on Linux x86-64. The first three suites reported 1,236,146 individual checks per configuration, not distinct test cases. All public headers independently compiled with both toolchains. See [recorded results](docs/results/) for raw output. MSVC is supported by the CMake configuration but has not been verified in this run.

Optional sanitizer build (GCC or Clang):

```sh
cmake -S . -B build-sanitize -DCMAKE_BUILD_TYPE=Debug -DTERRAIN_SANITIZERS=ON -DBUILD_BENCHMARKS=OFF -DTERRAIN_WARNINGS_AS_ERRORS=ON
cmake --build build-sanitize --config Debug
ctest --test-dir build-sanitize -C Debug --output-on-failure
```

Use `ctest --test-dir build -C Release -LE stress` to skip the memory-intensive stress test on constrained machines. `-DBUILD_TESTING=OFF` disables test targets; `-DBUILD_BENCHMARKS=OFF` disables performance tools.

## Performance findings

A recorded GCC Release run on a shared AMD EPYC x86-64 virtual environment produced the following results. These are observations for one environment, not guaranteed performance.

| Workload | Result |
| --- | ---: |
| 2048² sequential tile reads | 2.173 ns/op |
| 2048² shuffled tile reads | 19.082 ns/op |
| Whole-height deformation, new detail | 105.126 ns/op |
| Bilinear sampling, 10% detail | 54.837 ns/op |
| Sparse allocated heap bytes, 512² grid at 5% detail | 2.158 MiB |
| Dense baseline allocated heap bytes, 512² grid | 8.000 MiB |

The sequential workload was approximately 8.8× faster than shuffled traversal in this run. The independent alternating-order cache probe showed the same direction of effect. This is consistent with cache locality, but hardware counters were unavailable, so cache-miss rates are not claimed.

The allocation probe counts requested live C++ heap bytes, including sparse keys, nodes, and buckets. At 5% detail, the sparse fixture used about 73% less requested heap memory than the dense baseline. At 75% detail, the sparse fixture exceeded the dense baseline. This crossover is implementation- and workload-dependent; requested allocation sizes are not process RSS or total allocator consumption.

Build in Release and run the five executables listed below. On Windows with the Visual Studio generator they reside under `build/Release/` and use the `.exe` suffix; on single-configuration generators they typically reside directly in `build/`.

| Executable | Measurement |
| --- | --- |
| TerrainMapBenchmarks | Tile access, dirty clearing, deformation |
| TerrainStorageBenchmarks | Dense/sparse read performance and payload estimates |
| TerrainSpatialBenchmarks | Coordinate conversion, sampling and grounding |
| TerrainMemoryBenchmarks | Live and peak requested heap allocation, detail removal, density sweep |
| TerrainCacheProbe | Alternating-order sequential/shuffled timing, optional Linux cache counters |

See [benchmark instructions](Benchmarks/README.md) and [performance analysis](docs/Performance.md) for caveats, allocation methodology, raw logs and reproduction details.

## Repository layout

```text
include/        Terrain, Spatial and Math public headers
src/            TerrainMap and TerrainSpatial implementations
examples/       Console demonstration
tests/          Independent correctness and stress executables
Benchmarks/     Independent performance and memory tools
docs/           API guide, numerical contracts and recorded results
CMakeLists.txt  Standalone library, tests, demo and benchmark targets
```

## Technical documentation

- [Terrain API and design guide](docs/TerrainSystemHelp.md)
- [Spatial and math hardening](docs/SpatialHardening.md)
- [Performance and memory analysis](docs/Performance.md)
- [Benchmark instructions](Benchmarks/README.md)
- [Verification environment and raw results](docs/results/)

The library intentionally does not generate terrain meshes, implement procedural generation, collision, persistence or concurrent mutations. Dense baseline access is a benchmark fixture rather than a second production implementation. All production algorithms are retained; the final standalone API uses camelCase function names, so earlier consumers using PascalCase methods need to update their calls.
