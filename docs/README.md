# Spatial and math hardening

Replace only the seven files under `include/` and `src/` in this archive. Keep your current Terrain files. `verification/SpatialHardeningTests.cpp` is an optional independent test executable, not a source file for the gameplay library.

## Scope

- Original public math function declarations, formulas, float representation, constants, coordinate orientation, interpolation and edge clamping are retained. No standard-library square root or trigonometry substitutes are used in production code. `<cmath>` is used only for finite-value validation.
- Vector and quaternion operations reject non-finite inputs and non-finite results. Compound vector operations validate the full result before assignment. A genuinely zero vector still normalizes to zero; a nonzero vector whose calculated length underflows to zero throws instead. Zero quaternion normalization/inversion remains invalid.
- Angle conversions stay `constexpr` and reject non-finite inputs or results outside float range. Constants are unchanged.
- Transform operations preserve the existing formulas, validate through hardened math operations and commit position/rotation after successful calculation. Zero scale remains legal for forward transformations; inverse scaling rejects zero or non-finite scale.
- TerrainSpatial rejects temporary maps at compile time, declares Contains `noexcept`, validates finite XY positions/scales and grounding offsets, and rejects centers that round into the wrong tile/subtile. Z is intentionally ignored by horizontal queries and overwritten by grounding. The map must still outlive its non-owning spatial view.
- TerrainSpatial.h forward declares Transform. Code constructing or inspecting a Transform must include `Spatial/Transform.h` directly. Existing math function signatures and naming are unchanged. CamelCase conversion remains deferred.

## Verification

Compiled with GCC 14.2, C++17, `-Wall -Wextra -Wpedantic -Werror`, against a local reconstruction of the latest Terrain files supplied in chat. The terrain files are not included in this replacement archive. 117 runtime checks passed in both optimized and sanitizer builds; compile-time checks also passed. The original ZIP was not modified.

From the standalone project root (GCC or Clang):

```sh
c++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -Iinclude verification/SpatialHardeningTests.cpp src/Spatial/TerrainSpatial.cpp src/Terrain/TerrainMap.cpp -o spatial-verification
./spatial-verification
```

Expected output: `117 checks passed`.

For a sanitizer build, replace `-O2` with `-O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer`.

## Limits

The extra checks may add runtime cost, especially in vector/quaternion hot paths; measure that during benchmark work. Do not enable fast-math/finite-math-only optimizations when relying on these guards. Public aggregate members can still be assigned invalid values directly; operations validate their inputs rather than redesigning the public data representation. Preserving the original algorithms means very large or very small inputs may still be rejected, ordinary float rounding and subnormal precision limitations remain, and no accuracy or performance guarantees beyond the checks are claimed. The local MSVC build and the rest of the game have not been tested.
