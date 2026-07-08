#pragma once

#include <endstone/endstone.hpp>

#include "FastNoise/FastNoise.h"

class WorldGen : public endstone::Plugin {
public:
    void onEnable() override;

    void onDisable() override;

    void onChunkLoad(endstone::ChunkLoadEvent &event);

private:
    void generateChunk(endstone::Dimension &dimension, int cx, int cz);

    FastNoise::SmartNode<FastNoise::Generator> noise_;
};
