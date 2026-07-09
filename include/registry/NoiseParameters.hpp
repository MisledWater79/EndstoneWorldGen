#pragma once

#include <memory>

#include "LoadContext.hpp"
#include "nlohmann/json.hpp"

struct NoiseParameters {
    enum class Type { Simplex, Perlin, Value };

    Type noise_type = Type::Simplex;
    float frequency = 0.01f;
    int octaves = 1;
    float lacunarity = 2.0f;
    float gain = 0.5f;

    static std::unique_ptr<NoiseParameters> build(const nlohmann::json& j, LoadContext& ctx);
};
