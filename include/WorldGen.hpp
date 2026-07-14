#pragma once

#include <endstone/endstone.hpp>

#include "registry/WorldGenData.hpp"

class WorldGen : public endstone::Plugin {
public:
    void onEnable() override;

    void onDisable() override;

    void onChunkLoad(endstone::ChunkLoadEvent &event);

    void onPacketSend(endstone::PacketSendEvent &event);

    void onPlayerQuit(endstone::PlayerQuitEvent &event);

private:
    void generateChunk(endstone::Dimension &dimension, int cx, int cz);

    // Sends not-yet-sent fake chunks around each player; runs on a scheduler timer
    void streamFakeChunks();

    std::unique_ptr<WorldGenData> worldGenData_ = nullptr;
    const DensityFunction* root_df_ = nullptr;
    bool send_fake_chunks_ = true;  // client-side terrain via LevelChunk packets instead of real blocks

    std::optional<std::int32_t> fake_dim_id_;  // network dimension id, captured from intercepted packets
    std::unordered_map<std::string, std::unordered_set<std::uint64_t>> sent_chunks_;  // player name -> chunk keys
};
