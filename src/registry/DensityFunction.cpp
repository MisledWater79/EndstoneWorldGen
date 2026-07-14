#include "registry/DensityFunction.hpp"

#include <algorithm>
#include <cmath>

#include "FastNoise/FastNoise.h"
#include "registry/WorldGenData.hpp"

namespace {
    class Constant : public DensityFunction {
    public:
        explicit Constant(float v) : value_(v) {}

        float sample(int, int, int) const override {
            return value_;
        }

    private:
        float value_;
    };

    class Absolute : public DensityFunction {
    public:
        Absolute(DensityFunctionChild df) : df_(std::move(df)) {}

        float sample(int x, int y, int z) const override {
            return std::abs(df_.sample(x, y, z));
        }

    private:
        DensityFunctionChild df_;
    };

    class Clamp : public DensityFunction {
    public:
        Clamp(DensityFunctionChild df, float minimum, float maximum) : df_(std::move(df)), min_(minimum), max_(maximum) {}

        float sample(int x, int y, int z) const override {
            return std::clamp(df_.sample(x, y, z), min_, max_);
        }

    private:
        DensityFunctionChild df_;
        float min_, max_;
    };

    class BinaryOp : public DensityFunction {
    public:
        enum class OP { ADD, SUB, MUL, MIN, MAX };

        BinaryOp(OP op, DensityFunctionChild a, DensityFunctionChild b) : op_(op), a_(std::move(a)), b_(std::move(b)) {}

        float sample(int x, int y, int z) const override {
            float a = a_.sample(x, y, z);
            float b = b_.sample(x, y, z);

            switch (op_) {
                case OP::ADD: return a + b;
                case OP::SUB: return a - b;
                case OP::MUL: return a * b;
                case OP::MIN: return std::min(a, b);
                case OP::MAX: return std::max(a, b);
            }

            return 0.0f;
        }

    private:
        OP op_;
        DensityFunctionChild a_, b_;
    };

    const std::unordered_map<std::string, BinaryOp::OP> binaryOps = {
        {"add", BinaryOp::OP::ADD}, {"sub", BinaryOp::OP::SUB}, {"mul", BinaryOp::OP::MUL},
        {"min", BinaryOp::OP::MIN}, {"max", BinaryOp::OP::MAX}
    };

    class Noise : public DensityFunction {
    public:
        Noise(FastNoise::SmartNode<> generator, int seed, float xz_scale, float y_scale, float base_frequency) :
            generator_(std::move(generator)), seed_(seed), xz_scale_(xz_scale), y_scale_(y_scale), frequency_(base_frequency) {}

        float sample(int x, int y, int z) const override {
            return generator_->GenSingle3D(x * frequency_ * xz_scale_,
                y * frequency_ * y_scale_,
                z * frequency_ * xz_scale_, seed_);
        }

    private:
        FastNoise::SmartNode<> generator_;
        int seed_;
        float xz_scale_, y_scale_, frequency_;
    };

    class Spline : public DensityFunction {
    public:
        Spline(DensityFunctionChild df, std::vector<float> locations, std::vector<DensityFunctionChild> values) : df_(std::move(df)), locations_(std::move(locations)), values_(std::move(values)) {}

        float sample(int x, int y, int z) const override {
            float coord = df_.sample(x, y, z);
            if (coord <= locations_.front()) return values_.front().sample(x, y, z);
            if (coord >= locations_.back())  return values_.back().sample(x, y, z);

            auto it = std::lower_bound(locations_.begin(), locations_.end(), coord);
            size_t high = std::distance(locations_.begin(), it);
            size_t low = high - 1;

            double t = (coord - locations_[low]) / (locations_[high] - locations_[low]);
            return values_[low].sample(x, y, z) + t * (values_[high].sample(x, y, z) - values_[low].sample(x, y, z));
        }

    private:
        DensityFunctionChild df_;
        std::vector<float> locations_;
        std::vector<DensityFunctionChild> values_;
    };
}

DensityFunctionChild DensityFunctionChild::resolve(const nlohmann::json& j, LoadContext &ctx) {
    DensityFunctionChild c;

    if (j.is_number()) {
        c.owned_ = std::make_unique<Constant>(j.get<float>());
        c.fn_ = c.owned_.get();
    } else if (j.is_string()) {
        auto id = Identifier::parse(j.get<std::string>());
        if (!id) ctx.fail("'{}' is not a valid identifier", j.get<std::string>());

        c.fn_ = &ctx.data.density_functions.getOrBuild(*id, ctx);
    } else if (j.is_object()) {
        c.owned_ = DensityFunction::build(j, ctx);
        c.fn_ = c.owned_.get();
    } else {
        ctx.fail("Expected a number, string id, or an object");
    }

    return c;
}

std::unique_ptr<DensityFunction> DensityFunction::build(const nlohmann::json &j, LoadContext &ctx) {
    std::string type = ctx.require(j, "type").get<std::string>();

    if (type == "constant")
        return std::make_unique<Constant>(ctx.require(j, "value").get<float>());

    if (type == "abs")
        return std::make_unique<Absolute>(DensityFunctionChild::resolve(ctx.require(j, "argument"), ctx));

    if (type == "clamp") {
        float min = ctx.require(j, "min").get<float>();
        float max = ctx.require(j, "max").get<float>();

        if (min > max) ctx.fail("Invalid clamp values, min: {} max: {}", min, max);

        return std::make_unique<Clamp>(DensityFunctionChild::resolve(ctx.require(j, "input"), ctx), min, max);
    }

    if (auto it = binaryOps.find(type); it != binaryOps.end())
        return std::make_unique<BinaryOp>(it->second,
            DensityFunctionChild::resolve(ctx.require(j, "argument1"), ctx),
            DensityFunctionChild::resolve(ctx.require(j, "argument2"), ctx));

    if (type == "noise") {
        auto id_str = ctx.require(j, "noise").get<std::string>();
        auto id = Identifier::parse(id_str);
        if (!id) ctx.fail("'{}' is not a valid identifier", id_str);

        const NoiseParameters& p = ctx.data.noises.getOrBuild(*id, ctx);

        FastNoise::SmartNode<> source;
        switch (p.noise_type) {
            case NoiseParameters::Type::Simplex:
                source = FastNoise::New<FastNoise::OpenSimplex2>();
                break;
            case NoiseParameters::Type::Perlin:
                source = FastNoise::New<FastNoise::Perlin>();
                break;
            case NoiseParameters::Type::Value:
                source = FastNoise::New<FastNoise::Value>();
                break;
        }

        FastNoise::SmartNode<> generator = source;
        if (p.octaves > 1) {
            auto fbm = FastNoise::New<FastNoise::FractalFBm>();
            fbm->SetSource(source);
            fbm->SetOctaveCount(p.octaves);
            fbm->SetLacunarity(p.lacunarity);
            fbm->SetGain(p.gain);
            generator = fbm;
        }

        int seed = static_cast<int>(ctx.data.seed ^ std::hash<Identifier>{}(*id));
        return std::make_unique<Noise>(std::move(generator), seed, ctx.get(j, "xz_scale", 1.0f), ctx.get(j, "y_scale", 0.0f), p.frequency);
    }

    if (type == "spline") {
        std::vector<nlohmann::json> points = ctx.require(j, "points").get<std::vector<nlohmann::json>>();

        std::vector<float> locations;
        std::vector<DensityFunctionChild> values;

        for (const auto& point : points) {
            float loc = ctx.require(point, "location").get<float>();

            locations.push_back(loc);
            values.push_back(DensityFunctionChild::resolve(ctx.require(point, "value"), ctx));
        }

        for (size_t i = 1; i < locations.size(); i++)
            if (locations[i] <= locations[i - 1])
                ctx.fail("Spline point {} location ({}) must be greater than the previous ({})",
                         i, locations[i], locations[i - 1]);

        if (locations.size() < 2) ctx.fail("Splines must have at least two points, got {}", locations.size());

        return std::make_unique<Spline>(DensityFunctionChild::resolve(ctx.require(j, "coordinate"), ctx), std::move(locations), std::move(values));
    }

    ctx.fail("Unknown density function type '{}'", type);
}
