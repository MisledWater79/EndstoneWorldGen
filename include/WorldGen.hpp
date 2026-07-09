#pragma once

#include <endstone/endstone.hpp>

#include "registry/WorldGenData.hpp"

class WorldGen : public endstone::Plugin {
public:
    void onEnable() override;

    void onDisable() override;

    void onChunkLoad(endstone::ChunkLoadEvent &event);

private:
    void generateChunk(endstone::Dimension &dimension, int cx, int cz);

    std::unique_ptr<WorldGenData> worldGenData_ = nullptr;
    const DensityFunction* root_df_ = nullptr;
};
