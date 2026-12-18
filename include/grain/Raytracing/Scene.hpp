
#pragma once

#include <grain/Math/Scalar.hpp>
#include <grain/Math/Mat4.hpp>

#include <grain/Raytracing/AccelerationStructure.hpp>
#include <grain/Raytracing/BVHAcceleration.hpp>
#include <grain/Raytracing/SceneNode.hpp>

#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Grain::Raytracing {

template <ScalarType T>
class Scene {
public:
    //--------------------------------------------------------------------------
    // Construction
    //--------------------------------------------------------------------------

    Scene()
        : acceleration_(std::make_unique<BVHAcceleration<T>>()) {
    }

    explicit Scene(std::shared_ptr<SceneNode<T>> root)
        : root_(std::move(root)),
          acceleration_(std::make_unique<BVHAcceleration<T>>()) {
    }

    Scene(const Scene&) = delete;
    auto operator=(const Scene&) -> Scene& = delete;

    Scene(Scene&&) noexcept = default;
    auto operator=(Scene&&) noexcept -> Scene& = default;

    ~Scene() = default;


    //--------------------------------------------------------------------------
    // Scene graph
    //--------------------------------------------------------------------------

    void setRoot(std::shared_ptr<SceneNode<T>> root) {
        root_ = std::move(root);
        invalidate();
    }

    [[nodiscard]]
    auto root() const noexcept -> const std::shared_ptr<SceneNode<T>>& {
        return root_;
    }


    //--------------------------------------------------------------------------
    // Acceleration structure
    //--------------------------------------------------------------------------

    void setAccelerationStructure(
        std::unique_ptr<AccelerationStructure<T>> acceleration
    ) {
        if (!acceleration) {
            throw std::invalid_argument(
                "Scene requires a valid acceleration structure"
            );
        }

        acceleration_ = std::move(acceleration);
        invalidate();
    }

    [[nodiscard]]
    auto accelerationStructure() const noexcept
        -> const AccelerationStructure<T>* {
        return acceleration_.get();
    }


    //--------------------------------------------------------------------------
    // Building
    //--------------------------------------------------------------------------

    void build() {
        if (!acceleration_) {
            throw std::logic_error(
                "Scene has no acceleration structure"
            );
        }

        built_ = false;

        std::vector<PrimitiveInstance<T>> instances;

        if (root_) {
            root_->collect(Mat4<T>::identity(), instances);
        }

        acceleration_->build(std::move(instances));

        built_ = true;
    }

    [[nodiscard]]
    auto isBuilt() const noexcept -> bool {
        return built_;
    }


    //--------------------------------------------------------------------------
    // Intersection
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool {
        if (!built_ || !acceleration_) {
            return false;
        }

        return acceleration_->intersect(ray, intersection);
    }

private:
    std::shared_ptr<SceneNode<T>> root_;

    std::unique_ptr<AccelerationStructure<T>> acceleration_;

    bool built_ = false;

    void invalidate() noexcept {
        built_ = false;
    }
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using Scenef = Scene<float>;
using Scened = Scene<double>;

} // namespace Grain::Raytracing
