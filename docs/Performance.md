# Performance and memory analysis

## Setup and verification

The recorded runs use the actual standalone source, GCC 14.2, CMake Release (`-O3 -DNDEBUG`), x86-64 Linux on a shared AMD EPYC 9V74 virtual environment. Strict compiler warnings were enabled. The independent Clang 17 Debug sanitizer configuration passed all five CTest targets. See [environment](results/environment.txt), [Release tests](results/release-tests.txt), [sanitizer tests](results/sanitizer-tests.txt), and [header checks](results/header-checks.txt). The five performance tools ran serially in Release. No CPU affinity, clock control, or isolated bare-metal environment was available.

The timings below use the median of three trials after one warm-up unless otherwise noted. Inputs and fixture construction are outside timed regions; traversal and checksums are included. The timings are illustrative and should be repeated under controlled load. No absolute performance thresholds are enforced.

## Base tile layout and access locality

`sizeof(TerrainTile) == 6`, `sizeof(TerrainDetail) == 24`, and the comparison's `sizeof(DenseTile) == 32` on this build. A 4096² map's base vector payload is 96 MiB, compared with the previous expected 192 MiB layout (12 bytes per tile before the material enum was narrowed). The previous layout is a calculated comparison, not a measured baseline build.

| Map | Base payload | Sequential ns/op | Shuffled ns/op | Shuffled/sequential |
| --- | ---: | ---: | ---: | ---: |
| 256² | 0.375 MiB | 2.351 | 1.913 | 0.81× |
| 1024² | 6 MiB | 1.927 | 3.080 | 1.60× |
| 2048² | 24 MiB | 2.173 | 19.082 | 8.78× |

The identical coordinates and equal checksums provide an access-pattern comparison. Sequential traversal benefits from adjacent tile addresses; shuffled traversal can increase working-set pressure and reduce prefetch effectiveness. The coordinate arrays themselves also consume memory and are traversed in order. The smallest workload shows noise and no consistent sequential advantage. These timings alone do not isolate hardware cache misses.

The separate [cache probe](results/TerrainCacheProbe.txt) used 2048² tiles and alternated order across three trials, warming each workload first. Its sequential median was 2.719 ns/op, shuffled median 17.996 ns/op (about 6.62×). It attempts to open a grouped pair of Linux `perf_event_open` hardware events (`CACHE_REFERENCES`, `CACHE_MISSES`), excludes kernel/hypervisor events, resets/enables during the read workload, and rejects multiplexed/unavailable counts. This environment returned `No such file or directory`; no hardware counter values were collected. On a supported Linux host, run `TerrainCacheProbe` with appropriate system perf permissions and PMU availability. Generic cache events are CPU-defined and not guaranteed to measure a particular cache level. The probe falls back to timing on Windows and other platforms. It is not necessary to change kernel security settings for the library to work.

[Raw terrain access and deformation results](results/TerrainMapBenchmarks.txt)

## Sparse versus dense storage

The production sparse map consists of one vector of base tiles plus an unordered map keyed by tile index. The benchmark dense fixture stores a `TerrainTile` plus `TerrainDetail` inline for every tile. Both use 512² tiles. The storage timing benchmark initializes positive base heights and adds one visible step to the NW subtile of exactly the chosen fraction of shuffled tiles, then verifies all four absolute heights against the dense fixture. The dense read is unchecked direct indexing while sparse reads go through the production API: this is not a controlled storage-only timing comparison. At high occupancy, hashing and node traversal add overhead; dense storage can be attractive for highly detailed worlds.

The independent allocation probe uses an instrumented global C++ `new/delete` replacement within its own executable, with default and over-aligned allocations supported. It counts requested live bytes, peak live bytes and allocation calls, and validates accounting with explicit allocations before the experiment. Each density constructs a fresh production map, creates details on distinct tiles, reverses each edit, checks detail reclamation and verifies live bytes return to the starting baseline on destruction. The coordinate array is created before the baseline and excluded. It counts actual requested vector capacity, hash nodes, keys and buckets insofar as allocations pass through these C++ functions. It excludes stack objects, allocator metadata, the probe's own alignment/header overhead, malloc allocations outside these replacement functions, OS paging and RSS. Peaks reflect rehashing during construction, not an entire process high-water mark. Instrumentation is deliberately not used for timing or linked into TerrainCore, and the memory executable is excluded in sanitizer builds.

| Detail density | Records | Sparse payload estimate MiB | Measured live requested MiB | Peak requested MiB | After removal MiB |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0% | 0 | 1.500 | 1.500 | 1.500 | 1.500 |
| 1% | 2,621 | 1.560 | 1.639 | 1.647 | 1.539 |
| 5% | 13,107 | 1.800 | 2.158 | 2.158 | 1.658 |
| 10% | 26,214 | 2.100 | 2.821 | 2.821 | 1.821 |
| 25% | 65,536 | 3.000 | 4.650 | 4.650 | 2.150 |
| 50% | 131,072 | 4.500 | 7.819 | 7.819 | 2.819 |
| 75% | 196,608 | 6.000 | 11.678 | 12.095 | 4.178 |
| 100% | 262,144 | 7.500 | 14.178 | 14.178 | 4.178 |

The dense fixture measured 8 MiB of requested heap allocations. The measured sparse fixture used about 73.0% less at 5% detail. At 50% sparse remained slightly smaller, but at 75% it exceeded the dense baseline. The observed crossover is bounded by these tested densities, not an exact threshold; bucket capacity, insertion history, library and allocator can alter it. Detail removal frees nodes but retains buckets until map destruction. All measured maps returned to their pre-construction allocation baseline on destruction. This shows why a payload-only estimate is insufficient.

[Raw dense/sparse timing results](results/TerrainStorageBenchmarks.txt) · [Raw allocation results](results/TerrainMemoryBenchmarks.txt)

## Deformation and continuous sampling

The deformation benchmark uses 100,000 distinct shuffled tiles, fresh maps per trial. A fractional-only operation need not redistribute heights or mark dirty neighbors. Whole-height operations do; creation/removal additionally allocate or free sparse nodes. Workloads check expected heights and detail flags outside the timer.

| Operation | Median ns/op |
| --- | ---: |
| Fractional create | 102.952 |
| Fractional update | 53.372 |
| Fractional remove | 82.244 |
| Whole-height create | 105.126 |
| Whole-height update | 56.824 |
| Whole-height remove | 92.138 |

The spatial benchmark samples 500,000 seeded positions on 512² maps with no detail and about 10% detail. Bilinear sampling reads four nearby subtile heights; the cost varies with detail density and the lookup path.

| Operation | No detail ns/op | 10% detail ns/op |
| --- | ---: | ---: |
| World-to-tile | 9.118 | 4.113 |
| World-to-subtile | 28.433 | 18.389 |
| Raw height | 23.188 | 26.357 |
| Bilinear sampling | 35.397 | 54.837 |
| Transform grounding | 38.997 | 77.719 |

The coordinate conversion paths do not consult detail records; their variation illustrates measurement noise rather than an occupancy-dependent speedup. Do not overinterpret small differences. [Raw spatial results](results/TerrainSpatialBenchmarks.txt).

## Stress and future work

The correctness stress test built a 4096² grid (16,777,216 tiles), created 262,144 distinct detail records using a deterministic permutation, checked every tile, verified sampled heights, reversed all edits, and checked all final flags and tile heights. Both Release and sanitizer runs passed. It deliberately avoids exhausting physical memory. Allocation-failure injection, exhaustive floating-point accuracy, Windows execution, measured hardware cache misses, actual allocator/RSS profiling, and concurrency are not claimed. The existing algorithms were not redesigned or optimized solely to improve a benchmark. The findings support sparse storage for low detail occupancy while motivating future experiments with chunking or alternate detail representations if workloads justify them.
