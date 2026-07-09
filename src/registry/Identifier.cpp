#include "registry/Identifier.hpp"

std::optional<Identifier> Identifier::parse(std::string_view s) {
    auto colon = s.find(":");
    if (colon == 0 || colon == std::string_view::npos || colon == s.size() - 1) return std::nullopt;

    auto valid = [](char c, bool allow_slash) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-' || (allow_slash && c == '/');
    };

    std::string_view ns = s.substr(0, colon), path = s.substr(colon + 1);
    for (char c : ns) if (!valid(c, false)) return  std::nullopt;
    for (char c : path) if (!valid(c, true)) return  std::nullopt;

    return Identifier{std::string(ns), std::string(path)};
}
