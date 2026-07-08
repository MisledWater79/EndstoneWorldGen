#pragma once

#include <endstone/endstone.hpp>

class WorldGen : public endstone::Plugin {
public:
    void onEnable() override;

    void onDisable() override;

    void onChunkLoad(endstone::ChunkLoadEvent &event);
};
