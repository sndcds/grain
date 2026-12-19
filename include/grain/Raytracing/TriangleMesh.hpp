
#pragma once

#include <grain/Raytracing/Geometry.hpp>
#include <grain/Math/Vec2.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Grain::Raytracing {

template <ScalarType T>
class TriangleMesh final : public Geometry<T> {
private:
    static constexpr std::size_t max_leaf_size_ = 4;

    struct TriangleData {
        Bounds3<T> bounds{};
        Vec3<T> centroid{};
    };

    struct BVHNode {
        Bounds3<T> bounds{};

        std::size_t left = 0;
        std::size_t right = 0;

        std::size_t first = 0;
        std::size_t count = 0;

        [[nodiscard]] auto isLeaf() const noexcept -> bool {
            return count != 0;
        }
    };

public:
    TriangleMesh(
        std::vector<Vec3<T>> vertices,
        std::vector<std::uint32_t> indices,
        std::vector<Vec3<T>> normals = {},
        std::vector<Vec2<T>> texcoords = {}
    )
        : vertices_(std::move(vertices)),
          indices_(std::move(indices)),
          normals_(std::move(normals)),
          texcoords_(std::move(texcoords)) {

        if (vertices_.empty()) {
            throw std::invalid_argument(
                "TriangleMesh requires vertices"
            );
        }

        if (indices_.empty() || indices_.size() % 3 != 0) {
            throw std::invalid_argument(
                "TriangleMesh indices must contain complete triangles"
            );
        }

        if (!normals_.empty() && normals_.size() != vertices_.size()) {
            throw std::invalid_argument(
                "TriangleMesh normals must match the vertex count"
            );
        }

        if (!texcoords_.empty() && texcoords_.size() != vertices_.size()) {
            throw std::invalid_argument(
                "TriangleMesh texture coordinates must match the vertex count"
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

        // Generate smooth vertex normals if none were provided.
        if (normals_.empty()) {
            std::cout << "Generate smooth vertex normals\n";
            generateVertexNormals();
        }

        buildBVH();
    }

    [[nodiscard]] auto vertices() const noexcept -> const std::vector<Vec3<T>>& {
        return vertices_;
    }

    [[nodiscard]] auto indices() const noexcept
        -> const std::vector<std::uint32_t>& {
        return indices_;
    }

    [[nodiscard]] auto normals() const noexcept -> const std::vector<Vec3<T>>& {
        return normals_;
    }

    [[nodiscard]] auto texcoords() const noexcept -> const std::vector<Vec2<T>>& {
        return texcoords_;
    }

    [[nodiscard]] auto hasNormals() const noexcept -> bool {
        return !normals_.empty();
    }

    [[nodiscard]] auto hasTexcoords() const noexcept -> bool {
        return !texcoords_.empty();
    }

    [[nodiscard]] auto triangleCount() const noexcept -> std::size_t {
        return indices_.size() / 3;
    }

    [[nodiscard]] auto bounds() const -> Bounds3<T> override {
        return bounds_;
    }

    [[nodiscard]] auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool override {
        if (!ray.isValid() || nodes_.empty()) {
            return false;
        }

        T closest = std::min(
            ray.max_distance,
            intersection.distance
        );

        bool hit = false;

        intersectNode(
            0,
            ray,
            closest,
            intersection,
            hit
        );

        return hit;
    }

private:
    //--------------------------------------------------------------------------
    // Triangle data
    //--------------------------------------------------------------------------

    [[nodiscard]] auto triangleBounds(
        std::size_t triangle_index
    ) const -> Bounds3<T> {
        const std::size_t index_offset = triangle_index * 3;

        const Vec3<T>& a = vertices_[indices_[index_offset]];
        const Vec3<T>& b = vertices_[indices_[index_offset + 1]];
        const Vec3<T>& c = vertices_[indices_[index_offset + 2]];

        Bounds3<T> bounds;
        bounds.expand(a);
        bounds.expand(b);
        bounds.expand(c);

        return bounds;
    }

    [[nodiscard]] auto triangleCentroid(
        std::size_t triangle_index
    ) const -> Vec3<T> {
        const std::size_t index_offset = triangle_index * 3;

        const Vec3<T>& a = vertices_[indices_[index_offset]];
        const Vec3<T>& b = vertices_[indices_[index_offset + 1]];
        const Vec3<T>& c = vertices_[indices_[index_offset + 2]];

        return (a + b + c) / T{3};
    }

    //--------------------------------------------------------------------------
    // BVH construction
    //--------------------------------------------------------------------------

    void buildBVH() {
        const std::size_t count = triangleCount();

        triangle_data_.resize(count);
        triangle_order_.resize(count);

        std::iota(
            triangle_order_.begin(),
            triangle_order_.end(),
            std::size_t{0}
        );

        for (std::size_t i = 0; i < count; ++i) {
            triangle_data_[i].bounds = triangleBounds(i);
            triangle_data_[i].centroid = triangleCentroid(i);
        }

        nodes_.clear();
        nodes_.reserve(count * 2);

        buildNode(0, count);
    }

    [[nodiscard]] auto buildNode(
        std::size_t first,
        std::size_t count
    ) -> std::size_t {
        const std::size_t node_index = nodes_.size();
        nodes_.emplace_back();

        Bounds3<T> bounds;
        Bounds3<T> centroid_bounds;

        for (std::size_t i = first; i < first + count; ++i) {
            const std::size_t triangle_index = triangle_order_[i];
            const TriangleData& triangle = triangle_data_[triangle_index];

            bounds.expand(triangle.bounds);
            centroid_bounds.expand(triangle.centroid);
        }

        nodes_[node_index].bounds = bounds;

        if (count <= max_leaf_size_) {
            makeLeaf(node_index, first, count);
            return node_index;
        }

        const Vec3<T> extent = centroid_bounds.extent();

        std::size_t axis = 0;

        if (extent.y > extent.x) {
            axis = 1;
        }

        if (extent.z > extent[axis]) {
            axis = 2;
        }

        const std::size_t middle = first + count / 2;

        std::nth_element(
            triangle_order_.begin() + static_cast<std::ptrdiff_t>(first),
            triangle_order_.begin() + static_cast<std::ptrdiff_t>(middle),
            triangle_order_.begin() + static_cast<std::ptrdiff_t>(first + count),
            [&](std::size_t a, std::size_t b) {
                return triangle_data_[a].centroid[axis] <
                       triangle_data_[b].centroid[axis];
            }
        );

        const std::size_t left = buildNode(
            first,
            middle - first
        );

        const std::size_t right = buildNode(
            middle,
            first + count - middle
        );

        nodes_[node_index].left = left;
        nodes_[node_index].right = right;

        return node_index;
    }

    void makeLeaf(
        std::size_t node_index,
        std::size_t first,
        std::size_t count
    ) {
        nodes_[node_index].first = first;
        nodes_[node_index].count = count;
    }

    //--------------------------------------------------------------------------
    // BVH traversal
    //--------------------------------------------------------------------------

    void intersectNode(
        std::size_t node_index,
        const Ray<T>& ray,
        T& closest,
        Intersection<T>& intersection,
        bool& hit
    ) const {
        const BVHNode& node = nodes_[node_index];

        Ray<T> clipped_ray = ray;
        clipped_ray.max_distance = closest;

        T node_near{};
        T node_far{};

        if (!node.bounds.intersects(
            clipped_ray,
            node_near,
            node_far
        )) {
            return;
        }

        if (node.isLeaf()) {
            intersectLeaf(
                node,
                ray,
                closest,
                intersection,
                hit
            );

            return;
        }

        T left_near{};
        T left_far{};
        T right_near{};
        T right_far{};

        const bool hit_left = nodes_[node.left].bounds.intersects(
            clipped_ray,
            left_near,
            left_far
        );

        const bool hit_right = nodes_[node.right].bounds.intersects(
            clipped_ray,
            right_near,
            right_far
        );

        if (hit_left && hit_right) {
            if (left_near <= right_near) {
                intersectNode(
                    node.left,
                    ray,
                    closest,
                    intersection,
                    hit
                );

                intersectNode(
                    node.right,
                    ray,
                    closest,
                    intersection,
                    hit
                );
            } else {
                intersectNode(
                    node.right,
                    ray,
                    closest,
                    intersection,
                    hit
                );

                intersectNode(
                    node.left,
                    ray,
                    closest,
                    intersection,
                    hit
                );
            }
        } else if (hit_left) {
            intersectNode(
                node.left,
                ray,
                closest,
                intersection,
                hit
            );
        } else if (hit_right) {
            intersectNode(
                node.right,
                ray,
                closest,
                intersection,
                hit
            );
        }
    }

    void intersectLeaf(
        const BVHNode& node,
        const Ray<T>& ray,
        T& closest,
        Intersection<T>& intersection,
        bool& hit
    ) const {
        for (std::size_t i = node.first; i < node.first + node.count; ++i) {
            const std::size_t triangle_index = triangle_order_[i];

            if (intersectTriangle(
                triangle_index,
                ray,
                closest,
                intersection
            )) {
                hit = true;
            }
        }
    }

    //--------------------------------------------------------------------------
    // Triangle intersection
    //--------------------------------------------------------------------------

    [[nodiscard]] auto intersectTriangle(
        std::size_t triangle_index,
        const Ray<T>& ray,
        T& closest,
        Intersection<T>& intersection
    ) const -> bool {
        const std::size_t index_offset = triangle_index * 3;

        const std::uint32_t index_a = indices_[index_offset];
        const std::uint32_t index_b = indices_[index_offset + 1];
        const std::uint32_t index_c = indices_[index_offset + 2];

        const Vec3<T>& a = vertices_[index_a];
        const Vec3<T>& b = vertices_[index_b];
        const Vec3<T>& c = vertices_[index_c];

        const Vec3<T> edge_1 = b - a;
        const Vec3<T> edge_2 = c - a;

        const Vec3<T> p = ray.direction.cross(edge_2);
        const T determinant = edge_1.dot(p);

        constexpr T epsilon =
            T{32} * std::numeric_limits<T>::epsilon();

        if (std::abs(determinant) <= epsilon) {
            return false;
        }

        const T inverse_determinant = T{1} / determinant;
        const Vec3<T> t = ray.origin - a;

        const T u = t.dot(p) * inverse_determinant;

        if (u < T{} || u > T{1}) {
            return false;
        }

        const Vec3<T> q = t.cross(edge_1);
        const T v = ray.direction.dot(q) * inverse_determinant;

        if (v < T{} || u + v > T{1}) {
            return false;
        }

        const T distance = edge_2.dot(q) * inverse_determinant;

        if (distance < ray.min_distance || distance > closest) {
            return false;
        }

        const Vec3<T> geometric_normal =
            edge_1.cross(edge_2).normalized();

        if (geometric_normal.squaredLength() == T{}) {
            return false;
        }

        const T w = T{1} - u - v;

        // Interpolate vertex normals.
        Vec3<T> shading_normal = geometric_normal;

        if (!normals_.empty()) {
            shading_normal = (
                normals_[index_a] * w +
                normals_[index_b] * u +
                normals_[index_c] * v
            ).normalized();

            // Fall back to the geometric normal if the
            // interpolated normal is degenerate.
            if (shading_normal.squaredLength() == T{}) {
                shading_normal = geometric_normal;
            }
        }

        closest = distance;

        intersection.distance = distance;
        intersection.position = ray.at(distance);

        intersection.barycentric = {w, u, v};

        intersection.primitive_index =
            static_cast<std::uint32_t>(triangle_index);

        intersection.has_shading_normal = !normals_.empty();

        // Interpolate texture coordinates.
        intersection.has_texcoord = !texcoords_.empty();

        if (intersection.has_texcoord) {
            intersection.texcoord =
                texcoords_[index_a] * w +
                texcoords_[index_b] * u +
                texcoords_[index_c] * v;
        }

        intersection.setFaceNormal(
            ray.direction,
            geometric_normal,
            shading_normal
        );

        return true;
    }

private:
    std::vector<Vec3<T>> vertices_;
    std::vector<std::uint32_t> indices_;

    std::vector<Vec3<T>> normals_;
    std::vector<Vec2<T>> texcoords_;

    Bounds3<T> bounds_;

    std::vector<TriangleData> triangle_data_;
    std::vector<std::size_t> triangle_order_;
    std::vector<BVHNode> nodes_;

    void generateVertexNormals() {
        normals_.assign(vertices_.size(), Vec3<T>{});

        // Accumulate unnormalized face normals.
        // Their lengths represent twice the triangle areas, giving
        // larger triangles proportionally more influence.
        for (std::size_t i = 0; i < indices_.size(); i += 3) {
            const std::uint32_t index_a = indices_[i];
            const std::uint32_t index_b = indices_[i + 1];
            const std::uint32_t index_c = indices_[i + 2];

            const Vec3<T>& a = vertices_[index_a];
            const Vec3<T>& b = vertices_[index_b];
            const Vec3<T>& c = vertices_[index_c];

            const Vec3<T> face_normal =
                (b - a).cross(c - a);

            if (face_normal.squaredLength() == T{}) {
                continue;
            }

            normals_[index_a] += face_normal;
            normals_[index_b] += face_normal;
            normals_[index_c] += face_normal;
        }

        // Normalize the accumulated vertex normals.
        for (Vec3<T>& normal : normals_) {
            normal = normal.normalized();
        }
    }
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using TriangleMeshf = TriangleMesh<float>;
using TriangleMeshd = TriangleMesh<double>;

} // namespace Grain::Raytracing
