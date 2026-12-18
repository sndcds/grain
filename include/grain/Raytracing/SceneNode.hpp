
#pragma once

#include <grain/Math/Scalar.hpp>
#include <grain/Math/Mat4.hpp>

#include <grain/Raytracing/Geometry.hpp>
#include <grain/Raytracing/Material.hpp>

#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Grain::Raytracing {

template <ScalarType T>
struct PrimitiveInstance {
    GeometryPtr<T> geometry;
    MaterialPtr<T> material;

    Mat4<T> object_to_world{};
    Mat4<T> world_to_object{};

    Bounds3<T> world_bounds{};
};

template <ScalarType T>
class SceneNode {
public:
    virtual ~SceneNode() = default;

    void setTransform(const Mat4<T>& transform) {
        transform_ = transform;
    }

    [[nodiscard]]
    auto transform() const noexcept -> const Mat4<T>& {
        return transform_;
    }

    void addChild(std::shared_ptr<SceneNode<T>> child) {
        if (!child) {
            throw std::invalid_argument(
                "SceneNode child must not be null"
            );
        }

        children_.push_back(std::move(child));
    }

    [[nodiscard]]
    auto children() const noexcept
        -> const std::vector<std::shared_ptr<SceneNode<T>>>& {
        return children_;
    }

    virtual void collect(
        const Mat4<T>& parent_to_world,
        std::vector<PrimitiveInstance<T>>& output
    ) const {
        const Mat4<T> world_transform =
            parent_to_world * transform_;

        for (const auto& child : children_) {
            child->collect(world_transform, output);
        }
    }

protected:
    Mat4<T> transform_{};
    std::vector<std::shared_ptr<SceneNode<T>>> children_;
};

template <ScalarType T>
class GroupNode final : public SceneNode<T> {
};

template <ScalarType T>
class GeometryNode final : public SceneNode<T> {
public:
    GeometryNode(
        GeometryPtr<T> geometry,
        MaterialPtr<T> material
    )
        : geometry_(std::move(geometry)),
          material_(std::move(material)) {

        if (!geometry_) {
            throw std::invalid_argument(
                "GeometryNode requires geometry"
            );
        }

        if (!material_ || !material_->isValid()) {
            throw std::invalid_argument(
                "GeometryNode requires a valid material"
            );
        }
    }

    [[nodiscard]]
    auto geometry() const noexcept -> const GeometryPtr<T>& {
        return geometry_;
    }

    [[nodiscard]]
    auto material() const noexcept -> const MaterialPtr<T>& {
        return material_;
    }

    void collect(
        const Mat4<T>& parent_to_world,
        std::vector<PrimitiveInstance<T>>& output
    ) const override {
        const Mat4<T> world_transform =
            parent_to_world * this->transform_;

        Mat4<T> inverse_transform;

        if (!world_transform.inverted(inverse_transform)) {
            throw std::runtime_error(
                "GeometryNode has a singular world transform"
            );
        }

        output.push_back({
            geometry_,
            material_,
            world_transform,
            inverse_transform,
            geometry_->bounds().transformed(world_transform)
        });

        for (const auto& child : this->children_) {
            child->collect(world_transform, output);
        }
    }

private:
    GeometryPtr<T> geometry_;
    MaterialPtr<T> material_;
};

using PrimitiveInstancef = PrimitiveInstance<float>;
using PrimitiveInstanced = PrimitiveInstance<double>;

using SceneNodef = SceneNode<float>;
using SceneNoded = SceneNode<double>;

using GroupNodef = GroupNode<float>;
using GroupNoded = GroupNode<double>;

using GeometryNodef = GeometryNode<float>;
using GeometryNoded = GeometryNode<double>;

} // namespace Grain::Raytracing
