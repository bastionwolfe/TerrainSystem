# Running the benchmarks

Build the CMake targets in Release without sanitizers or fast-math. All tools are independent executables; do not add their sources to the core library. Performance is not a CTest pass/fail threshold.

```sh
cmake -S . -B build -DBUILD_BENCHMARKS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Windows (Visual Studio generator, PowerShell):

```powershell
.\build\Release\TerrainMapBenchmarks.exe
.\build\Release\TerrainStorageBenchmarks.exe
.\build\Release\TerrainSpatialBenchmarks.exe
.\build\Release\TerrainMemoryBenchmarks.exe
.\build\Release\TerrainCacheProbe.exe
```

Linux/macOS single-configuration generators: run the same executable names under `./build/` without `.exe`.

The first three benchmarks use one warm-up, three measured trials, a fixed seed, `steady_clock`, and report the median plus range, ns/op, Mops/s and a checksum. Fixture setup and explicit verification are outside the timed section. Seeded shuffles/distributions may differ between C++ standard libraries. Memory benchmarking is a separate, instrumented executable, not a timing comparison. The cache probe runs three alternating-order trials per access pattern and attempts Linux per-thread hardware counters only during the measured loop. Unsupported events are reported and timing continues.

[Performance analysis](../docs/Performance.md) describes the fixtures, interpretation and limitations. [Raw output](../docs/results/) is from a recorded run, not a claim about every machine. Repeat on your own machine under controlled load before publishing hardware-specific figures.
