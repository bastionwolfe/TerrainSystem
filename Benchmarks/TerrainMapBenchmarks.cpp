#include "BenchmarkSupport.h"
#include <exception>


namespace {
    using namespace Terrain;

    void benchmarkAccess(std::int32_t side) {
        const auto sequential = Bench::coordinates(side);
        auto random = sequential;
        std::mt19937 generator(Bench::seed);
        std::shuffle(random.begin(), random.end(), generator);
        TerrainMap map(side, side);
        Bench::initialize(map, sequential);
        std::cout << "\nMap " << side << 'x' << side << "; tile payload "
                  << sequential.size() * sizeof(TerrainTile) / 1048576.0 << " MiB\n";
        auto read = [&](const auto& coords) {
            return Bench::measure([&] {
                std::int64_t sum = 0;
                for (const auto c : coords) sum += map.getTile(c).height;
                return sum;
            });
        };
        Bench::run("getTile sequential", sequential.size(), [&] { return read(sequential); });
        Bench::run("getTile shuffled", random.size(), [&] { return read(random); });
        Bench::run("clearAllDirty (per tile visited)", sequential.size(), [&] {
            for (const auto c : sequential) map.setBiome(c, BiomeType::Forest);
            const auto sample = Bench::measure([&] {
                map.clearAllDirty();
                return 0.0;
            });
            for (const auto c : sequential) {
                if (map.isTileDirty(c)) throw std::runtime_error("Dirty flag not cleared");
            }
            for (const auto c : sequential) map.setBiome(c, BiomeType::Grassland);
            return sample;
        });
    }

    void benchmarkDeformation() {
        constexpr std::int32_t side = 512;
        auto coords = Bench::coordinates(side);
        std::mt19937 generator(Bench::seed);
        std::shuffle(coords.begin(), coords.end(), generator);
        coords.resize(100000);
        const auto nw = SubTileIndex::NorthWest;
        std::cout << "\nDeformation: " << coords.size() << " distinct shuffled tiles, fresh map per trial\n";
        auto workload = [&](const char* label, Deformation initial, Deformation amount,
                            bool expectedDetail, Height expectedHeight) {
            Bench::run(label, coords.size(), [&] {
                TerrainMap map(side, side);
                if (initial != 0)
                    for (const auto c : coords) map.applyDeformation({c,nw}, initial);
                map.clearAllDirty();
                auto sample = Bench::measure([&] {
                    for (const auto c : coords) map.applyDeformation({c,nw}, amount);
                    return 0.0;
                });
                for (const auto c : coords) {
                    const auto h = map.getSubTileHeight({c,nw});
                    const auto& tile = map.getTile(c);
                    if (h != expectedHeight || tile.hasDetail != expectedDetail)
                        throw std::runtime_error("Unexpected deformation result");
                    sample.checksum += h + (tile.hasDetail ? 1 : 0);
                }
                return sample;
            });
        };
        workload("Fractional deformation: create detail", 0, 250, true, 0);
        workload("Fractional deformation: update detail", 250, 250, true, 0);
        workload("Fractional deformation: remove detail", 250, -250, false, 0);
        workload("Whole-height deformation: create detail", 0, 1000, true, 1);
        workload("Whole-height deformation: update detail", 1000, 1000, true, 2);
        workload("Whole-height deformation: remove detail", 1000, -1000, false, 0);
    }
}

int main() {
    try {
        Bench::banner("TerrainMap benchmarks");
        for (const auto side : {256, 1024, 2048}) benchmarkAccess(side);
        benchmarkDeformation();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
