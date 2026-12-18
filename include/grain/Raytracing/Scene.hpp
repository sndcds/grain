
#pragma once

#include <grain/Math/Scalar.hpp>
#include <grain/Math/Mat4.hpp>

#include <grain/Raytracing/PointLight.hpp>
#include <grain/Raytracing/SceneNode.hpp>

#include <memory>
#include <utility>
#include <vector>

namespace Grain::Raytracing {

template <ScalarType T>
class Scene {
public:
    Scene()
        : root_(std::make_shared<GroupNode<T>>()) {
    }

    [[nodiscard]]
    auto root() noexcept -> const std::shared_ptr<GroupNode<T>>& {
        return root_;
    }

    [[nodiscard]]
    auto root() const noexcept -> const std::shared_ptr<GroupNode<T>>& {
        return root_;
    }

    void addLight(const PointLight<T>& light) {
        lights_.push_back(light);
    }

    void addLight(PointLight<T>&& light) {
        lights_.push_back(std::move(light));
    }

    [[nodiscard]]
    auto lights() const noexcept -> const std::vector<PointLight<T>>& {
        return lights_;
    }

    [[nodiscard]]
    auto buildInstances() const -> std::vector<PrimitiveInstance<T>> {
        std::vector<PrimitiveInstance<T>> result;

        root_->collect(Mat4<T>::identity(), result);

        return result;
    }

private:
    std::shared_ptr<GroupNode<T>> root_;
    std::vector<PointLight<T>> lights_;
};

using Scenef = Scene<float>;
using Scened = Scene<double>;

} // namespace Grain::Raytracing
