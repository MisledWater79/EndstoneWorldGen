#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <unordered_map>

#include "Identifier.hpp"
#include "LoadContext.hpp"
#include "fmt/format.h"
#include "nlohmann/json.hpp"

template <typename T>
class Registry {
public:
    using Builder = std::function<std::unique_ptr<T>(const nlohmann::json&, LoadContext&)>;
    explicit Registry(Builder builder) : builder_(std::move(builder)) {}

    void addRaw(Identifier id, nlohmann::json raw, std::filesystem::path source);
    const T& getOrBuild(const Identifier& id, LoadContext& ctx);
    void buildAll(LoadContext& ctx);

    const T* find(const Identifier& id);

private:
    enum class State { Raw, Building, Built };
    struct Entry {
        nlohmann::json raw;
        std::filesystem::path source;
        State state = State::Raw;
        std::unique_ptr<T> value;
    };

    std::unordered_map<Identifier, Entry> entries_;
    Builder builder_;
};

template<typename T>
void Registry<T>::addRaw(Identifier id, nlohmann::json raw, std::filesystem::path source) {
    auto [it, inserted] = entries_.try_emplace(id, Entry{std::move(raw), std::move(source)});

    if (!inserted) {
        throw LoadException(LoadError{
        fmt::format("duplicate id '{}' (already loaded from {})", id.str(), it->second.source.string()),
            source,
            ""
        });
    }
}

template<typename T>
const T &Registry<T>::getOrBuild(const Identifier &id, LoadContext &ctx) {
    auto it = entries_.find(id);

    if (it == entries_.end()) {
        ctx.fail("Unknown id '{}'", id.str());
    }

    Entry& e = it->second;
    if (e.state == State::Built) return *e.value;
    if (e.state == State::Building) {
        ctx.fail("Reference cycle: {} -> {}", fmt::join(ctx.build_stack, " -> "), id.str());
    }

    e.state = State::Building;
    ctx.build_stack.push_back(id);

    std::filesystem::path prev_file = std::exchange(ctx.file, e.source);
    std::vector<std::string> prev_path = std::exchange(ctx.json_path, {});

    e.value = builder_(e.raw, ctx);

    ctx.file = std::move(prev_file);
    ctx.json_path = std::move(prev_path);
    ctx.build_stack.pop_back();
    e.state = State::Built;
    return *e.value;
}

template<typename T>
void Registry<T>::buildAll(LoadContext &ctx) {
    for (auto& [id, entry] : entries_) {
        if (entry.state != State::Raw) continue;

        try {
            getOrBuild(id, ctx);
        } catch (const LoadException& ex) {
            ctx.errors.push_back(ex.error);
            ctx.build_stack.clear();
        } catch (const nlohmann::json::exception& ex) {
            ctx.errors.push_back({ex.what(), entry.source, ""});
            ctx.build_stack.clear();
        }
    }
}

template<typename T>
const T *Registry<T>::find(const Identifier &id) {
    auto it = entries_.find(id);
    return (it != entries_.end() && it->second.state == State::Built) ? it->second.value.get() : nullptr;
}

