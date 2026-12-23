#include "BenchmarkSupport.h"
#include <exception>


namespace {
    using namespace Terrain;
    struct DenseTile { TerrainTile tile; TerrainDetail detail; };
    constexpr std::int32_t side = 512;

    void benchmarkDensity(int percentage, const std::vector<TileCoord>& ordered, const std::vector<TileCoord>& shuffled) {
        TerrainMap sparse(side, side);
        std::vector<DenseTile> dense(ordered.size());
        Bench::initialize(sparse, ordered);
        auto index = [](TileCoord c) { return static_cast<std::size_t>(c.y) * side + c.x; };
        for (auto c : ordered) dense[index(c)].tile.height = Bench::baseHeight(c);
        const std::size_t count = ordered.size() * static_cast<std::size_t>(percentage) / 100;
        for (std::size_t i = 0; i < count; ++i) {
            const auto c = shuffled[i];
            sparse.applyDeformation({c, SubTileIndex::NorthWest}, 1000);
            auto& d = dense[index(c)];
            d.tile.hasDetail = true;
            d.detail.heightOffsets[0] = 1;
        }
        std::size_t actualCount = 0;
        for (auto c : ordered) {
            const auto& d = dense[index(c)];
            actualCount += sparse.getTile(c).hasDetail ? 1u : 0u;
            for (std::size_t i = 0; i < SUBTILE_COUNT; ++i) {
                if (sparse.getSubTileHeight({c, static_cast<SubTileIndex>(i)}) !=
                    d.tile.height + d.detail.heightOffsets[i])
                    throw std::runtime_error("Dense and sparse fixtures differ");
            }
        }
        if (actualCount != count) throw std::runtime_error("Unexpected detail count");
        const auto base = ordered.size() * sizeof(TerrainTile);
        const auto detail = count * sizeof(TerrainDetail);
        const auto denseBytes = dense.size() * sizeof(DenseTile);
        std::cout << "\nDensity " << percentage << "% (" << count << " entries)\n"
                  << "  Sparse payload lower bound: " << (base + detail) / 1048576.0 << " MiB\n"
                  << "  Dense element storage:      " << denseBytes / 1048576.0 << " MiB\n";
        auto compare = [&](const char* order, const auto& coords) {
            Bench::run(std::string("Sparse NW height / ") + order, coords.size(), [&] {
                return Bench::measure([&] {
                    std::int64_t sum = 0;
                    for (auto c : coords) sum += sparse.getSubTileHeight({c, SubTileIndex::NorthWest});
                    return sum;
                });
            });
            Bench::run(std::string("Dense NW height / ") + order, coords.size(), [&] {
                return Bench::measure([&] {
                    std::int64_t sum = 0;
                    for (auto c : coords) {
                        const auto& d = dense[index(c)];
                        sum += d.tile.height + d.detail.heightOffsets[0];
                    }
                    return sum;
                });
            });
        };
        compare("sequential", ordered);
        compare("shuffled", shuffled);
    }
}

int main() {
    try {
        Bench::banner("Terrain storage comparison");
        std::cout << "sizeof(TerrainTile)=" << sizeof(TerrainTile)
                  << ", sizeof(TerrainDetail)=" << sizeof(TerrainDetail)
                  << ", sizeof(DenseTile)=" << sizeof(DenseTile) << " bytes\n"
                  << "Sparse payload excludes hash keys, nodes, buckets, allocator overhead and capacity.\n"
                  << "Dense baseline uses direct indexing, without public API checks.\n";
        const auto ordered = Bench::coordinates(side);
        auto shuffled = ordered;
        std::mt19937 generator(Bench::seed);
        std::shuffle(shuffled.begin(), shuffled.end(), generator);
        for (int density : {0, 1, 5, 10, 25, 50, 75, 100})
            benchmarkDensity(density, ordered, shuffled);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
