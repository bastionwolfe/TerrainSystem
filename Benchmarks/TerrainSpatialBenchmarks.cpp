#include "BenchmarkSupport.h"
#include "Spatial/TerrainSpatial.h"
#include "Spatial/Transform.h"
#include <exception>


namespace {
    using namespace Terrain;
    constexpr std::int32_t side = 512;
    constexpr std::size_t count = 500000;

    void benchmarkSampling(bool detailed, const std::vector<Math::Vector3>& positions) {
        TerrainMap map(side, side);
        const auto coords = Bench::coordinates(side);
        Bench::initialize(map, coords);
        if (detailed) {
            auto shuffled = coords;
            std::mt19937 generator(Bench::seed);
            std::shuffle(shuffled.begin(), shuffled.end(), generator);
            for (std::size_t i = 0; i < shuffled.size()/10; ++i)
                map.applyDeformation({shuffled[i], SubTileIndex::NorthWest}, 1000);
        }
        const Spatial::TerrainSpatial spatial(map, 1.0f, 0.5f);
        std::cout << "\n" << (detailed ? "10% detailed tiles" : "No detailed tiles") << '\n';
        auto query = [&](const char* name, auto evaluate) {
            Bench::run(name, positions.size(), [&] {
                return Bench::measure([&] {
                    double sum = 0.0;
                    for (const auto& pos : positions) sum += evaluate(pos);
                    return sum;
                });
            });
        };
        query("worldToTile", [&](const auto& p) {
            const auto c = spatial.worldToTile(p);
            return c.x + c.y;
        });
        query("worldToSubTile", [&](const auto& p) {
            const auto c = spatial.worldToSubTile(p);
            return c.tile.x + c.tile.y + static_cast<int>(c.index);
        });
        query("sampleRawHeight", [&](const auto& p) { return spatial.sampleRawHeight(p); });
        query("sampleHeight (bilinear)", [&](const auto& p) { return spatial.sampleHeight(p); });
        query("groundTransform", [&](const auto& p) {
            Spatial::Transform transform{};
            transform.position = p;
            spatial.groundTransform(transform, 0.25f);
            return transform.position.z;
        });
    }
}

int main() {
    try {
        Bench::banner("TerrainSpatial benchmarks");
        std::mt19937 generator(Bench::seed);
        std::uniform_int_distribution<int> coordinate(0, side * 1024 - 1);
        std::vector<Math::Vector3> positions;
        positions.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            const float x = coordinate(generator) / 1024.0f;
            const float y = coordinate(generator) / 1024.0f;
            positions.push_back({x, y, 0.0f});
        }
        benchmarkSampling(false, positions);
        benchmarkSampling(true, positions);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
