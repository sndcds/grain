#pragma once

#include <grain/Raytracing/CSG/CSGOperation.hpp>
#include <grain/Raytracing/SolidGeometry.hpp>
#include <grain/Raytracing/SolidSdf.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace Grain::Raytracing {

template <ScalarType T>
using SolidPtr = std::shared_ptr<const SolidGeometry<T>>;

// A Boolean combination of two closed SDF solids.
//
// Signed-distance convention: negative inside, zero on the boundary,
// positive outside. The standard min/max CSG formulas are exact for union
// and conservative (not necessarily Euclidean-exact) for intersection and
// difference near edges and corners.
template <ScalarType T>
class CSGSolid final : public SolidGeometry<T> {
public:
    CSGSolid(
        CSGOperation operation,
        SolidPtr<T> left,
        SolidPtr<T> right
    )
        : operation_(operation),
          left_(std::move(left)),
          right_(std::move(right))
    {
        if (!left_ || !right_) {
            throw std::invalid_argument("CSGSolid requires two non-null operands");
        }
        bounds_ = calculateBounds();
    }

    [[nodiscard]]
    static auto unite(SolidPtr<T> left, SolidPtr<T> right) -> SolidPtr<T> {
        return std::make_shared<CSGSolid<T>>(
            CSGOperation::Union, std::move(left), std::move(right)
        );
    }

    [[nodiscard]]
    static auto intersect(SolidPtr<T> left, SolidPtr<T> right) -> SolidPtr<T> {
        return std::make_shared<CSGSolid<T>>(
            CSGOperation::Intersection, std::move(left), std::move(right)
        );
    }

    [[nodiscard]]
    static auto subtract(SolidPtr<T> left, SolidPtr<T> right) -> SolidPtr<T> {
        return std::make_shared<CSGSolid<T>>(
            CSGOperation::Difference, std::move(left), std::move(right)
        );
    }

    [[nodiscard]] auto operation() const noexcept -> CSGOperation {
        return operation_;
    }

    [[nodiscard]] auto left() const noexcept -> const SolidPtr<T>& {
        return left_;
    }

    [[nodiscard]] auto right() const noexcept -> const SolidPtr<T>& {
        return right_;
    }

    [[nodiscard]] auto bounds() const -> Bounds3<T> override {
        return bounds_;
    }

    [[nodiscard]]
    auto signedDistance(const Vec3<T>& point) const -> T override {
        const T a = left_->signedDistance(point);
        const T b = right_->signedDistance(point);

        switch (operation_) {
            case CSGOperation::Union:
                return std::min(a, b);
            case CSGOperation::Intersection:
                return std::max(a, b);
            case CSGOperation::Difference:
                return std::max(a, -b);
        }
        return std::numeric_limits<T>::infinity();
    }

    [[nodiscard]]
    auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool override {
        T hit_t{};
        Vec3<T> hit_normal{};
        const auto distance = [this](const Vec3<T>& point) {
            return signedDistance(point);
        };

        if (!Detail::intersectSdf(
            ray, bounds_, distance, hit_t, hit_normal
        )) {
            return false;
        }

        intersection.distance = hit_t;
        intersection.position = ray.at(hit_t);
        intersection.setFaceNormal(ray.direction, hit_normal);
        return true;
    }

    // Boolean volumes generally have no closed-form expression. This method
    // estimates volume by deterministic midpoint integration over the CSG
    // bounding box. Increase samples_per_axis for a more accurate estimate.
    [[nodiscard]]
    auto volume(std::size_t samples_per_axis = 64) const -> T {
        if (samples_per_axis == 0 || !bounds_.isValid()) {
            return T{};
        }

        const Vec3<T> extent = bounds_.extent();
        if (!(extent.x > T{}) || !(extent.y > T{}) || !(extent.z > T{})) {
            return T{};
        }

        const T cell_volume =
            extent.x * extent.y * extent.z /
            static_cast<T>(samples_per_axis * samples_per_axis * samples_per_axis);
        const Vec3<T> step = extent / static_cast<T>(samples_per_axis);
        const Vec3<T> first = bounds_.min() + step * T{0.5};

        std::size_t inside_count = 0;
        for (std::size_t z = 0; z < samples_per_axis; ++z) {
            for (std::size_t y = 0; y < samples_per_axis; ++y) {
                for (std::size_t x = 0; x < samples_per_axis; ++x) {
                    const Vec3<T> point{
                        first.x + static_cast<T>(x) * step.x,
                        first.y + static_cast<T>(y) * step.y,
                        first.z + static_cast<T>(z) * step.z
                    };
                    if (signedDistance(point) <= T{}) {
                        ++inside_count;
                    }
                }
            }
        }
        return static_cast<T>(inside_count) * cell_volume;
    }

    // Satisfies SolidGeometry's scalar volume interface using the default
    // sampling resolution. Call volume(n) when a different resolution is needed.
    [[nodiscard]]
    auto volume() const -> T override {
        return volume(64);
    }

private:
    [[nodiscard]]
    auto calculateBounds() const -> Bounds3<T> {
        const Bounds3<T> a = left_->bounds();
        const Bounds3<T> b = right_->bounds();

        switch (operation_) {
            case CSGOperation::Union: {
                Bounds3<T> result = a;
                result.expand(b);
                return result;
            }
            case CSGOperation::Intersection: {
                const Vec3<T> minimum{
                    std::max(a.min().x, b.min().x),
                    std::max(a.min().y, b.min().y),
                    std::max(a.min().z, b.min().z)
                };
                const Vec3<T> maximum{
                    std::min(a.max().x, b.max().x),
                    std::min(a.max().y, b.max().y),
                    std::min(a.max().z, b.max().z)
                };
                if (
                    minimum.x > maximum.x ||
                    minimum.y > maximum.y ||
                    minimum.z > maximum.z
                ) {
                    return {};
                }
                return {minimum, maximum};
            }
            case CSGOperation::Difference:
                return a;
        }
        return {};
    }

    CSGOperation operation_;
    SolidPtr<T> left_;
    SolidPtr<T> right_;
    Bounds3<T> bounds_;
};

} // namespace Grain::Raytracing
