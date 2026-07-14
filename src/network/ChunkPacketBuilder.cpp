#include "network/ChunkPacketBuilder.hpp"

#include <algorithm>
#include <string>
#include <unordered_map>
#include <vector>

namespace mw {
namespace {

// BDS block network hashes are FNV-1a over the little-endian NBT of
// {name, states} (verified against the reference implementation for 26.x).
constexpr bool kUseFnv1a = true;

std::uint32_t fnv32(const std::string& data) {
    std::uint32_t h = 0x811C9DC5u;
    for (unsigned char b : data) {
        if constexpr (kUseFnv1a) {
            h ^= b;
            h *= 0x01000193u;
        } else {
            h *= 0x01000193u;
            h ^= b;
        }
    }
    return h;
}

void nbtString(std::string& out, std::string_view s) {
    out.push_back(static_cast<char>(s.size() & 0xFF));
    out.push_back(static_cast<char>((s.size() >> 8) & 0xFF));
    out.append(s);
}

void nbtInt32(std::string& out, std::int32_t v) {
    out.push_back(static_cast<char>(v & 0xFF));
    out.push_back(static_cast<char>((v >> 8) & 0xFF));
    out.push_back(static_cast<char>((v >> 16) & 0xFF));
    out.push_back(static_cast<char>((v >> 24) & 0xFF));
}

// Little-endian NBT of {"name": <block_name>, "states": {...}} with an unnamed
// root. State keys are sorted, matching BDS's CompoundTag ordering.
std::string blockStateNbt(std::string_view block_name,
                          std::initializer_list<std::pair<std::string_view, int>> int_states) {
    std::vector<std::pair<std::string_view, int>> states(int_states);
    std::sort(states.begin(), states.end());

    std::string nbt;
    nbt.push_back(0x0A);            // TAG_Compound (root)
    nbtString(nbt, "");             // root name
    nbt.push_back(0x08);            // TAG_String
    nbtString(nbt, "name");
    nbtString(nbt, block_name);
    nbt.push_back(0x0A);            // TAG_Compound
    nbtString(nbt, "states");
    for (const auto& [key, value] : states) {
        nbt.push_back(0x03);        // TAG_Int
        nbtString(nbt, key);
        nbtInt32(nbt, value);
    }
    nbt.push_back(0x00);            // TAG_End (states)
    nbt.push_back(0x00);            // TAG_End (root)
    return nbt;
}

struct Writer {
    std::string out;

    void byte(std::uint8_t b) { out.push_back(static_cast<char>(b)); }

    void varUInt(std::uint32_t v) {
        while (v >= 0x80) {
            byte(static_cast<std::uint8_t>(v) | 0x80);
            v >>= 7;
        }
        byte(static_cast<std::uint8_t>(v));
    }

    void zigZag(std::int32_t v) { varUInt((static_cast<std::uint32_t>(v) << 1) ^ static_cast<std::uint32_t>(v >> 31)); }

    void u32le(std::uint32_t v) {
        byte(v & 0xFF);
        byte((v >> 8) & 0xFF);
        byte((v >> 16) & 0xFF);
        byte((v >> 24) & 0xFF);
    }

    void raw(std::string_view s) { out.append(s); }
};

// Paletted storage in network format. indices index into palette; entry order
// is Bedrock's XZY: i = (x << 8) | (z << 4) | y.
void writePalettedStorage(Writer& w, const std::vector<std::int32_t>& palette,
                          const std::vector<std::uint16_t>& indices) {
    if (palette.size() == 1) {
        w.byte(0x01);  // bits=0, network flag
        w.zigZag(palette[0]);
        return;
    }

    int bits = 16;
    for (int candidate : {1, 2, 3, 4, 5, 6, 8, 16}) {
        if ((std::size_t{1} << candidate) >= palette.size()) {
            bits = candidate;
            break;
        }
    }

    w.byte(static_cast<std::uint8_t>((bits << 1) | 1));
    const int blocks_per_word = 32 / bits;
    const int word_count = (4096 + blocks_per_word - 1) / blocks_per_word;
    for (int wi = 0; wi < word_count; wi++) {
        std::uint32_t word = 0;
        for (int j = 0; j < blocks_per_word; j++) {
            const int i = wi * blocks_per_word + j;
            if (i >= 4096) break;
            word |= static_cast<std::uint32_t>(indices[i]) << (j * bits);
        }
        w.u32le(word);
    }
    w.zigZag(static_cast<std::int32_t>(palette.size()));
    for (std::int32_t id : palette) w.zigZag(id);
}

}  // namespace

std::uint32_t hashedBlockNetworkId(std::string_view block_name,
                                   std::initializer_list<std::pair<std::string_view, int>> int_states) {
    static std::unordered_map<std::string, std::uint32_t> cache;
    std::string key(block_name);
    for (const auto& [k, v] : int_states) { key += '|'; key += k; key += '='; key += std::to_string(v); }
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    std::uint32_t id = fnv32(blockStateNbt(block_name, int_states));
    cache.emplace(std::move(key), id);
    return id;
}

bool readZigZagVarInt(std::string_view data, std::size_t& pos, std::int32_t& out) {
    std::uint32_t raw = 0;
    for (int shift = 0; shift < 35; shift += 7) {
        if (pos >= data.size()) return false;
        const auto b = static_cast<std::uint8_t>(data[pos++]);
        raw |= static_cast<std::uint32_t>(b & 0x7F) << shift;
        if ((b & 0x80) == 0) {
            out = static_cast<std::int32_t>((raw >> 1) ^ (~(raw & 1) + 1));
            return true;
        }
    }
    return false;
}

std::string buildLevelChunkPayload(std::string_view header_varints, const std::array<int, 256>& heights, int min_y,
                                   int world_height) {
    const std::int32_t air = static_cast<std::int32_t>(hashedBlockNetworkId("minecraft:air"));
    const std::int32_t bedrock = static_cast<std::int32_t>(hashedBlockNetworkId("minecraft:bedrock"));
    const std::int32_t stone = static_cast<std::int32_t>(hashedBlockNetworkId("minecraft:stone"));
    const std::int32_t dirt = static_cast<std::int32_t>(hashedBlockNetworkId("minecraft:dirt"));
    const std::int32_t grass = static_cast<std::int32_t>(hashedBlockNetworkId("minecraft:grass_block"));
    const std::int32_t water = static_cast<std::int32_t>(hashedBlockNetworkId("minecraft:water", {{"liquid_depth", 0}}));
    const std::int32_t gravel = static_cast<std::int32_t>(hashedBlockNetworkId("minecraft:gravel"));
    const std::int32_t sand = static_cast<std::int32_t>(hashedBlockNetworkId("minecraft:sand"));

    constexpr int kSeaLevel = 62;
    const int max_surface = *std::max_element(heights.begin(), heights.end());
    const int min_sub = min_y >> 4;
    // Sub-chunks must reach sea level even when the terrain doesn't, or ocean
    // water above the floor gets cut off at a sub-chunk boundary
    const int max_sub = std::clamp(std::max(max_surface, kSeaLevel), min_y, min_y + world_height - 1) >> 4;
    const int biome_sections = world_height / 16;

    Writer chunk;
    for (int sub = min_sub; sub <= max_sub; sub++) {
        chunk.byte(9);                               // sub-chunk version
        chunk.byte(1);                               // block storage count
        chunk.byte(static_cast<std::uint8_t>(sub));  // absolute sub-chunk index (int8)

        std::vector<std::int32_t> palette;
        std::vector<std::uint16_t> indices(4096);
        auto paletteIndex = [&palette](std::int32_t id) -> std::uint16_t {
            for (std::size_t i = 0; i < palette.size(); i++) {
                if (palette[i] == id) return static_cast<std::uint16_t>(i);
            }
            palette.push_back(id);
            return static_cast<std::uint16_t>(palette.size() - 1);
        };

        const int base_y = sub * 16;
        for (int lx = 0; lx < 16; lx++) {
            for (int lz = 0; lz < 16; lz++) {
                const int h = heights[lx + lz * 16];
                for (int ly = 0; ly < 16; ly++) {
                    const int y = base_y + ly;
                    std::int32_t id = air;
                    if (y == min_y) id = bedrock;
                    else if (y < h - 3) id = stone;
                    else if (y < h) id = dirt;
                    else if (y == h) id = y >= kSeaLevel ? (y < kSeaLevel + 3 ? sand : grass) : gravel;
                    else if (y <= kSeaLevel) id = water;
                    indices[(lx << 8) | (lz << 4) | ly] = paletteIndex(id);
                }
            }
        }
        writePalettedStorage(chunk, palette, indices);
    }

    // Biomes: one paletted section per 16 blocks of world height; first is
    // single-value plains (1), the rest are "copy previous" (header 0xFF)
    chunk.byte(0x01);
    chunk.zigZag(1);
    for (int i = 1; i < biome_sections; i++) chunk.byte(0xFF);

    chunk.byte(0);  // border blocks

    Writer packet;
    packet.raw(header_varints);                                        // x, z, dimension (copied)
    packet.varUInt(static_cast<std::uint32_t>(max_sub - min_sub + 1)); // sub-chunk count -> legacy full chunk
    packet.byte(0);                                                    // cache disabled
    packet.varUInt(static_cast<std::uint32_t>(chunk.out.size()));
    packet.raw(chunk.out);
    return packet.out;
}

std::string buildLevelChunkPayload(int cx, int cz, std::int32_t dimension, const std::array<int, 256>& heights,
                                   int min_y, int world_height) {
    Writer header;
    header.zigZag(cx);
    header.zigZag(cz);
    header.zigZag(dimension);
    return buildLevelChunkPayload(header.out, heights, min_y, world_height);
}

}  // namespace mw
