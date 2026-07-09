#pragma once

#include "DensityFunction.hpp"
#include "NoiseParameters.hpp"
#include "Registry.hpp"

struct SurfaceRule { virtual ~SurfaceRule() = default; virtual float sample(int x, int y, int z) const = 0; };

struct LoadResult;

struct WorldGenData {
    Registry<DensityFunction> density_functions;
    Registry<NoiseParameters> noises;
    Registry<SurfaceRule> surface_rules;
    int64_t seed;

    static LoadResult load(const std::filesystem::path& root, int64_t world_seed);
};

struct LoadResult {
    std::optional<WorldGenData> data;
    std::vector<LoadError> errors;
};
