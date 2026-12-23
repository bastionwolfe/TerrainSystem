#include "Spatial/TerrainSpatial.h"
#include "Spatial/Transform.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>


namespace {
using namespace Terrain;
using Spatial::TerrainSpatial;
using Math::Vector3;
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

void near(float actual, double expected, const char* message, double tolerance = 0.0001) {
    ++checks;
    if (!std::isfinite(actual) || std::fabs(static_cast<double>(actual) - expected) > tolerance)
        throw std::runtime_error(std::string(message) + ": expected " + std::to_string(expected) + ", got " + std::to_string(actual));
}

struct Quarter { SubTileIndex index; double x, y; };
constexpr std::array<Quarter, 4> quarters{{
    {SubTileIndex::NorthWest, 0.25, 0.75}, {SubTileIndex::NorthEast, 0.75, 0.75},
    {SubTileIndex::SouthWest, 0.25, 0.25}, {SubTileIndex::SouthEast, 0.75, 0.25}
}};
static_assert(!std::is_constructible_v<TerrainSpatial, TerrainMap&&>);
static_assert(std::is_constructible_v<TerrainSpatial, const TerrainMap&>);
void testContainmentAndConversion() {
    TerrainMap map(4, 3);
    TerrainSpatial spatial(map, 2.0f, 3.0f);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    for (float invalid : {0.0f, -1.0f, nan, inf, -inf}) {
        expectThrow<std::invalid_argument>([&]{ TerrainSpatial bad(map, invalid, 1); }, "invalid tile scale");
        expectThrow<std::invalid_argument>([&]{ TerrainSpatial bad(map, 1, invalid); }, "invalid height scale");
    }
    check(spatial.contains({0, 0, nan}), "containment ignores z");
    check(spatial.contains({std::nextafter(8.0f, 0.0f), std::nextafter(6.0f, 0.0f), inf}), "just inside outer boundary");
    for (Vector3 p : {Vector3{-0.01f, 0, 0}, {0, -0.01f, 0}, {8, 0, 0}, {0, 6, 0},
                      {nan, 0, 0}, {0, nan, 0}, {inf, 0, 0}, {0, -inf, 0}}) {
        check(!spatial.contains(p), "invalid horizontal coordinate");
        expectThrow<std::out_of_range>([&]{ spatial.worldToTile(p); }, "invalid world-to-tile");
        expectThrow<std::out_of_range>([&]{ spatial.worldToSubTile(p); }, "invalid world-to-subtile");
        expectThrow<std::out_of_range>([&]{ spatial.sampleRawHeight(p); }, "invalid raw sample");
        expectThrow<std::out_of_range>([&]{ spatial.sampleHeight(p); }, "invalid smooth sample");
    }
    check(spatial.worldToTile({2, 4, 0}) == TileCoord{1, 2}, "exact tile boundary selects next tile");
    check(spatial.worldToTile({std::nextafter(2.0f, 0.0f), 4, 0}) == TileCoord{0, 2}, "just before tile boundary");
    check(spatial.worldToSubTile({1, 1, 0}) == SubTileCoord{{0, 0}, SubTileIndex::NorthEast}, "half-tile boundary is east/north");
    check(spatial.worldToSubTile({std::nextafter(1.0f, 0.0f), 1, 0}).index == SubTileIndex::NorthWest, "west half boundary");
    check(spatial.worldToSubTile({1, std::nextafter(1.0f, 0.0f), 0}).index == SubTileIndex::SouthEast, "south half boundary");
    for (int y = 0; y < 3; ++y) {
        for (int x = 0; x < 4; ++x) {
            const TileCoord tile{x, y};
            const auto center = spatial.tileCenter(tile);
            near(center.x, (x + 0.5) * 2, "tile center x");
            near(center.y, (y + 0.5) * 2, "tile center y");
            near(center.z, 0, "flat tile center height");
            check(spatial.worldToTile(center) == tile, "tile center round trip");
            for (auto q : quarters) {
                const SubTileCoord sub{tile, q.index};
                const auto point = spatial.subTileCenter(sub);
                near(point.x, (x + q.x) * 2, "subtile center x");
                near(point.y, (y + q.y) * 2, "subtile center y");
                near(point.z, 0, "flat subtile center height");
                check(spatial.worldToSubTile(point) == sub, "subtile center round trip");
            }
        }
    }
    expectThrow<std::out_of_range>([&]{ spatial.tileCenter({4, 0}); }, "invalid tile center");
    expectThrow<std::out_of_range>([&]{ spatial.subTileCenter({{0, 0}, static_cast<SubTileIndex>(255)}); }, "invalid subtile center index");
    expectThrow<std::out_of_range>([&]{ spatial.subTileCenter({{-1, 0}, quarters[0].index}); }, "invalid subtile center tile");
}

void testBilinearAndClamping() {
    TerrainMap map(1, 1);
    TerrainSpatial spatial(map);
    map.applyDeformation({{0, 0}, SubTileIndex::SouthEast}, 8000);
    map.applyDeformation({{0, 0}, SubTileIndex::NorthWest}, 4000);
    map.applyDeformation({{0, 0}, SubTileIndex::NorthEast}, 20000);
    for (std::size_t i = 0; i < quarters.size(); ++i) {
        constexpr std::array<int, 4> expected{4, 20, 0, 8};
        const auto q = quarters[i];
        const Vector3 p{static_cast<float>(q.x), static_cast<float>(q.y), 123};
        near(spatial.sampleHeight(p), expected[i], "interpolation exactly at a sample");
        near(spatial.sampleRawHeight(p), expected[i], "raw sample orientation");
        near(spatial.subTileCenter({{0, 0}, q.index}).z, expected[i], "subtile center uses raw height");
    }
    near(spatial.sampleHeight({0.5f, 0.5f, 0}), 8, "four-way midpoint");
    near(spatial.tileCenter({0, 0}).z, 8, "tile center interpolated height");
    near(spatial.sampleHeight({0.375f, 0.625f, 0}), 6.5, "non-planar bilinear weighted sample");
    near(spatial.sampleHeight({0, 0.5f, 0}), 2, "west edge clamp");
    near(spatial.sampleHeight({0.99f, 0.5f, 0}), 14, "east edge clamp");
    near(spatial.sampleHeight({0.5f, 0, 0}), 4, "south edge clamp");
    near(spatial.sampleHeight({0.5f, 0.99f, 0}), 12, "north edge clamp");
    near(spatial.sampleHeight({0, 0, 0}), 0, "corner clamp");
    near(spatial.sampleHeight({0.99f, 0.99f, 0}), 20, "opposite corner clamp");
    near(spatial.sampleRawHeight({0.49f, 0.49f, 0}), 0, "raw height not interpolated");
    map.setHeight({0, 0}, -7);
    near(spatial.sampleHeight({0.4f, 0.8f, 0}), -7, "live view after flattening");
}

void testAnalyticPlane() {
    TerrainMap map(5, 3);
    TerrainSpatial spatial(map, 2.0f, 1.5f);
    auto plane = [](double x, double y) { return 4*x - 8*y + 5; };
    for (int y = 0; y < map.getHeight(); ++y)
        for (int x = 0; x < map.getWidth(); ++x)
            for (auto q : quarters) {
                const int h = static_cast<int>(plane(x + q.x, y + q.y));
                map.applyDeformation({{x, y}, q.index}, h * DEFORMATION_PER_HEIGHT);
            }
    for (int y = 0; y < map.getHeight(); ++y)
        for (int x = 0; x < map.getWidth(); ++x)
            for (auto q : quarters) {
                const auto p = spatial.subTileCenter({{x, y}, q.index});
                near(p.z, plane(x + q.x, y + q.y) * 1.5, "scaled sample center");
                near(spatial.sampleHeight(p), p.z, "sample center round trip");
            }
    std::mt19937 rng(123456u);
    std::uniform_int_distribution<int> xDist(0, 9999), yDist(0, 5999);
    for (int i = 0; i < 5000; ++i) {
        const Vector3 p{static_cast<float>(xDist(rng)) / 1000.0f,
                        static_cast<float>(yDist(rng)) / 1000.0f, -100};
        const double gx = static_cast<double>(p.x) / 2;
        const double gy = static_cast<double>(p.y) / 2;
        const double expected = plane(std::clamp(gx, 0.25, 4.75), std::clamp(gy, 0.25, 2.75)) * 1.5;
        near(spatial.sampleHeight(p), expected, "analytic plane sample");
        const double rx = std::floor(gx * 2) / 2 + 0.25;
        const double ry = std::floor(gy * 2) / 2 + 0.25;
        near(spatial.sampleRawHeight(p), plane(rx, ry) * 1.5, "analytic raw sample");
    }
    for (int x = 1; x < map.getWidth(); ++x) {
        const float boundary = static_cast<float>(x * 2);
        near(spatial.sampleHeight({std::nextafter(boundary, 0.0f), 2.5f, 0}),
             spatial.sampleHeight({std::nextafter(boundary, 100.0f), 2.5f, 0}), "x seam continuity");
    }
    for (int y = 1; y < map.getHeight(); ++y) {
        const float boundary = static_cast<float>(y * 2);
        near(spatial.sampleHeight({3.5f, std::nextafter(boundary, 0.0f), 0}),
             spatial.sampleHeight({3.5f, std::nextafter(boundary, 100.0f), 0}), "y seam continuity");
    }
}

void testGroundingAndOverflow() {
    TerrainMap map(2, 2);
    TerrainSpatial spatial(map, 2, 3);
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x) map.setHeight({x, y}, 4);
    Spatial::Transform transform{};
    transform.position = {1.5f, 2.5f, -99};
    transform.rotation = {0, 0, 0, 1};
    transform.scale = {2, 3, 4};
    spatial.groundTransform(transform, 0.75f);
    near(transform.position.z, 12.75, "ground plus offset");
    spatial.groundTransform(transform, -2);
    near(transform.position.z, 10, "negative vertical offset");
    check(transform.position.x == 1.5f && transform.position.y == 2.5f &&
          transform.rotation.w == 0 && transform.rotation.x == 0 && transform.rotation.y == 0 && transform.rotation.z == 1 &&
          transform.scale.x == 2 && transform.scale.y == 3 && transform.scale.z == 4, "grounding changes only z");
    expectThrow<std::invalid_argument>([&]{ spatial.groundTransform(transform, std::numeric_limits<float>::infinity()); }, "nonfinite offset");
    near(transform.position.z, 10, "failed grounding preserves z");
    transform.position.x = -1;
    expectThrow<std::out_of_range>([&]{ spatial.groundTransform(transform); }, "out of bounds grounding");
    near(transform.position.z, 10, "out of bounds grounding preserves z");
    const float max = std::numeric_limits<float>::max();
    TerrainSpatial hugeHeight(map, 1, max);
    expectThrow<std::overflow_error>([&]{ hugeHeight.sampleRawHeight({0.25f, 0.25f, 0}); }, "raw scaled height overflow");
    expectThrow<std::overflow_error>([&]{ hugeHeight.sampleHeight({0.5f, 0.5f, 0}); }, "smooth scaled height overflow");
    expectThrow<std::overflow_error>([&]{ hugeHeight.tileCenter({0, 0}); }, "tile center height overflow");
    expectThrow<std::overflow_error>([&]{ hugeHeight.subTileCenter({{0, 0}, quarters[0].index}); }, "subtile center height overflow");
    transform.position = {0.5f, 0.5f, 123};
    expectThrow<std::overflow_error>([&]{ hugeHeight.groundTransform(transform); }, "ground height overflow");
    near(transform.position.z, 123, "overflow grounding preserves z");
    TerrainSpatial hugeTile(map, max, 1);
    expectThrow<std::overflow_error>([&]{ hugeTile.tileCenter({1, 0}); }, "world center coordinate overflow");
    const float tiny = std::numeric_limits<float>::denorm_min();
    if (tiny > 0) {
        TerrainSpatial tinyTile(map, tiny, 1);
        expectThrow<std::overflow_error>([&]{ tinyTile.subTileCenter({{0, 0}, SubTileIndex::NorthEast}); }, "unrepresentable subtile center");
    }
}
}

int main() {
    try {
        testContainmentAndConversion();
        testBilinearAndClamping();
        testAnalyticPlane();
        testGroundingAndOverflow();
        std::cout << "TerrainSpatialTests: " << checks << " checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "TerrainSpatialTests failed at check " << checks << ": " << error.what() << '\n';
        return 1;
    }
}
