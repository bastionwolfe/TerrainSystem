#pragma once
#include "Terrain/TerrainMap.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace Bench {
    using Clock = std::chrono::steady_clock;
    constexpr std::uint32_t seed = 20261222u;
    constexpr std::size_t trials = 3;
    struct Sample { double seconds; double checksum; };

    template<class Work>
    Sample measure(Work work) {
        const auto start = Clock::now();
        const double checksum = work();
        const auto end = Clock::now();
        return {std::chrono::duration<double>(end - start).count(), checksum};
    }

    // Each trial callback may construct/reset its fixture outside measure().
    template<class Trial>
    void run(const std::string& name, std::size_t operations, Trial trial) {
        const auto warmup = trial();
        std::array<double, trials> times{};
        for (double& time : times) {
            const auto result = trial();
            if (result.checksum != warmup.checksum) {
                throw std::runtime_error("Non-repeatable checksum: " + name);
            }
            time = result.seconds;
        }
        std::sort(times.begin(), times.end());
        const double median = times[trials / 2];
        if (median <= 0.0 || operations == 0) {
            throw std::runtime_error("Invalid benchmark duration or operation count");
        }
        std::cout << std::left << std::setw(43) << name << std::right
                  << std::fixed << std::setprecision(3)
                  << std::setw(12) << median * 1000.0 << " ms  "
                  << std::setw(12) << median * 1e9 / operations << " ns/op  "
                  << std::setw(12) << std::setprecision(2) << operations / median / 1e6 << " Mops/s"
                  << "  [" << std::setprecision(3) << times.front()*1000.0 << ", " << times.back()*1000.0
                  << "] ms  checksum=" << std::setprecision(3) << warmup.checksum << '\n';
    }

    inline std::vector<Terrain::TileCoord> coordinates(std::int32_t side) {
        std::vector<Terrain::TileCoord> result;
        result.reserve(static_cast<std::size_t>(side) * side);
        for (std::int32_t y = 0; y < side; ++y)
            for (std::int32_t x = 0; x < side; ++x)
                result.push_back({x, y});
        return result;
    }

    inline Terrain::Height baseHeight(Terrain::TileCoord c) {
        return static_cast<Terrain::Height>((c.x * 13 + c.y * 7) % 127 + 1);
    }

    inline void initialize(Terrain::TerrainMap& map,
                           const std::vector<Terrain::TileCoord>& coords) {
        for (const auto c : coords) map.setHeight(c, baseHeight(c));
        map.clearAllDirty();
    }

    inline void banner(const char* title) {
        std::cout << title << "\nSeed: " << seed << "; one warm-up, " << trials
                  << " measured trials; median and [min, max].\n";
#ifndef NDEBUG
        std::cout << "WARNING: NDEBUG is not defined. Use a Release build for comparisons.\n";
#endif
    }
}
