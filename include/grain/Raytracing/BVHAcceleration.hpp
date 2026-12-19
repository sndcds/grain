
#pragma once

#include <grain/Math/Scalar.hpp>
#include <grain/Raytracing/AccelerationStructure.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Grain::Raytracing {

template <ScalarType T>
class BVHAcceleration final : public AccelerationStructure<T> {
private:
    static constexpr std::size_t bin_count_ = 12;
    static constexpr std::size_t max_leaf_size_ = 4;

    struct Node {
        Bounds3<T> bounds{};

        std::size_t left = 0;
        std::size_t right = 0;

        std::size_t first = 0;
        std::size_t count = 0;

        [[nodiscard]]
        auto isLeaf() const noexcept -> bool {
            return count != 0;
        }
    };

    struct Bin {
        Bounds3<T> bounds{};
        std::size_t count = 0;
    };

public:
    //--------------------------------------------------------------------------
    // Construction
    //--------------------------------------------------------------------------

    BVHAcceleration() = default;


    //--------------------------------------------------------------------------
    // Building
    //--------------------------------------------------------------------------

    void build(std::vector<PrimitiveInstance<T>> instances) override {
        for (const auto& instance : instances) {
            if (!instance.geometry || !instance.material) {
                throw std::invalid_argument(
                    "BVHAcceleration requires valid geometry and material"
                );
            }

            if (!instance.world_bounds.isValid()) {
                throw std::invalid_argument(
                    "BVHAcceleration requires valid world bounds"
                );
            }
        }

        instances_ = std::move(instances);

        nodes_.clear();
        primitive_indices_.clear();

        if (instances_.empty()) {
            return;
        }

        primitive_indices_.resize(instances_.size());

        std::iota(
            primitive_indices_.begin(),
            primitive_indices_.end(),
            std::size_t{0}
        );

        nodes_.reserve(instances_.size() * 2);

        buildNode(0, primitive_indices_.size());
    }


    //--------------------------------------------------------------------------
    // Intersection
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool override {
        if (!ray.isValid() || nodes_.empty()) {
            return false;
        }

        T closest_distance = std::min(
            ray.max_distance,
            intersection.distance
        );

        bool hit = false;

        intersectNode(
            0,
            ray,
            closest_distance,
            intersection,
            hit
        );

        return hit;
    }


    //--------------------------------------------------------------------------
    // Information
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto nodeCount() const noexcept -> std::size_t {
        return nodes_.size();
    }

    [[nodiscard]]
    auto primitiveCount() const noexcept -> std::size_t {
        return instances_.size();
    }


private:
    //--------------------------------------------------------------------------
    // Build helpers
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto centroid(std::size_t primitive_index) const -> Vec3<T> {
        return instances_[primitive_index].world_bounds.center();
    }

    [[nodiscard]]
    auto binIndex(
        T position,
        T minimum,
        T maximum
    ) const -> std::size_t {
        const T extent = maximum - minimum;

        if (extent <= T{}) {
            return 0;
        }

        const T normalized = (position - minimum) / extent;

        const T scaled = normalized * static_cast<T>(bin_count_);

        return std::min(
            static_cast<std::size_t>(scaled),
            bin_count_ - 1
        );
    }

    [[nodiscard]]
    auto buildNode(
        std::size_t first,
        std::size_t count
    ) -> std::size_t {
        const std::size_t node_index = nodes_.size();

        nodes_.emplace_back();

        Bounds3<T> bounds;
        Bounds3<T> centroid_bounds;

        for (std::size_t i = first; i < first + count; ++i) {
            const std::size_t primitive_index = primitive_indices_[i];

            bounds.expand(instances_[primitive_index].world_bounds);
            centroid_bounds.expand(centroid(primitive_index));
        }

        nodes_[node_index].bounds = bounds;

        if (count <= max_leaf_size_) {
            makeLeaf(node_index, first, count);
            return node_index;
        }

        const Vec3<T> centroid_extent = centroid_bounds.extent();

        std::size_t split_axis = 0;
        T largest_extent = centroid_extent.x;

        if (centroid_extent.y > largest_extent) {
            split_axis = 1;
            largest_extent = centroid_extent.y;
        }

        if (centroid_extent.z > largest_extent) {
            split_axis = 2;
            largest_extent = centroid_extent.z;
        }

        if (largest_extent <= T{}) {
            return buildMedianChildren(
                node_index,
                first,
                count,
                split_axis
            );
        }

        const T parent_area = bounds.surfaceArea();

        if (parent_area <= T{}) {
            return buildMedianChildren(
                node_index,
                first,
                count,
                split_axis
            );
        }

        // Build bins along the selected centroid axis.
        std::vector<Bin> bins(bin_count_);

        const T centroid_min = centroid_bounds.min()[split_axis];
        const T centroid_max = centroid_bounds.max()[split_axis];

        for (std::size_t i = first; i < first + count; ++i) {
            const std::size_t primitive_index = primitive_indices_[i];

            const std::size_t bin = binIndex(
                centroid(primitive_index)[split_axis],
                centroid_min,
                centroid_max
            );

            bins[bin].bounds.expand(
                instances_[primitive_index].world_bounds
            );

            ++bins[bin].count;
        }

        // Prefix bounds and counts.
        std::vector<Bounds3<T>> left_bounds(bin_count_ - 1);
        std::vector<Bounds3<T>> right_bounds(bin_count_ - 1);

        std::vector<std::size_t> left_counts(bin_count_ - 1);
        std::vector<std::size_t> right_counts(bin_count_ - 1);

        Bounds3<T> accumulated_bounds;
        std::size_t accumulated_count = 0;

        for (std::size_t i = 0; i < bin_count_ - 1; ++i) {
            accumulated_bounds.expand(bins[i].bounds);
            accumulated_count += bins[i].count;

            left_bounds[i] = accumulated_bounds;
            left_counts[i] = accumulated_count;
        }

        // Suffix bounds and counts.
        accumulated_bounds = Bounds3<T>{};
        accumulated_count = 0;

        for (std::size_t i = bin_count_ - 1; i > 0; --i) {
            accumulated_bounds.expand(bins[i].bounds);
            accumulated_count += bins[i].count;

            right_bounds[i - 1] = accumulated_bounds;
            right_counts[i - 1] = accumulated_count;
        }

        // Find the best SAH split.
        T best_cost = static_cast<T>(count);

        std::size_t best_split = 0;
        bool found_split = false;

        for (std::size_t i = 0; i < bin_count_ - 1; ++i) {
            if (left_counts[i] == 0 || right_counts[i] == 0) {
                continue;
            }

            const T left_area = left_bounds[i].surfaceArea();
            const T right_area = right_bounds[i].surfaceArea();

            const T cost = T{1} +
                (
                    left_area * static_cast<T>(left_counts[i]) +
                    right_area * static_cast<T>(right_counts[i])
                ) / parent_area;

            if (cost < best_cost) {
                best_cost = cost;
                best_split = i;
                found_split = true;
            }
        }

        // Fall back to a median split when SAH cannot provide
        // a beneficial or non-degenerate partition.
        if (!found_split) {
            return buildMedianChildren(
                node_index,
                first,
                count,
                split_axis
            );
        }

        auto middle_iterator = std::partition(
            primitive_indices_.begin() +
                static_cast<std::ptrdiff_t>(first),

            primitive_indices_.begin() +
                static_cast<std::ptrdiff_t>(first + count),

            [&](std::size_t primitive_index) {
                const std::size_t bin = binIndex(
                    centroid(primitive_index)[split_axis],
                    centroid_min,
                    centroid_max
                );

                return bin <= best_split;
            }
        );

        const std::size_t middle = static_cast<std::size_t>(
            middle_iterator - primitive_indices_.begin()
        );

        if (middle == first || middle == first + count) {
            return buildMedianChildren(
                node_index,
                first,
                count,
                split_axis
            );
        }

        const std::size_t left_index = buildNode(
            first,
            middle - first
        );

        const std::size_t right_index = buildNode(
            middle,
            first + count - middle
        );

        nodes_[node_index].left = left_index;
        nodes_[node_index].right = right_index;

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

    [[nodiscard]]
    auto buildMedianChildren(
        std::size_t node_index,
        std::size_t first,
        std::size_t count,
        std::size_t axis
    ) -> std::size_t {
        const std::size_t middle = first + count / 2;

        std::nth_element(
            primitive_indices_.begin() +
                static_cast<std::ptrdiff_t>(first),

            primitive_indices_.begin() +
                static_cast<std::ptrdiff_t>(middle),

            primitive_indices_.begin() +
                static_cast<std::ptrdiff_t>(first + count),

            [&](std::size_t a, std::size_t b) {
                return centroid(a)[axis] < centroid(b)[axis];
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


    //--------------------------------------------------------------------------
    // Traversal
    //--------------------------------------------------------------------------

    void intersectNode(
        std::size_t node_index,
        const Ray<T>& ray,
        T& closest_distance,
        Intersection<T>& intersection,
        bool& hit
    ) const {
        const Node& node = nodes_[node_index];

        Ray<T> clipped_ray = ray;
        clipped_ray.max_distance = closest_distance;

        T node_near{};
        T node_far{};

        if (!node.bounds.intersects(
            clipped_ray,
            node_near,
            node_far
        )) {
            return;
        }

        if (node_near > closest_distance) {
            return;
        }

        if (node.isLeaf()) {
            intersectLeaf(
                node,
                ray,
                closest_distance,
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

        // Visit the nearer child first.
        if (hit_left && hit_right) {
            if (left_near <= right_near) {
                intersectNode(
                    node.left,
                    ray,
                    closest_distance,
                    intersection,
                    hit
                );

                // The second child checks its bounds again using
                // the updated closest distance.
                intersectNode(
                    node.right,
                    ray,
                    closest_distance,
                    intersection,
                    hit
                );
            } else {
                intersectNode(
                    node.right,
                    ray,
                    closest_distance,
                    intersection,
                    hit
                );

                intersectNode(
                    node.left,
                    ray,
                    closest_distance,
                    intersection,
                    hit
                );
            }
        } else if (hit_left) {
            intersectNode(
                node.left,
                ray,
                closest_distance,
                intersection,
                hit
            );
        } else if (hit_right) {
            intersectNode(
                node.right,
                ray,
                closest_distance,
                intersection,
                hit
            );
        }
    }

    void intersectLeaf(
        const Node& node,
        const Ray<T>& ray,
        T& closest_distance,
        Intersection<T>& intersection,
        bool& hit
    ) const {
        for (std::size_t i = node.first;
             i < node.first + node.count;
             ++i) {

            const std::size_t primitive_index = primitive_indices_[i];

            const PrimitiveInstance<T>& instance =
                instances_[primitive_index];

            // Transform the ray into object space.
            // Do not normalize its direction: keeping its length
            // preserves the ray parameter t under this transform.
            const Ray<T> local_ray{
                instance.world_to_object.transformPoint(ray.origin),
                instance.world_to_object.transformDirection(ray.direction),
                ray.min_distance,
                closest_distance
            };

            Intersection<T> local_intersection;

            if (!instance.geometry->intersect(
                local_ray,
                local_intersection
            )) {
                continue;
            }

            if (local_intersection.distance >= closest_distance) {
                continue;
            }

            // Transform both geometric and shading normals into world space.
            Vec3<T> world_geometric_normal;
            Vec3<T> world_shading_normal;

            if (!instance.object_to_world.transformNormal(
                local_intersection.geometric_normal,
                world_geometric_normal
            )) {
                continue;
            }

            if (!instance.object_to_world.transformNormal(
                local_intersection.shading_normal,
                world_shading_normal
            )) {
                world_shading_normal = world_geometric_normal;
            }

            closest_distance = local_intersection.distance;

            // Preserve all geometry-specific intersection information.
            // For TriangleMesh this includes:
            // - barycentric coordinates
            // - triangle index
            intersection = local_intersection;

            intersection.position = ray.at(closest_distance);
            intersection.material = instance.material.get();

            // Preserve the interpolated or analytically calculated normal.
            intersection.setFaceNormal(
                ray.direction,
                world_geometric_normal,
                world_shading_normal
            );

            hit = true;
        }
    }


private:
    std::vector<PrimitiveInstance<T>> instances_;
    std::vector<std::size_t> primitive_indices_;
    std::vector<Node> nodes_;
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using BVHAccelerationf = BVHAcceleration<float>;
using BVHAccelerationd = BVHAcceleration<double>;

} // namespace Grain::Raytracing
