#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "fmt/format.h"

struct Identifier {
    std::string ns;
    std::string path;

    static std::optional<Identifier> parse(std::string_view s);

    std::string str() const { return ns + ":" + path; }
    bool operator==(const Identifier &) const = default;
};

template <>
struct std::hash<Identifier> {
    std::size_t operator()(const Identifier &id) const noexcept {
        std::size_t h = std::hash<std::string>{}(id.ns);
        return h ^ (std::hash<std::string>{}(id.path) + 0x9e3779b9 + (h << 6) + (h >> 2));
    }
};

template <>
struct fmt::formatter<Identifier> : fmt::formatter<std::string> {
    auto format(const Identifier& id, fmt::format_context& ctx) const {
        return fmt::formatter<std::string>::format(id.str(), ctx);
    }
};