
#pragma once

#include <grain/Math/Scalar.hpp>
#include <grain/Math/Vec3.hpp>

#include <grain/Raytracing/Ray.hpp>

#include <cmath>
#include <numbers>
#include <stdexcept>

namespace Grain::Raytracing {

template <ScalarType T>
class Camera {
public:
    //--------------------------------------------------------------------------
    // Construction
    //--------------------------------------------------------------------------

    Camera() {
        updateBasis();
    }

    Camera(
        const Vec3<T>& position,
        const Vec3<T>& target,
        const Vec3<T>& up,
        T vertical_fov = std::numbers::pi_v<T> / T{3},
        T aspect_ratio = T{1}
    )
        : position_(position),
          target_(target),
          world_up_(up),
          vertical_fov_(vertical_fov),
          aspect_ratio_(aspect_ratio) {

        validateProjection();
        updateBasis();
    }


    //--------------------------------------------------------------------------
    // Position and orientation
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto position() const noexcept -> const Vec3<T>& {
        return position_;
    }

    [[nodiscard]]
    auto target() const noexcept -> const Vec3<T>& {
        return target_;
    }

    [[nodiscard]]
    auto forward() const noexcept -> const Vec3<T>& {
        return forward_;
    }

    [[nodiscard]]
    auto right() const noexcept -> const Vec3<T>& {
        return right_;
    }

    [[nodiscard]]
    auto up() const noexcept -> const Vec3<T>& {
        return up_;
    }

    void setPosition(const Vec3<T>& position) {
        position_ = position;
        updateBasis();
    }

    void setTarget(const Vec3<T>& target) {
        target_ = target;
        updateBasis();
    }

    void lookAt(
        const Vec3<T>& position,
        const Vec3<T>& target,
        const Vec3<T>& up
    ) {
        position_ = position;
        target_ = target;
        world_up_ = up;

        updateBasis();
    }


    //--------------------------------------------------------------------------
    // Projection
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto verticalFov() const noexcept -> T {
        return vertical_fov_;
    }

    [[nodiscard]]
    auto aspectRatio() const noexcept -> T {
        return aspect_ratio_;
    }

    [[nodiscard]]
    auto nearPlane() const noexcept -> T {
        return near_plane_;
    }

    [[nodiscard]]
    auto farPlane() const noexcept -> T {
        return far_plane_;
    }

    void setVerticalFov(T radians) {
        vertical_fov_ = radians;
        validateProjection();
    }

    void setAspectRatio(T aspect_ratio) {
        aspect_ratio_ = aspect_ratio;
        validateProjection();
    }

    void setClippingPlanes(T near_plane, T far_plane) {
        near_plane_ = near_plane;
        far_plane_ = far_plane;
        validateProjection();
    }


    //--------------------------------------------------------------------------
    // Ray generation
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto generateRay(T ndc_x, T ndc_y) const -> Ray<T> {
        const T half_height = static_cast<T>(
            std::tan(vertical_fov_ / T{2})
        );

        const T half_width = half_height * aspect_ratio_;

        const Vec3<T> direction = (
            forward_ +
            right_ * (ndc_x * half_width) +
            up_ * (ndc_y * half_height)
        ).normalized();

        return {
            position_,
            direction,
            near_plane_,
            far_plane_
        };
    }

private:
    //--------------------------------------------------------------------------
    // Basis construction
    //--------------------------------------------------------------------------

    void updateBasis() {
        forward_ = (target_ - position_).normalized();

        if (forward_.squaredLength() == T{}) {
            throw std::invalid_argument(
                "Camera position and target must differ"
            );
        }

        right_ = world_up_.cross(forward_).normalized();

        if (right_.squaredLength() == T{}) {
            throw std::invalid_argument(
                "Camera up direction must not be parallel to its viewing direction"
            );
        }

        up_ = forward_.cross(right_).normalized();
    }


    //--------------------------------------------------------------------------
    // Validation
    //--------------------------------------------------------------------------

    void validateProjection() const {
        if (
            vertical_fov_ <= T{} ||
            vertical_fov_ >= std::numbers::pi_v<T>
        ) {
            throw std::invalid_argument(
                "Camera vertical field of view must be between 0 and pi"
            );
        }

        if (aspect_ratio_ <= T{}) {
            throw std::invalid_argument(
                "Camera aspect ratio must be positive"
            );
        }

        if (
            near_plane_ <= T{} ||
            far_plane_ <= near_plane_
        ) {
            throw std::invalid_argument(
                "Camera clipping planes are invalid"
            );
        }
    }


    //--------------------------------------------------------------------------
    // Data
    //--------------------------------------------------------------------------

    Vec3<T> position_{T{}, T{}, T{}};
    Vec3<T> target_{T{}, T{}, T{1}};
    Vec3<T> world_up_{T{}, T{1}, T{}};

    Vec3<T> forward_{};
    Vec3<T> right_{};
    Vec3<T> up_{};

    T vertical_fov_ = std::numbers::pi_v<T> / T{3};
    T aspect_ratio_ = T{1};

    T near_plane_ = T{0.001};
    T far_plane_ = T{10000};
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using Cameraf = Camera<float>;
using Camerad = Camera<double>;

} // namespace Grain::Raytracing
