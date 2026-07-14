#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace mw {

inline constexpr int kLevelChunkPacketId = 58;

// Hashed block network id as used on the wire by BDS: FNV-1a 32-bit over the
// little-endian NBT compound {name, states}. States must be the block's FULL
// canonical state set (a partial/empty set hashes to a nonexistent block).
// int_states covers integer states like water's liquid_depth; add string/byte
// state support when a block needs it.
std::uint32_t hashedBlockNetworkId(std::string_view block_name,
                                   std::initializer_list<std::pair<std::string_view, int>> int_states = {});

// Reads one zigzag varint32 starting at pos; advances pos. Returns false on
// truncated/overlong input.
bool readZigZagVarInt(std::string_view data, std::size_t& pos, std::int32_t& out);

// Builds a full LevelChunkPacket payload (everything after the packet header).
// header_varints: the raw x/z/dimension varint bytes copied verbatim from the
// original packet. heights: surface height per column, indexed [lx + lz * 16].
// min_y/world_height describe the dimension's vertical range (-64/384 = overworld).
std::string buildLevelChunkPayload(std::string_view header_varints, const std::array<int, 256>& heights, int min_y,
                                   int world_height);

// Same, but serializes the x/z/dimension header itself — for self-initiated
// sends where no original packet exists to copy the header from.
std::string buildLevelChunkPayload(int cx, int cz, std::int32_t dimension, const std::array<int, 256>& heights,
                                   int min_y, int world_height);

}  // namespace mw
