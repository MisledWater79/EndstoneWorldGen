#pragma once

#include <memory>

#include "LoadContext.hpp"
#include "nlohmann/json.hpp"

class DensityFunction {
public:
    virtual ~DensityFunction() = default;
    virtual float sample(int x, int y, int z) const = 0;

    static std::unique_ptr<DensityFunction> build(const nlohmann::json& j, LoadContext& ctx);
};

class DensityFunctionChild {
public:
    static DensityFunctionChild resolve(const nlohmann::json& j, LoadContext& ctx);
    float sample(int x, int y, int z) const { return fn_->sample(x,y,z); }

private:
    std::unique_ptr<DensityFunction> owned_;
    const DensityFunction* fn_ = nullptr;
};
