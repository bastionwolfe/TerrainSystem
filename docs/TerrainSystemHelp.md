# Terrain system — API and design guide

**Module:** `Terrain`  
**Implementation:** `include/Terrain/` and `src/Terrain/`  
**Language:** C++17 (recommended build setting)  
**Companion test:** `TerrainMapTests.cpp`

## 1. Purpose and scope

The terrain system stores and modifies a rectangular logical grid of terrain tiles. It is independent of rendering, physics, the ECS, and the World Manager. This grid can support an isometric game while remaining independent of navigation, objects, and buildings.

The system currently provides integer heights, four subtiles per tile, fractional deformation, sparse detail storage, biome and material classification, and dirty flags for future geometry or texture rebuilding. The map itself does not interpolate; the separate TerrainSpatial view provides continuous bilinear height sampling. Mesh generation, automatic erosion, collision, object placement and persistence are outside scope.

## 2. File layout

Core terrain files (see the root README for the full project layout):

```text
TerrainSystem/
├── include/
│   └── Terrain/
│       ├── TerrainTypes.h
│       ├── TerrainCoordinates.h
│       ├── TerrainTile.h
│       ├── TerrainDetail.h
│       └── TerrainMap.h
├── src/
│   └── Terrain/
│       └── TerrainMap.cpp
├── tests/
│   └── TerrainMapTests.cpp
└── docs/
    └── TerrainSystemHelp.md
```

| File | Responsibility |
| --- | --- |
| `TerrainTypes.h` | Numeric types, constants, biome/material enums, subtile indices |
| `TerrainCoordinates.h` | Tile and subtile coordinate structures and equality |
| `TerrainTile.h` | Dense parent-tile data |
| `TerrainDetail.h` | Four offsets and four deformation accumulators |
| `TerrainMap.h` | Public map interface and private storage |
| `TerrainMap.cpp` | Validation, mutation, deformation, cleanup and dirty tracking |

Include `Terrain/TerrainMap.h` in consumers and add the project's `include` directory to the compiler include path. Compile and link `TerrainMap.cpp` exactly once per executable.

## 3. Quick start

```cpp
#include "Terrain/TerrainMap.h"

void example() {
    Terrain::TerrainMap map(32, 24);
    const Terrain::TileCoord plot{5, 7};

    map.setHeight(plot, 10); // 1.0 world height using the design scale
    map.setBiome(plot, Terrain::BiomeType::Forest);
    map.setMaterial(plot, Terrain::MaterialType::Dirt);

    const Terrain::SubTileCoord corner{
        plot, Terrain::SubTileIndex::NorthWest
    };

    map.applyDeformation(corner, 1500); // +1 visible step, +500 remainder
    const Terrain::Height height = map.getSubTileHeight(corner); // 11
    const bool dirty = map.isTileDirty(plot); // true

    // After rebuilding this tile's dependent data:
    map.clearTileDirty(plot);
    (void)height;
    (void)dirty;
}
```

Coordinates and heights are logical data, not screen pixels or rendered vertices. Choose the projection and tile size in the rendering layer.

## 4. Coordinates and indexing

A `TileCoord` has signed 32-bit `x` and `y` members. Coordinates are zero-based:

- `0 <= x < getWidth()`
- `0 <= y < getHeight()`

For a 4 × 3 map, `(0, 0)` is the first tile and `(3, 2)` is the last tile. The internal vector uses row-major indexing: `index = y * width + x`. Use coordinates in the public API; the index is an implementation detail.

A `SubTileCoord` combines a parent `TileCoord` with a `SubTileIndex`. The four indices are:

```text
+----------------+----------------+
| NorthWest (0)  | NorthEast (1)  |
+----------------+----------------+
| SouthWest (2)  | SouthEast (3)  |
+----------------+----------------+
```

This naming specifies the logical layout; the renderer determines how it maps to screen orientation. Each subtile belongs to exactly one parent tile. All subtiles currently inherit the parent biome and material; there are no independent per-subtile biome/material setters.

```cpp
Terrain::TileCoord tile{4, 2};
Terrain::SubTileCoord sub{tile, Terrain::SubTileIndex::SouthEast};
```

Use `isInBounds()` for non-throwing coordinate checks. `getTile()` and other coordinate-based operations throw on invalid coordinates.

## 5. Heights and deformation units

| Type/constant | Current definition | Meaning |
| --- | --- | --- |
| `Height` | `std::int16_t` | Visible signed height and offset |
| `Deformation` | `std::int32_t` | Fine-grained signed deformation input and remainder |
| `SUBTILE_COUNT` | `4` | Number of subtiles per parent |
| `DEFORMATION_PER_HEIGHT` | `1000` | Deformation units needed for one visible height step |

For example, with `TerrainSpatial(map, 1.0f, 0.1f)`, one `Height` unit = 0.1 world height units, so one `Deformation` unit = 0.0001 world height units in the accumulated representation. Fractional deformation is not reflected in sampled elevation until a full height step is consumed. The map itself stores integers and does not enforce any particular rendering scale.

| Stored height | example world height |
| ---: | ---: |
| -10 | -1.0 |
| 0 | 0.0 |
| 1 | 0.1 |
| 10 | 1.0 |
| 100 | 10.0 |

The representable visible height range is -32768 through 32767 (world heights -3276.8 through 3276.7 with this scale). Relative offsets have the same integer range. A set of individually valid heights can still be rejected if an offset cannot fit that range.

The parent stores the integer average of the four current visible subtile heights, **truncated toward zero**. It is not the original ground height, nor a full-precision average. The true visible height of a subtile is the parent height plus its stored offset. Use `getSubTileHeight()` whenever exact visible subtile elevations are needed.

example:

```text
Visible heights: [10, 18, 10, 10]
Parent height:   (10 + 18 + 10 + 10) / 4 = 12
Offsets:         [-2, 6, -2, -2]
```

Offsets need not sum to zero because the integer average may discard a fraction.

## 6. Dense and sparse storage

Every parent tile lives in `std::vector<TerrainTile>` and contains the fields below. Compile-time checks enforce a six-byte trivially copyable base tile and a 24-byte trivially copyable detail on supported targets:

| Member | Default | Purpose |
| --- | --- | --- |
| `hasDetail` | `false` | A sparse detail record exists |
| `isDirty` | `false` | Dependent systems should process an update |
| `height` | `0` | Current integer parent height |
| `material` | `Grass` | Immediate surface classification |
| `biome` | `Grassland` | Broader environmental classification |

A separate `std::unordered_map<std::size_t, TerrainDetail>` stores detail only where needed. Each `TerrainDetail` has four `heightOffsets` and four `accumulatedDeformation` values, initialized to zero. The record is keyed by the parent tile's vector index.

A tile can have a detail record even when all visible subtiles are flat, because it may hold fractional deformation. A record is removed when all offsets AND all accumulators equal zero. The parent retains its current height when the record is removed. Erasure releases the record, but the unordered map may retain its allocated bucket capacity.

example: lowering all four subtiles from height 10 to height 6 leaves a parent at 6 with no additional detail, if there is no remaining deformation.

Do not mutate terrain flags or the internal map directly. `getTile()` returns a read-only reference, not a snapshot; its data can reflect later edits. Copy the value if a stable snapshot is required. The map is neither copyable nor movable. References remain valid for the lifetime of the fixed-size map, but reflect mutations.

## 7. Public API reference

All names are case-sensitive. The following declarations are the current public interface.

| Function | Behavior |
| --- | --- |
| `TerrainMap(width, height)` | Constructs a map with positive dimensions and default tiles. Rejects unsupported tile counts before multiplication. |
| `getWidth() const` | Returns map width as `std::int32_t`. |
| `getHeight() const` | Returns map height as `std::int32_t`. |
| `isInBounds(coords) const` | Returns whether a parent coordinate is valid. Does not throw for an invalid coordinate. |
| `getTile(coords) const` | Returns `const TerrainTile&` for the parent. |
| `setHeight(coords, newHeight)` | Sets all four visible subtile heights to the requested value and discards existing detail, including fractional deformation. |
| `setBiome(coords, newBiome)` | Sets the parent's biome; marks its neighborhood dirty if changed. |
| `setMaterial(coords, newMaterial)` | Sets the parent's material; marks its neighborhood dirty if changed. |
| `getSubTileHeight(coords) const` | Returns the current visible height of a specific subtile. |
| `applyDeformation(coords, amount)` | Adds signed deformation to a specific subtile; commits visible steps and saves the remainder. |
| `isTileDirty(coords) const` | Returns the dirty flag of one parent tile. |
| `clearTileDirty(coords)` | Clears only the specified parent's dirty flag. |
| `clearAllDirty()` | Clears every dirty flag in the map. |

### setHeight versus applyDeformation

`setHeight()` is an absolute flattening/reset operation. Use it for initial terrain generation, leveling land, or explicit resets. It discards all fractional deformation even if the new parent height equals the old one.

`applyDeformation()` is a relative modification of one subtile. Use it for digging, erosion, footsteps, or building gradual changes. These are possible future callers; their actual simulation is not implemented by this class.

```cpp
Terrain::TerrainMap map(8, 8);
Terrain::TileCoord c{2, 2};
Terrain::SubTileCoord nw{c, Terrain::SubTileIndex::NorthWest};
map.setHeight(c, 10);
map.applyDeformation(nw, -2500); // NW becomes 8; remainder -500
map.applyDeformation(nw, -500);  // NW becomes 7; remainder 0
map.setHeight(c, 10);           // All four become 10; detail is erased
```

## 8. How deformation works

For each call, the algorithm:

1. Validates the parent coordinate and subtile index, even when the amount is zero.
2. Returns immediately for zero deformation.
3. Copies existing sparse detail into a local structure, or uses an empty local structure.
4. Adds the input to the selected subtile's prior remainder in a 64-bit intermediate.
5. Divides by `DEFORMATION_PER_HEIGHT` to obtain the visible change, and uses modulo to obtain the signed remainder.
6. If there is no visible change, stores the remainder and removes unused detail if possible. Dirty flags are left unchanged.
7. Otherwise reconstructs absolute subtile heights, changes the selected height, and checks its range.
8. Computes the new integer parent average and all four offsets; validates each offset.
9. Commits the detail before setting the parent height, then removes redundant detail and marks affected tiles dirty.

### Fractional example

Starting from a visible height of 10:

| Input | Visible height after call | Remainder |
| ---: | ---: | ---: |
| +350 | 10 | +350 |
| +900 | 11 | +250 |
| +749 | 11 | +999 |
| +1 | 12 | 0 |

Negative inputs work similarly. For example `-1350 / 1000` gives -1 visible step and `-1350 % 1000` gives -350 remaining units in C++.

The algorithm accumulates signed remainder per subtile, and consumes full steps relative to the current visible height; it does not floor an absolute continuous height. Reversing a partial change may leave a visible step in place until the opposite remainder reaches a full threshold. If net deformation is zero, the original visible height and zero remainder are recovered (assuming no intervening reset or rejected operations).

### Error handling and commit order

Absolute-height or offset overflow is rejected before writing the local calculation into permanent storage. A rejected deformation leaves existing heights, detail, fractions, and dirty flags unchanged under the current storage invariants. New sparse detail allocation occurs before the parent height is updated. The design does not guarantee safe concurrent reads or writes; call the map from one owning thread or use appropriate external synchronization.

## 9. Biomes and materials

Biomes: `Grassland`, `Forest`, `Ocean`, `BambooForest`.

Materials: `Grass`, `Dirt`, `Sand`, `Mud`, `Stone`, `Gravel`, `Water`.

The enums are independent. A forest tile may have mud, stone or grass as its material. The setters do not infer a material from a biome, simulate water, or impose movement rules. These values are classifications for later systems. The setters reject `Count` and larger underlying enum values with `std::invalid_argument` before coordinate validation. `Count` is a sentinel, not a terrain classification. Values narrowed before casting cannot be recovered.

## 10. Dirty flags and rendering integration

A visible height change or actual biome/material change marks the edited parent and its eight surrounding neighbors, including diagonals. Out-of-bounds neighbors are skipped. In a sufficiently large map, a normal interior edit marks nine tiles, an edge edit marks six, and a corner edit marks four. Smaller maps may mark fewer.

```text
 D D D
 D X D   X = edited parent (dirty)
 D D D   D = neighbor (dirty)
```

No-op setters and fractional-only deformation do not set or clear existing dirty flags. `setHeight()` clearing fractional-only detail without changing visible elevations also leaves dirty flags alone. Only explicit clearing functions reset flags.

New maps start clean, so the first full mesh or visualization must be constructed explicitly. Dirty flags are for subsequent changes, not a signal that uninitialized geometry already exists.

example integration (rebuild callback is supplied by the caller; it is not a terrain API):

```cpp
template<class RebuildTile>
void processDirtyTerrain(Terrain::TerrainMap& map, RebuildTile rebuild) {
    for (std::int32_t y = 0; y < map.getHeight(); ++y) {
        for (std::int32_t x = 0; x < map.getWidth(); ++x) {
            const Terrain::TileCoord c{x, y};
            if (map.isTileDirty(c)) {
                rebuild(map, c); // Should finish successfully before clearing
                map.clearTileDirty(c);
            }
        }
    }
}
```

This example assumes no terrain edits occur during rebuilding. If several systems consume dirty flags, coordinate their processing so one system does not clear a flag before another sees it. For larger worlds, a dirty-index queue or versioned updates may be useful later. The current neighborhood radius is a conservative choice; verify it against the final smoothing and blending algorithms.

## 11. Exceptions and limits

| Exception | Typical cause |
| --- | --- |
| `std::invalid_argument` | Nonpositive width or height, unsupported biome/material |
| `std::length_error` | Requested tile count exceeds vector capacity |
| `std::out_of_range` | Invalid tile coordinate or subtile index |
| `std::overflow_error` | Visible height or relative offset cannot be represented |
| `std::bad_alloc` (or allocator failure) | Insufficient memory for requested storage |

The constructor prevents tile-count arithmetic wraparound on ordinary 32-bit and 64-bit platforms; `max_size()` is a theoretical container limit, not a guarantee of available RAM. Use practical map dimensions. `setHeight()` takes a `Height` and `applyDeformation()` takes a `Deformation`, so validate wider or floating-point values before converting them to these parameter types. Values narrowed before the call cannot be recovered or validated by the function.

Coordinate lookups are constant time in the vector, sparse lookups are average constant time, and a deformation checks a fixed four subtiles and at most nine dirty tiles. `clearAllDirty()` and scanning all dirty flags are linear in the number of parent tiles. Dense storage scales with map area, while detail records scale with the number of tiles requiring detail. Actual memory usage depends on object padding, allocator overhead and hash table buckets.

## 12. Continuous spatial API

Include `Spatial/TerrainSpatial.h`; include `Spatial/Transform.h` directly if constructing a transform. `TerrainSpatial` is a non-owning view: its map must outlive it, and direct construction from a temporary map is deleted. Both scales must be positive finite floats. X and Y are horizontal; Z is height. North is increasing Y, east increasing X. The map covers the half-open world rectangle `[0, width * tileSize)` by `[0, height * tileSize)` (subject to float representation). All horizontal queries ignore input Z.

| Method | Behavior |
| --- | --- |
| `contains(position)` | Non-throwing horizontal containment; rejects non-finite X/Y. |
| `worldToTile(position)` | Truncates validated nonnegative grid coordinates to the parent tile. |
| `worldToSubTile(position)` | Uses fractional coordinates; east and north start at 0.5 inclusive. |
| `tileCenter(tile)` | XY at `(0.5, 0.5)` within the tile; Z is the interpolated world height. |
| `subTileCenter(subtile)` | XY at quarter-tile centers (0.25 or 0.75); Z is the raw world height. |
| `sampleRawHeight(position)` | Discrete subtile height times `heightUnit`. |
| `sampleHeight(position)` | Bilinear interpolation of adjacent quarter-tile-center samples, scaled by `heightUnit`. |
| `groundTransform(transform, offset)` | Updates only Z to sampled height plus finite offset; failure leaves it unchanged. |

The interpolation uses a virtual grid with twice the parent width and height. In normalized tile units, sample indices are `2*x - 0.5` and `2*y - 0.5`; clamp each index to the available sample range. Interpolate along X at the lower and upper Y rows, then along Y. The surface is continuous across tile boundaries; it is flat in the outer quarter-tile margins along the clamped axis. It need not have continuous derivatives. The stored integer heights are exact; spatial math returns float values with double intermediates. Centers that round into a different tile/subtile throw `std::overflow_error`. The API rejects outside positions with `std::out_of_range`; non-finite scale or grounding offset with `std::invalid_argument`; nonrepresentable results with `std::overflow_error`.

```cpp
#include "Spatial/TerrainSpatial.h"
#include "Spatial/Transform.h"

void exampleSampling() {
    Terrain::TerrainMap map(8, 8);
    map.setHeight({2, 2}, 10);
    map.applyDeformation({{2, 2}, Terrain::SubTileIndex::NorthWest}, 1500);
    Spatial::TerrainSpatial surface(map, 1.0f, 0.1f);
    Spatial::Transform entity;
    entity.position = {2.25f, 2.75f, 0.0f};
    surface.groundTransform(entity); // z is approximately 1.1
}
```

## 13. Verification and integration

See [the root README](../README.md) for CMake/CTest commands, [Spatial and math hardening](SpatialHardening.md) for numerical contracts, and [Performance analysis](Performance.md) for methodology and actual run results. The library is single-threaded unless externally synchronized. It makes no portable binary serialization guarantee, even for trivially copyable tiles. The 6-byte tile and 24-byte detail constraints intentionally restrict support to platforms with those layouts. Do not use fast-math or flush-to-zero modes with the numerical validation code.
