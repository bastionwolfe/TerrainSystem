#include "Terrain/TerrainMap.h"
#include "Spatial/TerrainSpatial.h"
#include "Spatial/Transform.h"
#include <exception>
#include <iomanip>
#include <iostream>
#include <stdexcept>

int main() try {
    using namespace Terrain;
    TerrainMap map(8, 5);
    for (std::int32_t y = 0; y < map.getHeight(); ++y)
        for (std::int32_t x = 0; x < map.getWidth(); ++x)
            map.setHeight({x,y}, static_cast<Height>(x + 2*y));
    map.clearAllDirty();
    const TileCoord plot{3,2};
    const SubTileCoord corner{plot, SubTileIndex::NorthWest};
    map.setMaterial(plot, MaterialType::Mud);
    map.applyDeformation(corner, -2500);
    std::cout << "TerrainSystem: 8 x 5 terrain, parent heights (north at top)\n";
    for (std::int32_t y = map.getHeight()-1; y >= 0; --y) {
        for (std::int32_t x = 0; x < map.getWidth(); ++x) {
            const auto& tile = map.getTile({x,y});
            std::cout << std::setw(3) << tile.height << (tile.isDirty ? '*' : ' ');
        }
        std::cout << '\n';
    }
    std::cout << "* = dirty; NW height after -2500 deformation: " << map.getSubTileHeight(corner) << '\n';
    Spatial::TerrainSpatial spatial(map, 1.0f, 0.1f);
    Spatial::Transform walker;
    std::cout << "Continuous walk across the edited tile (x, raw z, interpolated z)\n" << std::fixed << std::setprecision(3);
    for (int step = 0; step <= 16; ++step) {
        walker.position = {2.5f + step * 0.125f, 2.75f, 0.0f};
        const float raw = spatial.sampleRawHeight(walker.position);
        spatial.groundTransform(walker);
        std::cout << walker.position.x << "  " << raw << "  " << walker.position.z << '\n';
    }
    map.applyDeformation(corner, 2500);
    if (map.getTile(plot).hasDetail || map.getSubTileHeight(corner) != 7)
        throw std::runtime_error("Reversal did not reclaim detail");
    std::cout << "Reversed deformation: sparse detail reclaimed.\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n'; return 1;
}
