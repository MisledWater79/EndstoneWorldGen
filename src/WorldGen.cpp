#include "WorldGen.hpp"

#include <array>
#include <cmath>

#include "fmt/color.h"
#include "network/ChunkPacketBuilder.hpp"

void WorldGen::onEnable() {
    registerEvent(&WorldGen::onChunkLoad, *this);
    registerEvent(&WorldGen::onPacketSend, *this);
    registerEvent(&WorldGen::onPlayerQuit, *this);
    getServer().getScheduler().runTaskTimer(*this, [this] { streamFakeChunks(); }, 1, 10);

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
    if (send_fake_chunks_) return;  // terrain is sent client-side in onPacketSend instead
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

void WorldGen::onPacketSend(endstone::PacketSendEvent &event) {
    if (!send_fake_chunks_ || event.getPacketId() != mw::kLevelChunkPacketId) return;
    if (root_df_ == nullptr) return;

    endstone::Player *player = event.getPlayer();
    if (player == nullptr || player->getDimension().getName() != "mw:default") return;

    std::string_view payload = event.getPayload();
    std::size_t pos = 0;
    std::int32_t cx, cz, dim;
    if (!mw::readZigZagVarInt(payload, pos, cx) || !mw::readZigZagVarInt(payload, pos, cz) ||
        !mw::readZigZagVarInt(payload, pos, dim)) {
        return;
    }

    // First intercepted chunk teaches us the dimension's network id for self-initiated sends
    if (!fake_dim_id_) fake_dim_id_ = dim;
    sent_chunks_[player->getName()].insert((static_cast<std::uint64_t>(static_cast<std::uint32_t>(cx)) << 32) |
                                           static_cast<std::uint32_t>(cz));

    std::array<int, 256> heights;
    for (int lz = 0; lz < 16; lz++) {
        for (int lx = 0; lx < 16; lx++) {
            heights[lx + lz * 16] = static_cast<int>(root_df_->sample(cx * 16 + lx, 0, cz * 16 + lz));
        }
    }

    getLogger().info("Replaced chunk ({},{})", cx, cz);

    event.setPayload(mw::buildLevelChunkPayload(payload.substr(0, pos), heights, -64, 384));
}

namespace {
constexpr int kFakeChunkRadius = 32;       // chunks streamed around each player
constexpr int kFakeChunksPerUpdate = 24;  // send budget per timer run, keeps ticks smooth
}  // namespace

void WorldGen::streamFakeChunks() {
    if (!send_fake_chunks_ || !fake_dim_id_ || root_df_ == nullptr) return;

    for (endstone::Player *player : getServer().getOnlinePlayers()) {
        if (player->getDimension().getName() != "mw:default") continue;

        const endstone::Location loc = player->getLocation();
        const int pcx = static_cast<int>(std::floor(loc.getX())) >> 4;
        const int pcz = static_cast<int>(std::floor(loc.getZ())) >> 4;

        auto &sent = sent_chunks_[player->getName()];
        int budget = kFakeChunksPerUpdate;

        auto sendChunk = [&](int cx, int cz) {
            if (budget <= 0) return;
            const std::uint64_t key = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(cx)) << 32) |
                                      static_cast<std::uint32_t>(cz);
            if (!sent.insert(key).second) return;

            std::array<int, 256> heights;
            for (int lz = 0; lz < 16; lz++) {
                for (int lx = 0; lx < 16; lx++) {
                    heights[lx + lz * 16] = static_cast<int>(root_df_->sample(cx * 16 + lx, 0, cz * 16 + lz));
                }
            }
            player->sendPacket(mw::kLevelChunkPacketId,
                               mw::buildLevelChunkPayload(cx, cz, *fake_dim_id_, heights, -64, 384));
            budget--;
        };

        // Nearest rings first so terrain fills in around the player
        for (int r = 0; r <= kFakeChunkRadius && budget > 0; r++) {
            if (r == 0) {
                sendChunk(pcx, pcz);
                continue;
            }
            for (int d = -r; d <= r; d++) {
                sendChunk(pcx + d, pcz - r);
                sendChunk(pcx + d, pcz + r);
            }
            for (int d = -r + 1; d <= r - 1; d++) {
                sendChunk(pcx - r, pcz + d);
                sendChunk(pcx + r, pcz + d);
            }
        }
    }
}

void WorldGen::onPlayerQuit(endstone::PlayerQuitEvent &event) {
    sent_chunks_.erase(event.getPlayer().getName());
}