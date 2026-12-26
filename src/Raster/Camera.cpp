#include <grain/Raster/Camera.hpp>

#include <cmath>
#include <cstddef>
#include <numbers>
#include <stdexcept>

namespace Grain::Raster {

namespace {

[[nodiscard]] auto isFinite(const Vec3f& value) noexcept -> bool {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

[[nodiscard]] auto isFinite(const Mat4f& matrix) noexcept -> bool {
    for (std::size_t row = 0; row < 4; ++row) {
        for (std::size_t column = 0; column < 4; ++column) {
            if (!std::isfinite(matrix(row, column))) {
                return false;
            }
        }
    }
    return true;
}

void validateMatrix(const Mat4f& matrix, const char* message) {
    if (!isFinite(matrix)) {
        throw std::invalid_argument(message);
    }
}

void validateProjection(float vertical_fov, float aspect_ratio, float near_plane, float far_plane) {
    if (!std::isfinite(vertical_fov) || !std::isfinite(aspect_ratio) || !std::isfinite(near_plane)
        || !std::isfinite(far_plane)) {
        throw std::invalid_argument("Raster::Camera projection values must be finite");
    }
    if (vertical_fov <= 0.0F || vertical_fov >= std::numbers::pi_v<float>) {
        throw std::invalid_argument("Raster::Camera vertical FOV must be between 0 and pi");
    }
    if (aspect_ratio <= 0.0F) {
        throw std::invalid_argument("Raster::Camera aspect ratio must be positive");
    }
    if (near_plane <= 0.0F || far_plane <= near_plane) {
        throw std::invalid_argument("Raster::Camera clipping planes are invalid");
    }
}

} // namespace

auto Camera::view() const -> Mat4f {
    if (!isFinite(eye) || !isFinite(target) || !isFinite(up)) {
        throw std::invalid_argument("Raster::Camera position and orientation must be finite");
    }

    const Vec3f offset = target - eye;
    if (!isFinite(offset) || offset.length() == 0.0) {
        throw std::invalid_argument("Raster::Camera eye and target must differ");
    }

    const Vec3f forward = offset.normalized();
    const Vec3f right = up.cross(forward);
    if (!isFinite(forward) || !isFinite(right) || right.length() == 0.0) {
        throw std::invalid_argument("Raster::Camera up direction must not be parallel to its view");
    }

    const Mat4f result = Mat4f::lookAtLeftHand(eye, target, up);
    validateMatrix(result, "Raster::Camera view matrix is not finite");
    return result;
}

auto Camera::projection(float aspect_ratio) const -> Mat4f {
    validateProjection(verticalFov, aspect_ratio, nearPlane, farPlane);
    const Mat4f result = Mat4f::perspectiveLeftHand(verticalFov, aspect_ratio, nearPlane, farPlane);
    validateMatrix(result, "Raster::Camera projection matrix is not finite");
    return result;
}

auto Camera::viewProjection(float aspect_ratio) const -> Mat4f {
    const Mat4f result = projection(aspect_ratio) * view();
    validateMatrix(result, "Raster::Camera view-projection matrix is not finite");
    return result;
}

} // namespace Grain::Raster
