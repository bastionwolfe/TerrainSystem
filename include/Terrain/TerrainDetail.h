#pragma once
#include "TerrainTypes.h"
#include <array>
#include <type_traits>


namespace Terrain {
	struct TerrainDetail {
		std::array<Height, SUBTILE_COUNT> heightOffsets = {};
		std::array<Deformation, SUBTILE_COUNT> accumulatedDeformation = {};
	};
	static_assert(sizeof(TerrainDetail) == 24, "TerrainDetail memory layout changed.");
	static_assert(std::is_trivially_copyable_v<TerrainDetail>, "TerrainDetail must remain trivally copyable.");
}
