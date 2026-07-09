#include "WorldGen.hpp"

#include "fmt/color.h"

void WorldGen::onEnable() {
    registerEvent(&WorldGen::onChunkLoad, *this);

    for (auto dim : getServer().getLevel()->getDimensions()) {
        getLogger().info("Found Dimension: {}", dim->getName());
    }

    auto result = WorldGenData::load(getDataFolder(), getServer().getLevel()->getSeed());
    for (const auto& err : result.errors) {
        getLogger().error("[{} @ {}] {}", err.file.filename().string(), err.json_path, err.message);
    }

    if (result.data) {
        worldGenData_ = std::make_unique<WorldGenData>(std::move(*result.data));

        root_df_ = worldGenData_->density_functions.find(Identifier{"mw", "overworld/base"});
        if (!root_df_) getLogger().error("Root density function mw:overworld/base not found");

        getLogger().info("WorldGen data loaded");
    }

    getLogger().info("WorldGen enabled!");
}

void WorldGen::onDisable() {
    getLogger().info("WorldGen disabled!");
}

void WorldGen::onChunkLoad(endstone::ChunkLoadEvent &event) {
    if (event.getDimension().getName() != "mw:default") return;

    const endstone::Chunk& chunk = event.getChunk();
    int cx = chunk.getX() * 16;
    int cz = chunk.getZ() * 16;

    // for (int x = cx; x < (cx + 16); x++) {
    //     for (int z = cz; z < (cz + 16); z++) {
    //         if (chunk.getDimension().getHighestBlockYAt(x,z) != -65) return;
    //      }
    // }

    generateChunk(event.getDimension(), cx, cz);
}

void WorldGen::generateChunk(endstone::Dimension &dimension, int cx, int cz) {
    if (!root_df_) return;

    for (int lz = 0; lz < 16; lz++) {
        for (int lx = 0; lx < 16; lx++) {
            int x = cx + lx, z = cz + lz;

            for (int y = 0; y < 32; y++)
                dimension.getBlockAt(x, y, z)->setType("minecraft:air", false);

            int surface = static_cast<int>(root_df_->sample(x, 0, z));

            dimension.getBlockAt(x, 0, z)->setType("minecraft:bedrock", false);
            for (int y = 1; y < surface - 3; y++)
                dimension.getBlockAt(x, y, z)->setType("minecraft:stone", false);
            for (int y = surface - 3; y < surface; y++)
                dimension.getBlockAt(x, y, z)->setType("minecraft:dirt", false);
            dimension.getBlockAt(x, surface, z)->setType("minecraft:grass_block", false);
        }
    }

    getLogger().info("Chunk ({},{}) Generating in Dim ({})", cx, cz, dimension);
}