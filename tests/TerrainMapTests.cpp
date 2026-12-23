#include "Terrain/TerrainMap.h"
#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>


namespace {
using namespace Terrain;
std::size_t checks = 0;
void check(bool condition, const char* message) {
    ++checks;
    if (!condition) throw std::runtime_error(message);
}

template<class Exception, class F>
void expectThrow(F action, const char* message) {
    ++checks;
    try { action(); }
    catch (const Exception&) { return; }
    catch (const std::exception& error) {
        throw std::runtime_error(std::string(message) + ": wrong exception: " + error.what());
    }
    throw std::runtime_error(std::string(message) + ": no exception");
}

constexpr std::array<SubTileIndex, SUBTILE_COUNT> indices{
    SubTileIndex::NorthWest, SubTileIndex::NorthEast,
    SubTileIndex::SouthWest, SubTileIndex::SouthEast
};
constexpr auto minHeight = std::numeric_limits<Height>::min();
constexpr auto maxHeight = std::numeric_limits<Height>::max();
static_assert(sizeof(TerrainTile) == 6);
static_assert(sizeof(TerrainDetail) == 24);
static_assert(std::is_trivially_copyable_v<TerrainTile>);
static_assert(std::is_trivially_copyable_v<TerrainDetail>);
static_assert(!std::is_copy_constructible_v<TerrainMap>);
static_assert(!std::is_copy_assignable_v<TerrainMap>);
static_assert(!std::is_move_constructible_v<TerrainMap>);
static_assert(!std::is_move_assignable_v<TerrainMap>);
static_assert(TileCoord{2, 3} == TileCoord{2, 3});
static_assert(SubTileCoord{{0, 0}, SubTileIndex::NorthWest} == SubTileCoord{});

void checkHeights(const TerrainMap& map, TileCoord tile,
                  const std::array<int, SUBTILE_COUNT>& expected) {
    for (std::size_t i = 0; i < indices.size(); ++i) {
        check(map.getSubTileHeight({tile, indices[i]}) == expected[i], "absolute subtile height");
    }
    int sum = 0;
    for (int h : expected) sum += h;
    check(map.getTile(tile).height == sum / SUBTILE_COUNT, "parent mean truncates toward zero");
}

void checkDirtyNeighborhood(const TerrainMap& map, TileCoord center) {
    for (int y = 0; y < map.getHeight(); ++y) {
        for (int x = 0; x < map.getWidth(); ++x) {
            const bool expected = x >= center.x - 1 && x <= center.x + 1 && y >= center.y - 1 && y <= center.y + 1;
            check(map.isTileDirty({x, y}) == expected, "dirty neighborhood mismatch");
        }
    }
}

void checkClean(const TerrainMap& map) {
    for (int y = 0; y < map.getHeight(); ++y)
        for (int x = 0; x < map.getWidth(); ++x)
            check(!map.isTileDirty({x, y}), "tile should be clean");
}

void testConstructionAndBounds() {
    TerrainMap map(7, 3);
    check(map.getWidth() == 7 && map.getHeight() == 3, "rectangular dimensions");
    for (int y = 0; y < 3; ++y) {
        for (int x = 0; x < 7; ++x) {
            const TileCoord coord{x, y};
            check(map.isInBounds(coord), "valid coordinate");
            const auto& tile = map.getTile(coord);
            check(tile.height == 0 && tile.material == MaterialType::Grass &&
                  tile.biome == BiomeType::Grassland && !tile.hasDetail && !tile.isDirty,
                  "default tile values");
            checkHeights(map, coord, {0, 0, 0, 0});
        }
    }
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 7; ++x)
            map.setHeight({x, y}, static_cast<Height>(1 + y * 7 + x));
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 7; ++x)
            check(map.getTile({x, y}).height == 1 + y * 7 + x, "distinct row-major cells");
    for (TileCoord coord : {TileCoord{-1, 0}, {0, -1}, {7, 0}, {0, 3}, {std::numeric_limits<std::int32_t>::max(), 0}, {0, std::numeric_limits<std::int32_t>::min()}}) {
        check(!map.isInBounds(coord), "invalid coordinate");
        expectThrow<std::out_of_range>([&]{ map.getTile(coord); }, "getTile bounds");
        expectThrow<std::out_of_range>([&]{ map.setHeight(coord, 1); }, "setHeight bounds");
        expectThrow<std::out_of_range>([&]{ map.setBiome(coord, BiomeType::Forest); }, "setBiome bounds");
        expectThrow<std::out_of_range>([&]{ map.setMaterial(coord, MaterialType::Mud); }, "setMaterial bounds");
        expectThrow<std::out_of_range>([&]{ map.getSubTileHeight({coord, indices[0]}); }, "subtile bounds");
        expectThrow<std::out_of_range>([&]{ map.applyDeformation({coord, indices[0]}, 0); }, "deformation bounds even for zero");
        expectThrow<std::out_of_range>([&]{ map.isTileDirty(coord); }, "dirty bounds");
        expectThrow<std::out_of_range>([&]{ map.clearTileDirty(coord); }, "clear bounds");
    }
    for (TileCoord dimensions : {TileCoord{0, 1}, {1, 0}, {-1, 1}, {1, -1}, {0, 0}})
        expectThrow<std::invalid_argument>([&]{ TerrainMap invalid(dimensions.x, dimensions.y); }, "invalid dimensions");
    constexpr auto huge = std::numeric_limits<std::int32_t>::max();
    const auto side = static_cast<std::size_t>(huge);
    if (side > std::vector<TerrainTile>{}.max_size() / side)
        expectThrow<std::length_error>([&]{ TerrainMap invalid(huge, huge); }, "tile count capacity guard");
    TerrainMap single(1, 1);
    check(single.isInBounds({0, 0}), "single tile map");
    single.setHeight({0, 0}, 7);
    checkDirtyNeighborhood(single, {0, 0});
}

void testSettersAndDirtyFlags() {
    TerrainMap map(5, 4);
    const TileCoord center{2, 2};
    map.setHeight(center, 0);
    map.setBiome(center, BiomeType::Grassland);
    map.setMaterial(center, MaterialType::Grass);
    checkClean(map);
    map.setHeight(center, -12);
    checkHeights(map, center, {-12, -12, -12, -12});
    checkDirtyNeighborhood(map, center);
    map.clearTileDirty(center);
    check(!map.isTileDirty(center) && map.isTileDirty({1, 1}), "clear only selected tile");
    map.clearAllDirty();
    checkClean(map);
    map.setBiome({0, 0}, BiomeType::BambooForest);
    checkDirtyNeighborhood(map, {0, 0});
    map.clearAllDirty();
    map.setMaterial({4, 1}, MaterialType::Stone);
    checkDirtyNeighborhood(map, {4, 1});
    map.clearAllDirty();
    map.setMaterial({4, 1}, MaterialType::Stone);
    map.setBiome({0, 0}, BiomeType::BambooForest);
    checkClean(map);
    for (auto bad : {BiomeType::Count, static_cast<BiomeType>(255)})
        expectThrow<std::invalid_argument>([&]{ map.setBiome(center, bad); }, "invalid biome");
    for (auto bad : {MaterialType::Count, static_cast<MaterialType>(255)})
        expectThrow<std::invalid_argument>([&]{ map.setMaterial(center, bad); }, "invalid material");
    check(map.getTile(center).biome == BiomeType::Grassland &&
          map.getTile(center).material == MaterialType::Grass, "invalid enum leaves state intact");
    checkClean(map);
    map.applyDeformation({center, indices[0]}, 2500);
    map.setBiome(center, BiomeType::Forest);
    map.setMaterial(center, MaterialType::Mud);
    checkHeights(map, center, {-10, -12, -12, -12});
    check(map.getTile(center).hasDetail, "metadata setters preserve detail");
    map.applyDeformation({center, indices[0]}, 500);
    checkHeights(map, center, {-9, -12, -12, -12});
    map.clearAllDirty();
    const Height parent = map.getTile(center).height;
    map.setHeight(center, parent);
    checkHeights(map, center, {parent, parent, parent, parent});
    check(!map.getTile(center).hasDetail, "flatten removes detail");
    checkDirtyNeighborhood(map, center);
    check(map.getTile(center).biome == BiomeType::Forest && map.getTile(center).material == MaterialType::Mud,
          "height setter preserves metadata");
}

void testAccumulationAndCleanup() {
    TerrainMap map(3, 3);
    const TileCoord tile{1, 1};
    const SubTileCoord nw{tile, indices[0]};
    map.applyDeformation(nw, 0);
    check(!map.getTile(tile).hasDetail, "zero deformation does not allocate detail");
    map.applyDeformation(nw, 999);
    check(map.getTile(tile).hasDetail, "fractional deformation retained");
    checkHeights(map, tile, {0, 0, 0, 0});
    checkClean(map);
    map.applyDeformation(nw, 1);
    checkHeights(map, tile, {1, 0, 0, 0});
    checkDirtyNeighborhood(map, tile);
    map.clearAllDirty();
    map.applyDeformation(nw, -1000);
    checkHeights(map, tile, {0, 0, 0, 0});
    check(!map.getTile(tile).hasDetail, "inverse whole deformation removes detail");
    map.clearAllDirty();
    map.applyDeformation(nw, -999);
    map.applyDeformation(nw, -1);
    checkHeights(map, tile, {-1, 0, 0, 0});
    map.applyDeformation(nw, 1000);
    map.clearAllDirty();
    map.applyDeformation(nw, -500);
    map.applyDeformation(nw, 500);
    check(!map.getTile(tile).hasDetail, "cancelled fractional deformation removes detail");
    checkClean(map);
    map.applyDeformation(nw, 750);
    map.setHeight(tile, 0);
    check(!map.getTile(tile).hasDetail, "same-height setter discards residual");
    checkClean(map);
    map.applyDeformation(nw, 250);
    checkHeights(map, tile, {0, 0, 0, 0});
    map.setHeight(tile, 10);
    for (auto idx : indices) map.applyDeformation({tile, idx}, 2000);
    checkHeights(map, tile, {12, 12, 12, 12});
    check(!map.getTile(tile).hasDetail, "uniform raised tile no longer needs detail");
    const SubTileCoord bad{tile, static_cast<SubTileIndex>(255)};
    expectThrow<std::out_of_range>([&]{ map.getSubTileHeight(bad); }, "invalid subtile index");
    expectThrow<std::out_of_range>([&]{ map.applyDeformation(bad, 0); }, "invalid index even for zero");
    map.applyDeformation(nw, 1);
    expectThrow<std::out_of_range>([&]{ map.getSubTileHeight(bad); }, "invalid index with detail");
}

void testOverflowAndRollback() {
    TerrainMap map(3, 3);
    const TileCoord tile{1, 1};
    const SubTileCoord nw{tile, indices[0]};
    map.setHeight(tile, maxHeight);
    map.clearAllDirty();
    expectThrow<std::overflow_error>([&]{ map.applyDeformation(nw, 1000); }, "positive height overflow");
    checkHeights(map, tile, {maxHeight, maxHeight, maxHeight, maxHeight});
    check(!map.getTile(tile).hasDetail, "failed allocation-free change leaves no detail");
    checkClean(map);
    map.setHeight(tile, minHeight);
    map.clearAllDirty();
    expectThrow<std::overflow_error>([&]{ map.applyDeformation(nw, -1000); }, "negative height overflow");
    expectThrow<std::overflow_error>([&]{ map.applyDeformation(nw, 65535000); }, "positive offset overflow with valid absolute heights");
    checkHeights(map, tile, {minHeight, minHeight, minHeight, minHeight});
    check(!map.getTile(tile).hasDetail, "failed offset change leaves no detail");
    checkClean(map);
    map.applyDeformation(nw, 100);
    expectThrow<std::overflow_error>([&]{ map.applyDeformation(nw, std::numeric_limits<Deformation>::max()); }, "wide positive intermediate");
    expectThrow<std::overflow_error>([&]{ map.applyDeformation(nw, std::numeric_limits<Deformation>::min()); }, "wide negative amount");
    checkHeights(map, tile, {minHeight, minHeight, minHeight, minHeight});
    check(map.getTile(tile).hasDetail, "failed change preserves detail");
    checkClean(map);
    map.applyDeformation(nw, 900);
    checkHeights(map, tile, {minHeight + 1, minHeight, minHeight, minHeight});
    map.setHeight(tile, maxHeight);
    map.clearAllDirty();
    expectThrow<std::overflow_error>([&]{ map.applyDeformation(nw, -65535000); }, "negative offset overflow with valid absolute heights");
    checkHeights(map, tile, {maxHeight, maxHeight, maxHeight, maxHeight});
    checkClean(map);
}

void testRandomizedReference() {
    constexpr int width = 7, height = 5;
    struct ModelTile { std::array<int, 4> h{}; std::array<int, 4> remainder{}; };
    std::array<ModelTile, width * height> model{};
    TerrainMap map(width, height);
    std::mt19937 rng(0xC0FFEEu);
    std::uniform_int_distribution<int> xDist(0, width - 1), yDist(0, height - 1),
        subDist(0, 3), amountDist(-4500, 4500), heightDist(-100, 100), actionDist(0, 9);
    for (int step = 0; step < 5000; ++step) {
        const TileCoord coord{xDist(rng), yDist(rng)};
        const auto index = static_cast<std::size_t>(coord.y * width + coord.x);
        auto& expected = model[index];
        map.clearAllDirty();
        bool changed = false;
        if (actionDist(rng) == 0) {
            const int h = heightDist(rng);
            for (int old : expected.h) changed = changed || old != h;
            expected.h.fill(h);
            expected.remainder.fill(0);
            map.setHeight(coord, static_cast<Height>(h));
        } else {
            const auto sub = static_cast<std::size_t>(subDist(rng));
            const int amount = amountDist(rng);
            const int total = expected.remainder[sub] + amount;
            const int delta = total / DEFORMATION_PER_HEIGHT;
            expected.h[sub] += delta;
            expected.remainder[sub] = total - delta * DEFORMATION_PER_HEIGHT;
            changed = delta != 0;
            map.applyDeformation({coord, indices[sub]}, static_cast<Deformation>(amount));
        }
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const TileCoord current{x, y};
                const auto& reference = model[static_cast<std::size_t>(y * width + x)];
                checkHeights(map, current, reference.h);
                bool hasDetail = false;
                for (std::size_t i = 0; i < indices.size(); ++i)
                    hasDetail = hasDetail || reference.h[i] != reference.h[0] || reference.remainder[i] != 0;
                check(map.getTile(current).hasDetail == hasDetail, "reference detail presence");
                const bool neighbor = x >= coord.x - 1 && x <= coord.x + 1 && y >= coord.y - 1 && y <= coord.y + 1;
                check(map.isTileDirty(current) == (changed && neighbor), "reference dirty flags");
            }
        }
    }
}
}

int main() {
    try {
        testConstructionAndBounds();
        testSettersAndDirtyFlags();
        testAccumulationAndCleanup();
        testOverflowAndRollback();
        testRandomizedReference();
        std::cout << "TerrainMapTests: " << checks << " checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "TerrainMapTests failed at check " << checks << ": " << error.what() << '\n';
        return 1;
    }
}
