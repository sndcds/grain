
#pragma once

#include <grain/Raytracing/TriangleMesh.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Grain::Raytracing {

/**
 * Cubic triangular Bézier surface patch.
 *
 * The parameter coordinates are barycentric:
 *
 *     u + v + w = 1
 *     u >= 0, v >= 0, w >= 0
 *
 * Control point ordering:
 *
 *     0: P300  (vertex U)
 *     1: P030  (vertex V)
 *     2: P003  (vertex W)
 *
 *     3: P210  (edge U-V, near U)
 *     4: P120  (edge U-V, near V)
 *
 *     5: P021  (edge V-W, near V)
 *     6: P012  (edge V-W, near W)
 *
 *     7: P102  (edge W-U, near W)
 *     8: P201  (edge W-U, near U)
 *
 *     9: P111  (interior)
 *
 * The two derivative directions are:
 *
 *     derivativeU = dP(u, v, 1-u-v) / du
 *     derivativeV = dP(u, v, 1-u-v) / dv
 *
 * Surface normals are derivativeU cross derivativeV.
 */
template <ScalarType T>
class TriangularBezierPatch final : public Geometry<T> {
public:
    using ControlPoints = std::array<Vec3<T>, 10>;

    //--------------------------------------------------------------------------
    // Construction
    //--------------------------------------------------------------------------

    explicit TriangularBezierPatch(
        ControlPoints control_points,
        std::uint32_t subdivisions = 24
    )
        : control_points_(std::move(control_points)),
          subdivisions_(subdivisions),
          parameter_coordinates_(
              createParameterCoordinates(subdivisions_)
          ),
          mesh_(
              createMesh(
                  control_points_,
                  subdivisions_
              )
          )
    {
        for (const Vec3<T>& point : control_points_) {
            bounds_.expand(point);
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
    auto subdivisions() const noexcept -> std::uint32_t {
        return subdivisions_;
    }

    [[nodiscard]]
    auto triangleCount() const noexcept -> std::size_t {
        return mesh_.triangleCount();
    }

    [[nodiscard]]
    auto vertexCount() const noexcept -> std::size_t {
        return mesh_.vertices().size();
    }

    [[nodiscard]]
    auto mesh() const noexcept -> const TriangleMesh<T>& {
        return mesh_;
    }


    //--------------------------------------------------------------------------
    // Bézier evaluation
    //--------------------------------------------------------------------------

    /**
     * Evaluate the surface at barycentric coordinates.
     *
     * The coordinates must satisfy u + v + w = 1.
     */
    [[nodiscard]]
    auto evaluate(T u, T v, T w) const -> Vec3<T> {
        return evaluatePatch(
            control_points_,
            u,
            v,
            w
        );
    }


    //--------------------------------------------------------------------------
    // Surface derivatives
    //--------------------------------------------------------------------------

    /**
     * Partial derivative in the U direction.
     *
     * V and W are adjusted according to the constraint
     * u + v + w = 1.
     */
    [[nodiscard]]
    auto derivativeU(T u, T v, T w) const -> Vec3<T> {
        return derivativePatchU(
            control_points_,
            u,
            v,
            w
        );
    }

    /**
     * Partial derivative in the V direction.
     *
     * U and W are adjusted according to the constraint
     * u + v + w = 1.
     */
    [[nodiscard]]
    auto derivativeV(T u, T v, T w) const -> Vec3<T> {
        return derivativePatchV(
            control_points_,
            u,
            v,
            w
        );
    }


    //--------------------------------------------------------------------------
    // Surface normal
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto normal(T u, T v, T w) const -> Vec3<T> {
        const Vec3<T> du = derivativeU(u, v, w);
        const Vec3<T> dv = derivativeV(u, v, w);

        const Vec3<T> result = du.cross(dv);

        if (result.squaredLength() <= T{}) {
            return {};
        }

        return result.normalized();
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

        // Find the three mesh vertices belonging to the hit triangle.
        const std::size_t index_offset =
            static_cast<std::size_t>(
                intersection.primitive_index
            ) * 3;

        const auto& indices = mesh_.indices();

        const std::uint32_t index_a = indices[index_offset];
        const std::uint32_t index_b = indices[index_offset + 1];
        const std::uint32_t index_c = indices[index_offset + 2];

        // Interpolate the barycentric surface coordinates.
        //
        // TriangleMesh stores its barycentric coordinates as:
        // x = weight of vertex A
        // y = weight of vertex B
        // z = weight of vertex C
        const Vec3<T> surface_coordinates =
            parameter_coordinates_[index_a] *
                intersection.barycentric.x +
            parameter_coordinates_[index_b] *
                intersection.barycentric.y +
            parameter_coordinates_[index_c] *
                intersection.barycentric.z;

        // Calculate the analytical Bézier normal at the hit point.
        const Vec3<T> smooth_normal = normal(
            surface_coordinates.x,
            surface_coordinates.y,
            surface_coordinates.z
        );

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
    // Subdivision validation
    //--------------------------------------------------------------------------

    [[nodiscard]]
    static auto checkedVertexCount(
        std::uint32_t subdivisions
    ) -> std::uint64_t {
        if (subdivisions == 0) {
            throw std::invalid_argument(
                "TriangularBezierPatch subdivisions must be positive"
            );
        }

        // Number of vertices in a triangular grid:
        //
        //     (n + 1) * (n + 2) / 2
        //
        // Divide one factor first to avoid integer overflow.
        std::uint64_t a =
            static_cast<std::uint64_t>(subdivisions) + 1;

        std::uint64_t b =
            static_cast<std::uint64_t>(subdivisions) + 2;

        if (a % 2 == 0) {
            a /= 2;
        } else {
            b /= 2;
        }

        if (a > std::numeric_limits<std::uint64_t>::max() / b) {
            throw std::length_error(
                "TriangularBezierPatch has too many vertices"
            );
        }

        const std::uint64_t count = a * b;

        if (count >
            static_cast<std::uint64_t>(
                std::numeric_limits<std::uint32_t>::max()
            )) {
            throw std::length_error(
                "TriangularBezierPatch exceeds the mesh index limit"
            );
        }

        return count;
    }

    [[nodiscard]]
    static auto checkedTriangleCount(
        std::uint32_t subdivisions
    ) -> std::uint64_t {
        const std::uint64_t n = subdivisions;

        const std::uint64_t count = n * n;

        if (count >
            static_cast<std::uint64_t>(
                std::numeric_limits<std::uint32_t>::max()
            )) {
            throw std::length_error(
                "TriangularBezierPatch has too many triangles"
            );
        }

        if (count >
            static_cast<std::uint64_t>(
                std::numeric_limits<std::size_t>::max() / 3
            )) {
            throw std::length_error(
                "TriangularBezierPatch index array is too large"
            );
        }

        return count;
    }


    //--------------------------------------------------------------------------
    // Vertex indexing
    //--------------------------------------------------------------------------

    /**
     * Convert triangular grid coordinates (i, j) to a linear index.
     *
     * The rows are arranged as:
     *
     *     j = 0: n + 1 vertices
     *     j = 1: n     vertices
     *     j = 2: n - 1 vertices
     *     ...
     */
    [[nodiscard]]
    static auto vertexIndex(
        std::uint32_t subdivisions,
        std::uint32_t i,
        std::uint32_t j
    ) -> std::size_t {
        const std::size_t n = subdivisions;
        const std::size_t row = j;

        const std::size_t row_start =
            row * (2 * n + 3 - row) / 2;

        return row_start + static_cast<std::size_t>(i);
    }


    //--------------------------------------------------------------------------
    // Bernstein polynomials
    //--------------------------------------------------------------------------

    [[nodiscard]]
    static auto bernstein2(
        T u,
        T v,
        T w
    ) noexcept -> std::array<T, 6> {
        return {
            u * u,
            v * v,
            w * w,
            T{2} * u * v,
            T{2} * u * w,
            T{2} * v * w
        };
    }


    //--------------------------------------------------------------------------
    // Bézier surface evaluation
    //--------------------------------------------------------------------------

    [[nodiscard]]
    static auto evaluatePatch(
        const ControlPoints& p,
        T u,
        T v,
        T w
    ) -> Vec3<T> {
        const T u2 = u * u;
        const T v2 = v * v;
        const T w2 = w * w;

        const T u3 = u2 * u;
        const T v3 = v2 * v;
        const T w3 = w2 * w;

        return
            p[0] * u3 +
            p[1] * v3 +
            p[2] * w3 +

            p[3] * (T{3} * u2 * v) +
            p[4] * (T{3} * u * v2) +

            p[5] * (T{3} * v2 * w) +
            p[6] * (T{3} * v * w2) +

            p[7] * (T{3} * u * w2) +
            p[8] * (T{3} * u2 * w) +

            p[9] * (T{6} * u * v * w);
    }


    //--------------------------------------------------------------------------
    // Derivative in U direction
    //--------------------------------------------------------------------------

    [[nodiscard]]
    static auto derivativePatchU(
        const ControlPoints& p,
        T u,
        T v,
        T w
    ) -> Vec3<T> {
        const auto b = bernstein2(u, v, w);

        // dP/du = 3 * sum(
        //     P(i+1,j,k) - P(i,j,k+1)
        // ) * B(i,j,k)

        return (
            (p[0] - p[8]) * b[0] +
            (p[4] - p[5]) * b[1] +
            (p[7] - p[2]) * b[2] +
            (p[3] - p[9]) * b[3] +
            (p[8] - p[7]) * b[4] +
            (p[9] - p[6]) * b[5]
        ) * T{3};
    }


    //--------------------------------------------------------------------------
    // Derivative in V direction
    //--------------------------------------------------------------------------

    [[nodiscard]]
    static auto derivativePatchV(
        const ControlPoints& p,
        T u,
        T v,
        T w
    ) -> Vec3<T> {
        const auto b = bernstein2(u, v, w);

        // dP/dv = 3 * sum(
        //     P(i,j+1,k) - P(i,j,k+1)
        // ) * B(i,j,k)

        return (
            (p[3] - p[8]) * b[0] +
            (p[1] - p[5]) * b[1] +
            (p[6] - p[2]) * b[2] +
            (p[4] - p[9]) * b[3] +
            (p[9] - p[7]) * b[4] +
            (p[5] - p[6]) * b[5]
        ) * T{3};
    }


    //--------------------------------------------------------------------------
    // Parameter coordinates
    //--------------------------------------------------------------------------

    [[nodiscard]]
    static auto createParameterCoordinates(
        std::uint32_t subdivisions
    ) -> std::vector<Vec3<T>> {
        const std::uint64_t vertex_count =
            checkedVertexCount(subdivisions);

        checkedTriangleCount(subdivisions);

        std::vector<Vec3<T>> coordinates;
        coordinates.reserve(
            static_cast<std::size_t>(vertex_count)
        );

        const T inverse_subdivisions =
            T{1} / static_cast<T>(subdivisions);

        for (std::uint32_t j = 0; j <= subdivisions; ++j) {
            for (std::uint32_t i = 0; i <= subdivisions - j; ++i) {
                const T u =
                    static_cast<T>(i) * inverse_subdivisions;

                const T v =
                    static_cast<T>(j) * inverse_subdivisions;

                const T w = T{1} - u - v;

                coordinates.emplace_back(u, v, w);
            }
        }

        return coordinates;
    }


    //--------------------------------------------------------------------------
    // Mesh generation
    //--------------------------------------------------------------------------

    [[nodiscard]]
    static auto createMesh(
        const ControlPoints& control_points,
        std::uint32_t subdivisions
    ) -> TriangleMesh<T> {
        const std::uint64_t vertex_count =
            checkedVertexCount(subdivisions);

        const std::uint64_t triangle_count =
            checkedTriangleCount(subdivisions);

        std::vector<Vec3<T>> vertices;
        std::vector<Vec3<T>> normals;
        std::vector<std::uint32_t> indices;

        vertices.reserve(
            static_cast<std::size_t>(vertex_count)
        );

        normals.reserve(
            static_cast<std::size_t>(vertex_count)
        );

        indices.reserve(
            static_cast<std::size_t>(triangle_count * 3)
        );

        const T inverse_subdivisions =
            T{1} / static_cast<T>(subdivisions);

        // Generate vertices and analytical normals.
        for (std::uint32_t j = 0; j <= subdivisions; ++j) {
            for (std::uint32_t i = 0; i <= subdivisions - j; ++i) {
                const T u =
                    static_cast<T>(i) * inverse_subdivisions;

                const T v =
                    static_cast<T>(j) * inverse_subdivisions;

                const T w = T{1} - u - v;

                vertices.push_back(
                    evaluatePatch(
                        control_points,
                        u,
                        v,
                        w
                    )
                );

                const Vec3<T> du = derivativePatchU(
                    control_points,
                    u,
                    v,
                    w
                );

                const Vec3<T> dv = derivativePatchV(
                    control_points,
                    u,
                    v,
                    w
                );

                normals.push_back(
                    du.cross(dv).normalized()
                );
            }
        }

        // Generate triangles.
        //
        // The first triangle of each grid cell is:
        //
        //     a ---- b
        //     |    /
        //     |  /
        //     c
        //
        // Where U increases towards b and V increases towards c.
        // This gives the winding order derivativeU cross derivativeV.
        //
        // A second triangle is added when the complete cell lies
        // inside the triangular parameter domain.

        for (std::uint32_t j = 0; j < subdivisions; ++j) {
            for (std::uint32_t i = 0;
                 i < subdivisions - j;
                 ++i) {

                const std::size_t a = vertexIndex(
                    subdivisions, i, j
                );

                const std::size_t b = vertexIndex(
                    subdivisions, i + 1, j
                );

                const std::size_t c = vertexIndex(
                    subdivisions, i, j + 1
                );

                indices.push_back(static_cast<std::uint32_t>(a));
                indices.push_back(static_cast<std::uint32_t>(b));
                indices.push_back(static_cast<std::uint32_t>(c));

                // The second triangle exists only if d is inside
                // the triangular parameter domain.
                if (i + j + 2 <= subdivisions) {
                    const std::size_t d = vertexIndex(
                        subdivisions, i + 1, j + 1
                    );

                    indices.push_back(static_cast<std::uint32_t>(b));
                    indices.push_back(static_cast<std::uint32_t>(d));
                    indices.push_back(static_cast<std::uint32_t>(c));
                }
            }
        }

        return TriangleMesh<T>(
            std::move(vertices),
            std::move(indices),
            std::move(normals)
        );
    }


    //--------------------------------------------------------------------------
    // Data
    //--------------------------------------------------------------------------

    ControlPoints control_points_{};

    std::uint32_t subdivisions_ = 24;

    // Barycentric (u, v, w) coordinates for every mesh vertex.
    std::vector<Vec3<T>> parameter_coordinates_;

    Bounds3<T> bounds_{};

    TriangleMesh<T> mesh_;
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using TriangularBezierPatchf = TriangularBezierPatch<float>;
using TriangularBezierPatchd = TriangularBezierPatch<double>;

} // namespace Grain::Raytracing
