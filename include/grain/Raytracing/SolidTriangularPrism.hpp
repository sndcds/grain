
#pragma once

#include <grain/Raytracing/SolidGeometry.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace Grain::Raytracing {

template <ScalarType T>
class SolidTriangularPrism final : public SolidGeometry<T> {
public:
    SolidTriangularPrism(
        const Vec3<T>& center,
        T width,
        T height,
        T depth
    )
        : center_(center),
          width_(width),
          height_(height),
          depth_(depth) {
        if (!(width_ > T{}) ||
            !(height_ > T{}) ||
            !(depth_ > T{})) {
            throw std::invalid_argument(
                "SolidTriangularPrism dimensions must be positive"
            );
        }
    }

    [[nodiscard]]
    auto center() const noexcept -> const Vec3<T>& {
        return center_;
    }

    [[nodiscard]]
    auto dimensions() const noexcept -> Vec3<T> {
        return {width_, height_, depth_};
    }

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        const Vec3<T> e{
            width_ / T{2},
            height_ / T{2},
            depth_ / T{2}
        };

        return {center_ - e, center_ + e};
    }

    [[nodiscard]]
    auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool override {
        if (!ray.isValid()) {
            return false;
        }

        const T hw = width_ / T{2};
        const T hh = height_ / T{2};
        const T hd = depth_ / T{2};

        // Triangle vertices in the XY plane.
        const Vec3<T> a{-hw, -hh, -hd};
        const Vec3<T> b{ hw, -hh, -hd};
        const Vec3<T> c{ T{}, hh, -hd};

        const Vec3<T> offset = center_;

        const Vec3<T> a_front = a + offset;
        const Vec3<T> b_front = b + offset;
        const Vec3<T> c_front = c + offset;

        const Vec3<T> a_back{a.x + center_.x, a.y + center_.y, center_.z + hd};
        const Vec3<T> b_back{b.x + center_.x, b.y + center_.y, center_.z + hd};
        const Vec3<T> c_back{c.x + center_.x, c.y + center_.y, center_.z + hd};

        const std::array<std::array<Vec3<T>, 3>, 8> triangles{{
            // Front triangular face (normal -Z).
            {a_front, c_front, b_front},

            // Back triangular face (normal +Z).
            {a_back, b_back, c_back},

            // Bottom rectangular face.
            {a_front, b_front, b_back},
            {a_front, b_back, a_back},

            // Right sloping rectangular face.
            {b_front, c_front, c_back},
            {b_front, c_back, b_back},

            // Left sloping rectangular face.
            {c_front, a_front, a_back},
            {c_front, a_back, c_back}
        }};

        const T epsilon =
            std::numeric_limits<T>::epsilon() * T{128};

        T closest_t = std::min(
            ray.max_distance,
            intersection.distance
        );

        Vec3<T> closest_normal{};
        bool hit = false;

        for (const auto& triangle : triangles) {
            const Vec3<T>& v0 = triangle[0];
            const Vec3<T>& v1 = triangle[1];
            const Vec3<T>& v2 = triangle[2];

            const Vec3<T> edge1 = v1 - v0;
            const Vec3<T> edge2 = v2 - v0;

            const Vec3<T> p = ray.direction.cross(edge2);
            const T determinant = edge1.dot(p);

            if (std::abs(determinant) <= epsilon) {
                continue;
            }

            const T inverse_determinant = T{1} / determinant;

            const Vec3<T> tvec = ray.origin - v0;

            const T u = tvec.dot(p) * inverse_determinant;

            if (u < T{} || u > T{1}) {
                continue;
            }

            const Vec3<T> q = tvec.cross(edge1);

            const T v = ray.direction.dot(q) * inverse_determinant;

            if (v < T{} || u + v > T{1}) {
                continue;
            }

            const T t = edge2.dot(q) * inverse_determinant;

            if (t < ray.min_distance || t >= closest_t) {
                continue;
            }

            Vec3<T> normal = edge1.cross(edge2);

            if (normal.squaredLength() <= T{}) {
                continue;
            }

            normal.normalize();

            closest_t = t;
            closest_normal = normal;
            hit = true;
        }

        if (!hit) {
            return false;
        }

        intersection.distance = closest_t;
        intersection.position = ray.at(closest_t);

        intersection.setFaceNormal(
            ray.direction,
            closest_normal
        );

        return true;
    }

    [[nodiscard]]
    auto signedDistance(const Vec3<T>& point) const -> T override {
        const T hw = width_ / T{2};
        const T hh = height_ / T{2};
        const T hd = depth_ / T{2};

        const Vec3<T> q = point - center_;

        const T slope_norm = static_cast<T>(
            std::sqrt(height_ * height_ + hw * hw)
        );

        const T base = -q.y - hh;

        const T left = (
            height_ * q.x - hw * q.y + hw * hh
        ) / slope_norm;

        const T right = (
            -height_ * q.x - hw * q.y + hw * hh
        ) / slope_norm;

        const T triangle = std::max({
            base,
            left,
            right
        });

        const T slab = std::abs(q.z) - hd;

        return std::max(triangle, slab);
    }

    [[nodiscard]]
    auto volume() const -> T override {
        return width_ * height_ * depth_ / T{2};
    }

private:
    Vec3<T> center_{};
    T width_{};
    T height_{};
    T depth_{};
};

using SolidTriangularPrismf = SolidTriangularPrism<float>;
using SolidTriangularPrismd = SolidTriangularPrism<double>;

} // namespace Grain::Raytracing
