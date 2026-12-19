
#pragma once

#include <grain/Raytracing/TriangleMesh.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Grain::Raytracing {

template <ScalarType T>
class BezierPatch final : public Geometry<T> {
public:
    using ControlPoints = std::array<
        std::array<Vec3<T>, 4>,
        4
    >;

    //--------------------------------------------------------------------------
    // Construction
    //--------------------------------------------------------------------------

    explicit BezierPatch(
        ControlPoints control_points,
        std::uint32_t subdivisions_u = 24,
        std::uint32_t subdivisions_v = 24
    )
        : control_points_(std::move(control_points)),
          subdivisions_u_(subdivisions_u),
          subdivisions_v_(subdivisions_v),
          mesh_(createMesh(
              control_points_,
              subdivisions_u_,
              subdivisions_v_
          ))
    {
        for (const auto& row : control_points_) {
            for (const Vec3<T>& point : row) {
                bounds_.expand(point);
            }
        }
    }


    //--------------------------------------------------------------------------
    // Accessors
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        return bounds_;
    }

    [[nodiscard]]
    auto controlPoints() const noexcept -> const ControlPoints& {
        return control_points_;
    }

    [[nodiscard]]
    auto subdivisionsU() const noexcept -> std::uint32_t {
        return subdivisions_u_;
    }

    [[nodiscard]]
    auto subdivisionsV() const noexcept -> std::uint32_t {
        return subdivisions_v_;
    }

    [[nodiscard]]
    auto triangleCount() const noexcept -> std::size_t {
        return mesh_.triangleCount();
    }


    //--------------------------------------------------------------------------
    // Bézier evaluation
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto evaluate(T u, T v) const -> Vec3<T> {
        const auto bu = bernstein3(u);
        const auto bv = bernstein3(v);

        Vec3<T> result{};

        for (std::size_t row = 0; row < 4; ++row) {
            for (std::size_t column = 0; column < 4; ++column) {
                result += control_points_[row][column] *
                    (bu[column] * bv[row]);
            }
        }

        return result;
    }


    //--------------------------------------------------------------------------
    // Surface derivatives
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto derivativeU(T u, T v) const -> Vec3<T> {
        const auto bu = bernstein2(u);
        const auto bv = bernstein3(v);

        Vec3<T> result{};

        for (std::size_t row = 0; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                const Vec3<T> difference =
                    control_points_[row][column + 1] -
                    control_points_[row][column];

                result += difference *
                    (T{3} * bu[column] * bv[row]);
            }
        }

        return result;
    }

    [[nodiscard]]
    auto derivativeV(T u, T v) const -> Vec3<T> {
        const auto bu = bernstein3(u);
        const auto bv = bernstein2(v);

        Vec3<T> result{};

        for (std::size_t row = 0; row < 3; ++row) {
            for (std::size_t column = 0; column < 4; ++column) {
                const Vec3<T> difference =
                    control_points_[row + 1][column] -
                    control_points_[row][column];

                result += difference *
                    (T{3} * bu[column] * bv[row]);
            }
        }

        return result;
    }

    [[nodiscard]]
    auto normal(T u, T v) const -> Vec3<T> {
        return derivativeU(u, v)
            .cross(derivativeV(u, v))
            .normalized();
    }


    //--------------------------------------------------------------------------
    // Intersection
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool override {
        if (!mesh_.intersect(ray, intersection)) {
            return false;
        }

        // Triangle index identifies the Bézier parameter-space cell.
        const std::uint32_t triangle_index =
            intersection.primitive_index;

        const std::uint32_t cell_index = triangle_index / 2;

        const std::uint32_t cell_x =
            cell_index % subdivisions_u_;

        const std::uint32_t cell_y =
            cell_index / subdivisions_u_;

        const T u0 =
            static_cast<T>(cell_x) /
            static_cast<T>(subdivisions_u_);

        const T v0 =
            static_cast<T>(cell_y) /
            static_cast<T>(subdivisions_v_);

        const T du = T{1} / static_cast<T>(subdivisions_u_);
        const T dv = T{1} / static_cast<T>(subdivisions_v_);

        const T w = intersection.barycentric.x;
        const T u = intersection.barycentric.y;
        const T v = intersection.barycentric.z;

        T surface_u{};
        T surface_v{};

        if (triangle_index % 2 == 0) {
            // Triangle: a, b, c
            surface_u = u0 + u * du;
            surface_v = v0 + v * dv;
        } else {
            // Triangle: b, d, c
            surface_u = u0 + (w + u) * du;
            surface_v = v0 + (u + v) * dv;
        }

        // Calculate the exact Bézier surface normal.
        const Vec3<T> smooth_normal =
            normal(surface_u, surface_v);

        if (smooth_normal.squaredLength() > T{}) {
            intersection.setFaceNormal(
                ray.direction,
                intersection.geometric_normal,
                smooth_normal
            );
        }

        return true;
    }


private:
    //--------------------------------------------------------------------------
    // Bernstein polynomials
    //--------------------------------------------------------------------------

    [[nodiscard]]
    static auto bernstein3(T t) noexcept -> std::array<T, 4> {
        const T s = T{1} - t;

        const T s2 = s * s;
        const T t2 = t * t;

        return {
            s2 * s,
            T{3} * t * s2,
            T{3} * t2 * s,
            t2 * t
        };
    }

    [[nodiscard]]
    static auto bernstein2(T t) noexcept -> std::array<T, 3> {
        const T s = T{1} - t;

        return {
            s * s,
            T{2} * t * s,
            t * t
        };
    }


    //--------------------------------------------------------------------------
    // Mesh generation
    //--------------------------------------------------------------------------

    [[nodiscard]]
    static auto createMesh(
        const ControlPoints& control_points,
        std::uint32_t subdivisions_u,
        std::uint32_t subdivisions_v
    ) -> TriangleMesh<T> {
        if (subdivisions_u == 0 || subdivisions_v == 0) {
            throw std::invalid_argument(
                "BezierPatch subdivisions must be positive"
            );
        }

        const std::uint64_t vertex_count =
            (static_cast<std::uint64_t>(subdivisions_u) + 1) *
            (static_cast<std::uint64_t>(subdivisions_v) + 1);

        if (vertex_count >
            static_cast<std::uint64_t>(
                std::numeric_limits<std::uint32_t>::max()
            )) {
            throw std::length_error(
                "BezierPatch has too many vertices"
            );
        }

        std::vector<Vec3<T>> vertices;
        std::vector<Vec3<T>> normals;
        std::vector<std::uint32_t> indices;

        vertices.reserve(static_cast<std::size_t>(vertex_count));
        normals.reserve(static_cast<std::size_t>(vertex_count));

        indices.reserve(
            static_cast<std::size_t>(subdivisions_u) *
            static_cast<std::size_t>(subdivisions_v) * 6
        );

        // Generate vertices and analytical surface normals.
        for (std::uint32_t y = 0; y <= subdivisions_v; ++y) {
            const T v =
                static_cast<T>(y) /
                static_cast<T>(subdivisions_v);

            for (std::uint32_t x = 0; x <= subdivisions_u; ++x) {
                const T u =
                    static_cast<T>(x) /
                    static_cast<T>(subdivisions_u);

                const Vec3<T> position =
                    evaluatePatch(control_points, u, v);

                const Vec3<T> du =
                    derivativePatchU(control_points, u, v);

                const Vec3<T> dv =
                    derivativePatchV(control_points, u, v);

                Vec3<T> surface_normal = du.cross(dv);

                if (surface_normal.squaredLength() > T{}) {
                    surface_normal.normalize();
                }

                vertices.push_back(position);
                normals.push_back(surface_normal);
            }
        }

        // Generate triangle indices.
        const std::uint32_t row_size = subdivisions_u + 1;

        for (std::uint32_t y = 0; y < subdivisions_v; ++y) {
            for (std::uint32_t x = 0; x < subdivisions_u; ++x) {
                const std::uint32_t a =
                    y * row_size + x;

                const std::uint32_t b = a + 1;

                const std::uint32_t c =
                    a + row_size;

                const std::uint32_t d = c + 1;

                // Consistent winding: du cross dv.
                indices.push_back(a);
                indices.push_back(b);
                indices.push_back(c);

                indices.push_back(b);
                indices.push_back(d);
                indices.push_back(c);
            }
        }

        return TriangleMesh<T>(
            std::move(vertices),
            std::move(indices),
            std::move(normals)
        );
    }


    //--------------------------------------------------------------------------
    // Static Bézier evaluation for mesh generation
    //--------------------------------------------------------------------------

    [[nodiscard]]
    static auto evaluatePatch(
        const ControlPoints& points,
        T u,
        T v
    ) -> Vec3<T> {
        const auto bu = bernstein3(u);
        const auto bv = bernstein3(v);

        Vec3<T> result{};

        for (std::size_t row = 0; row < 4; ++row) {
            for (std::size_t column = 0; column < 4; ++column) {
                result += points[row][column] *
                    (bu[column] * bv[row]);
            }
        }

        return result;
    }

    [[nodiscard]]
    static auto derivativePatchU(
        const ControlPoints& points,
        T u,
        T v
    ) -> Vec3<T> {
        const auto bu = bernstein2(u);
        const auto bv = bernstein3(v);

        Vec3<T> result{};

        for (std::size_t row = 0; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                result += (
                    points[row][column + 1] -
                    points[row][column]
                ) * (T{3} * bu[column] * bv[row]);
            }
        }

        return result;
    }

    [[nodiscard]]
    static auto derivativePatchV(
        const ControlPoints& points,
        T u,
        T v
    ) -> Vec3<T> {
        const auto bu = bernstein3(u);
        const auto bv = bernstein2(v);

        Vec3<T> result{};

        for (std::size_t row = 0; row < 3; ++row) {
            for (std::size_t column = 0; column < 4; ++column) {
                result += (
                    points[row + 1][column] -
                    points[row][column]
                ) * (T{3} * bu[column] * bv[row]);
            }
        }

        return result;
    }


    //--------------------------------------------------------------------------
    // Data
    //--------------------------------------------------------------------------

    ControlPoints control_points_{};

    std::uint32_t subdivisions_u_ = 24;
    std::uint32_t subdivisions_v_ = 24;

    Bounds3<T> bounds_{};

    TriangleMesh<T> mesh_;
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using BezierPatchf = BezierPatch<float>;
using BezierPatchd = BezierPatch<double>;

} // namespace Grain::Raytracing
