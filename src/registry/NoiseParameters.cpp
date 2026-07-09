#include "registry/NoiseParameters.hpp"

std::unique_ptr<NoiseParameters> NoiseParameters::build(const nlohmann::json &j, LoadContext &ctx) {
    std::string type = ctx.require(j, "noise_type").get<std::string>();
    float frequency = ctx.get(j, "frequency", 0.1f);
    int octaves = ctx.get(j, "octaves", 1);
    float lacunarity = ctx.get(j, "lacunarity", 2.0f);
    float gain = ctx.get(j, "gain", 0.5f);

    Type noiseType = Type::Simplex;
    if (type == "simplex") noiseType = Type::Simplex;
    else if (type == "perlin") noiseType = Type::Perlin;
    else if (type == "value") noiseType = Type::Value;
    else ctx.fail("Invalid noise type '{}'", type);

    return std::make_unique<NoiseParameters>(noiseType,frequency, octaves, lacunarity, gain);
}
