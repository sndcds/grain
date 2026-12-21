#pragma once

#include <grain/Raytracing/SolidGeometry.hpp>
#include <grain/Raytracing/RayMarcher.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Grain::Raytracing {

enum class SdfBlendOperation {
    Union,
    SmoothUnion
};

template <ScalarType T>
class SdfGroup final : public SolidGeometry<T> {
public:
    using Solid = std::shared_ptr<const SolidGeometry<T>>;

    struct Component {
        Solid solid;
        SdfBlendOperation operation = SdfBlendOperation::Union;
        T smoothness{};
    };

    explicit SdfGroup(
        const RayMarchSettings<T>& settings = {}
    ) noexcept
        : marcher_(settings) {
    }

    //--------------------------------------------------------------------------
    // Components
    //--------------------------------------------------------------------------

    void add(
        Solid solid,
        SdfBlendOperation operation = SdfBlendOperation::Union,
        T smoothness = T{}
    ) {
        if (!solid) {
            throw std::invalid_argument(
                "SdfGroup component must not be null"
            );
        }

        if (operation == SdfBlendOperation::SmoothUnion &&
            !(smoothness > T{})) {
            throw std::invalid_argument(
                "SdfGroup smoothness must be positive"
            );
        }

        components_.push_back({
            std::move(solid),
            operation,
            smoothness
        });

        calculateBounds();
    }

    void clear() noexcept {
        components_.clear();
        bounds_ = {};
    }

    [[nodiscard]]
    auto components() const noexcept -> const std::vector<Component>& {
        return components_;
    }

    [[nodiscard]]
    auto empty() const noexcept -> bool {
        return components_.empty();
    }

    [[nodiscard]]
    auto size() const noexcept -> std::size_t {
        return components_.size();
    }

    //--------------------------------------------------------------------------
    // Ray marching settings
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto settings() const noexcept -> const RayMarchSettings<T>& {
        return marcher_.settings();
    }

    void setSettings(const RayMarchSettings<T>& settings) noexcept {
        marcher_.setSettings(settings);
    }

    //--------------------------------------------------------------------------
    // Geometry
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto bounds() const -> Bounds3<T> override {
        return bounds_;
    }

    [[nodiscard]]
    auto signedDistance(const Vec3<T>& point) const -> T override {
        if (components_.empty()) {
            return T{};
        }

        T distance = components_.front().solid->signedDistance(point);

        for (std::size_t i = 1; i < components_.size(); ++i) {
            const auto& component = components_[i];

            const T next_distance =
                component.solid->signedDistance(point);

            switch (component.operation) {
                case SdfBlendOperation::Union:
                    distance = std::min(distance, next_distance);
                    break;

                case SdfBlendOperation::SmoothUnion:
                    distance = smoothUnion(
                        distance,
                        next_distance,
                        component.smoothness
                    );
                    break;
            }
        }

        return distance;
    }

    [[nodiscard]]
    auto intersect(
        const Ray<T>& ray,
        Intersection<T>& intersection
    ) const -> bool override {
        if (components_.empty() || !bounds_.isValid()) {
            return false;
        }

        const auto distance = [this](const Vec3<T>& point) {
            return signedDistance(point);
        };

        return marcher_.intersect(
            ray,
            bounds_,
            distance,
            intersection
        );
    }

    //--------------------------------------------------------------------------
    // Volume
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto volume() const -> T override {
        return volume(48);
    }

    [[nodiscard]]
    auto volume(std::size_t samples_per_axis) const -> T {
        if (samples_per_axis == 0 || !bounds_.isValid()) {
            return T{};
        }

        const Vec3<T> extent = bounds_.extent();

        if (!(extent.x > T{}) ||
            !(extent.y > T{}) ||
            !(extent.z > T{})) {
            return T{};
        }

        const T sample_count =
            static_cast<T>(samples_per_axis);

        const Vec3<T> step = extent / sample_count;
        const Vec3<T> first = bounds_.min() + step * T{0.5};

        const T cell_volume =
            step.x * step.y * step.z;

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

private:
    //--------------------------------------------------------------------------
    // SDF operations
    //--------------------------------------------------------------------------

    [[nodiscard]]
    static auto smoothUnion(
        T a,
        T b,
        T smoothness
    ) noexcept -> T {
        const T h = std::max(
            smoothness - std::abs(a - b),
            T{}
        ) / smoothness;

        return std::min(a, b) -
               h * h * smoothness * T{0.25};
    }

    //--------------------------------------------------------------------------
    // Bounds
    //--------------------------------------------------------------------------

    void calculateBounds() {
        bounds_ = {};

        T smooth_expansion{};

        for (std::size_t i = 0; i < components_.size(); ++i) {
            const auto& component = components_[i];

            bounds_.expand(component.solid->bounds());

            if (i > 0 &&
                component.operation == SdfBlendOperation::SmoothUnion) {
                smooth_expansion += component.smoothness * T{0.25};
                }
        }

        if (!bounds_.isValid() || !(smooth_expansion > T{})) {
            return;
        }

        const Vec3<T> expansion{
            smooth_expansion,
            smooth_expansion,
            smooth_expansion
        };

        bounds_ = {
            bounds_.min() - expansion,
            bounds_.max() + expansion
        };
    }

    //--------------------------------------------------------------------------
    // Data
    //--------------------------------------------------------------------------

    std::vector<Component> components_;
    RayMarcher<T> marcher_;
    Bounds3<T> bounds_;
};

using SdfGroupf = SdfGroup<float>;
using SdfGroupd = SdfGroup<double>;

} // namespace Grain::Raytracing