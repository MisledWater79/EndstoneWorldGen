#include "registry/WorldGenData.hpp"

#include <fstream>

namespace {

    // TEMP
    template <typename T>
    std::unique_ptr<T> stubBuilder(const nlohmann::json&, LoadContext&) {
        return nullptr;
    }


    template <typename T>
    void scanFolder(Registry<T>& registry, const std::filesystem::path& dir, std::vector<LoadError>& errors) {
        if (!std::filesystem::exists(dir)) return;
        for (const auto& file : std::filesystem::recursive_directory_iterator(dir)) {
            if (!file.is_regular_file() || file.path().extension() != ".json") continue;
            if (file.path().filename().string().starts_with("_")) continue;

            auto rel = std::filesystem::relative(file.path(), dir).replace_extension().generic_string();
            auto id = Identifier::parse("mw:" + rel);

            if (!id) {
                errors.push_back({fmt::format("Path '{}' is not a valid identifier", rel), file.path(), ""});
                continue;
            }

            std::ifstream in(file.path());
            try {
                registry.addRaw(*id, nlohmann::json::parse(in, nullptr, true, true), file.path());
            } catch (const nlohmann::json::parse_error& ex) {
                errors.push_back({ex.what(), file.path(), ""});
            } catch (const LoadException& ex) {
                errors.push_back(ex.error);
            }


        }
    }

}

LoadResult WorldGenData::load(const std::filesystem::path &root, int64_t world_seed) {
    LoadResult result;
    WorldGenData data {
        Registry<DensityFunction>{DensityFunction::build},
        Registry<NoiseParameters>{NoiseParameters::build},
        Registry<SurfaceRule>{stubBuilder<SurfaceRule>},
        world_seed
    };

    scanFolder(data.density_functions, root / "worldgen" / "density_function", result.errors);
    scanFolder(data.noises, root / "worldgen" / "noise", result.errors);
    scanFolder(data.surface_rules, root / "worldgen" / "surface_rule", result.errors);

    LoadContext ctx{data, {}, {}, {}, result.errors};
    data.density_functions.buildAll(ctx);
    data.noises.buildAll(ctx);
    data.surface_rules.buildAll(ctx);

    if (result.errors.empty()) result.data.emplace(std::move(data));
    return result;
}

