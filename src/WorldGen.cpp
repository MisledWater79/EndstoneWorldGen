#include "WorldGen.hpp"

void WorldGen::onEnable() {
    registerEvent(&WorldGen::onChunkLoad, *this);

    for (auto dim : getServer().getLevel()->getDimensions()) {
        getLogger().info("Found Dimension: {}", dim->getName());
    }

    getLogger().info("WorldGen enabled!");
}

void WorldGen::onDisable() {
    getLogger().info("WorldGen disabled!");
}

void WorldGen::onChunkLoad(endstone::ChunkLoadEvent &event) {
    getLogger().info("Chunk ({},{}) Loaded in Dim ({})", event.getChunk().getX(), event.getChunk().getZ(), event.getDimension().getName());
}

