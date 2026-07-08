#include "WorldGen.hpp"

#include "FastNoise/FastNoise.h"
#include <array>

void WorldGen::onEnable() {
    registerEvent(&WorldGen::onChunkLoad, *this);

    for (auto dim : getServer().getLevel()->getDimensions()) {
        getLogger().info("Found Dimension: {}", dim->getName());
    }

    auto fbm = FastNoise::New<FastNoise::FractalFBm>();
    fbm->SetSource(FastNoise::New<FastNoise::OpenSimplex2>());
    fbm->SetOctaveCount(4);
    noise_ = fbm;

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

    getLogger().info("Chunk ({},{}) Generating in Dim ({})", event.getChunk().getX(), event.getChunk().getZ(), event.getDimension().getName());
    generateChunk(event.getDimension(), cx, cz);
}

void WorldGen::generateChunk(endstone::Dimension &dimension, int cx, int cz) {
    std::array<float, 16 * 16> heights;
    noise_->GenUniformGrid2D(heights.data(), cx, cz, 16, 16, 0.005f,
                             static_cast<int>(getServer().getLevel()->getSeed()));

    for (int lz = 0; lz < 16; lz++) {
        for (int lx = 0; lx < 16; lx++) {
            int x = cx + lx, z = cz + lz;
            int surface = 64 + static_cast<int>(heights[lx + lz * 16] * 24);  // base 64, ±24 hills

            dimension.getBlockAt(x, -64, z)->setType("minecraft:bedrock", false);
            for (int y = -63; y < surface - 3; y++)
                dimension.getBlockAt(x, y, z)->setType("minecraft:stone", false);
            for (int y = surface - 3; y < surface; y++)
                dimension.getBlockAt(x, y, z)->setType("minecraft:dirt", false);
            dimension.getBlockAt(x, surface, z)->setType("minecraft:grass_block", false);
        }
    }
}