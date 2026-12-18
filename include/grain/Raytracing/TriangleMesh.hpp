
#pragma once

#include <grain/Raytracing/Geometry.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Grain::Raytracing {

template <ScalarType T>
class TriangleMesh final : public Geometry<T> {
public:
    TriangleMesh(
        std::vector<Vec3<T>> vertices,
        std::vector<std::uint32_t> indices
    )
        : vertices_(std::move(vertices)),
          indices_(std::move(indices)) {

        if (indices_.empty() || indices_.size() % 3 != 0) {
            throw std::invalid_argument(
                "TriangleMesh indices must contain complete triangles"
            );
        }

        for (const std::uint32_t index : indices_) {
            if (index >= vertices_.size()) {
                throw std::out_of_range(
                    "TriangleMesh index is outside the vertex array"
                );
            }
        }

        for (const Vec3<T>& vertex : vertices_) {
            bounds_.expand(vertex);
        }
    }

    [[nodiscard]]
    auto vertices() const noexcept -> const std::vector<Vec3<T>>& {
        return vertices_;
    }

    [[nodiscard]]
    auto indices() const noexcept
        -> const std::vector<std::uint32_t>& {
        return indices_;
    }

    [[nodiscard]]
    auto triangleCount() const noexcept -> std::size_t {
        return indices_.size() / 3;
    }

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        return bounds_;
    }

    [[nodiscard]]
    auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool override {
        bool hit = false;

        T closest = std::min(
            ray.max_distance,
            intersection.distance
        );

        // Scale the determinant tolerance with the scalar precision.
        constexpr T epsilon =
            T{32} * std::numeric_limits<T>::epsilon();

        for (
            std::size_t triangle_index = 0;
            triangle_index < triangleCount();
            ++triangle_index
        ) {
            const Vec3<T>& a =
                vertices_[indices_[triangle_index * 3]];

            const Vec3<T>& b =
                vertices_[indices_[triangle_index * 3 + 1]];

            const Vec3<T>& c =
                vertices_[indices_[triangle_index * 3 + 2]];

            const Vec3<T> edge_1 = b - a;
            const Vec3<T> edge_2 = c - a;

            const Vec3<T> p = ray.direction.cross(edge_2);
            const T determinant = edge_1.dot(p);

            if (std::abs(determinant) <= epsilon) {
                continue;
            }

            const T inverse_determinant = T{1} / determinant;
            const Vec3<T> t = ray.origin - a;

            const T u = t.dot(p) * inverse_determinant;

            if (u < T{} || u > T{1}) {
                continue;
            }

            const Vec3<T> q = t.cross(edge_1);
            const T v = ray.direction.dot(q) * inverse_determinant;

            if (v < T{} || u + v > T{1}) {
                continue;
            }

            const T distance = edge_2.dot(q) * inverse_determinant;

            if (
                distance < ray.min_distance ||
                distance > closest
            ) {
                continue;
            }

            const Vec3<T> normal =
                edge_1.cross(edge_2).normalized();

            if (normal.squaredLength() == T{}) {
                continue;
            }

            closest = distance;

            intersection.distance = distance;
            intersection.position = ray.at(distance);

            intersection.barycentric = {
                T{1} - u - v,
                u,
                v
            };

            intersection.primitive_index =
                static_cast<std::uint32_t>(triangle_index);

            intersection.setFaceNormal(ray.direction, normal);

            hit = true;
        }

        return hit;
    }

private:
    std::vector<Vec3<T>> vertices_;
    std::vector<std::uint32_t> indices_;
    Bounds3<T> bounds_;
};

using TriangleMeshf = TriangleMesh<float>;
using TriangleMeshd = TriangleMesh<double>;

} // namespace Grain::Raytracing
