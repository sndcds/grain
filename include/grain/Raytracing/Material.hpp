
#pragma once

#include <grain/Math/Scalar.hpp>
#include <grain/Raytracing/BSDF.hpp>

#include <memory>
#include <utility>

namespace Grain::Raytracing {

template <ScalarType T>
class Material {
public:
    explicit Material(std::shared_ptr<const BSDF<T>> bsdf)
        : bsdf_(std::move(bsdf)) {
    }

    [[nodiscard]]
    auto bsdf() const noexcept -> const BSDF<T>& {
        return *bsdf_;
    }

    [[nodiscard]]
    auto isValid() const noexcept -> bool {
        return static_cast<bool>(bsdf_);
    }

private:
    std::shared_ptr<const BSDF<T>> bsdf_;
};

template <ScalarType T>
using MaterialPtr = std::shared_ptr<const Material<T>>;

using Materialf = Material<float>;
using Materiald = Material<double>;

using MaterialPtrf = MaterialPtr<float>;
using MaterialPtrd = MaterialPtr<double>;

} // namespace Grain::Raytracing
