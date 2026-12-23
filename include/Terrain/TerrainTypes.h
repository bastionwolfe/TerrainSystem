#pragma once
#include <cstdint>


namespace Terrain {
	constexpr int SUBTILE_COUNT = 4;
	using Height = std::int16_t;
	using Deformation = std::int32_t;
	constexpr Deformation DEFORMATION_PER_HEIGHT = 1000;

	enum class BiomeType : std::uint8_t {
		Grassland,
		Forest,
		Ocean,
		BambooForest,
		Count
	};

	enum class MaterialType : std::uint8_t {
		Grass,
		Dirt,
		Sand,
		Mud,
		Stone,
		Gravel,
		Water,
		Count
	};

	enum class SubTileIndex : std::uint8_t {
		NorthWest = 0,
		NorthEast = 1,
		SouthWest = 2,
		SouthEast = 3
	};
}
