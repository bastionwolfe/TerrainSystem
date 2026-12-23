#include "Terrain/TerrainMap.h"
#include "Spatial/TerrainSpatial.h"
#include <array>
#include <cstdint>
#include <exception>
#include <iostream>
#include <stdexcept>


int main() try {
    using namespace Terrain;
    constexpr std::int32_t side = 4096;
    constexpr std::size_t total = static_cast<std::size_t>(side)*side;
    constexpr std::size_t edits = 262144;
    constexpr auto nw = SubTileIndex::NorthWest;
    TerrainMap map(side, side);
    Spatial::TerrainSpatial spatial(map);
    auto coord = [](std::size_t i) {
        const auto index = (i * std::uint64_t{1048573}) % total;
        return TileCoord{static_cast<std::int32_t>(index % side), static_cast<std::int32_t>(index / side)};
    };
    for (std::size_t i=0; i<edits; ++i) {
        const auto c = coord(i);
        map.setHeight(c, 12);
        map.applyDeformation({c,nw}, 1750);
    }
    std::size_t count=0, dirty=0;
    for (std::int32_t y=0; y<side; ++y)
        for (std::int32_t x=0; x<side; ++x) {
            const auto& t=map.getTile({x,y});
            count += t.hasDetail;
            dirty += t.isDirty;
        }
    if (count != edits || dirty < edits) throw std::runtime_error("Stress detail/dirty counts");
    for (std::size_t i=0; i<edits; ++i) {
        const auto c=coord(i);
        if (map.getSubTileHeight({c,nw}) != 13 || map.getSubTileHeight({c,SubTileIndex::SouthEast}) != 12 ||
            spatial.sampleRawHeight(spatial.subTileCenter({c,nw})) != 13.0f)
            throw std::runtime_error("Stress sampled height mismatch");
        map.applyDeformation({c,nw}, -1750);
        if (map.getTile(c).hasDetail || map.getSubTileHeight({c,nw}) != 12)
            throw std::runtime_error("Stress detail reclamation failed");
    }
    map.clearAllDirty();
    std::size_t changed=0;
    for (std::int32_t y=0; y<side; ++y)
        for (std::int32_t x=0; x<side; ++x) {
            const auto& t=map.getTile({x,y});
            if (t.hasDetail || t.isDirty || (t.height != 0 && t.height != 12))
                throw std::runtime_error("Stress final invariant failed");
            changed += t.height == 12;
        }
    if (changed != edits) throw std::runtime_error("Stress final tile count");
    std::cout << total << " tiles, " << edits << " distinct detail create/reverse cycles; " << dirty << " dirty tiles before clearing; PASS\n";
    return 0;
} catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
