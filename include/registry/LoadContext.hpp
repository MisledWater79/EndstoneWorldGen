#pragma once

#include <filesystem>
#include <stdexcept>
#include <vector>

#include "Identifier.hpp"
#include "fmt/format.h"
#include "fmt/ranges.h"
#include "nlohmann/json.hpp"

struct WorldGenData;

struct LoadError {
    std::string message;
    std::filesystem::path file;
    std::string json_path;
};

struct LoadException : std::runtime_error {
    LoadError error;

    explicit LoadException(LoadError e) : std::runtime_error(e.message), error(std::move(e)) {}
};

struct LoadContext {
    WorldGenData& data;
    std::filesystem::path file;
    std::vector<std::string> json_path;
    std::vector<Identifier> build_stack;
    std::vector<LoadError>& errors;

    const nlohmann::json& require(const nlohmann::json& j, const char* key);

    template <typename T>
    T get(const nlohmann::json& j, const char* key, T fallback);

    template <typename... Args>
    [[noreturn]] void fail(fmt::format_string<Args...> f, Args &&...args);
};

inline const nlohmann::json& LoadContext::require(const nlohmann::json &j, const char *key) {
    if (!j.is_object() || !j.contains(key)) fail("Missing required field \"{}\"", key);

    json_path.emplace_back(key);
    const auto& v = j.at(key);
    json_path.pop_back();
    return v;
}

template<typename T>
T LoadContext::get(const nlohmann::json &j, const char *key, T fallback) {
    if (!j.is_object() || !j.contains(key)) return fallback;
    return j.at(key).get<T>();
}


template <typename... Args>
[[noreturn]] void LoadContext::fail(fmt::format_string<Args...> f, Args &&...args) {
    throw LoadException(LoadError {
        fmt::format(f, std::forward<Args>(args)...),
        file,
        fmt::format("{}", fmt::join(json_path, "."))
    });
}