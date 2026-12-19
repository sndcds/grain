#pragma once

#include <grain/Math/Vec3.hpp>
#include <grain/Math/Scalar.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>

namespace Grain {

/**
 * A 4x4 transformation matrix.
 *
 * Convention:
 * - Row-major storage.
 * - Column vectors: p' = M * p.
 * - Translation occupies column 3.
 * - Transform composition is left-to-right in application order:
 *   (A * B) * p applies B first, then A.
 *
 * The camera helpers use a left-handed coordinate system:
 * +Z points forward, +X right, +Y up.
 * perspectiveLeftHand() maps depth to [0, 1].
 */
template <ScalarType T>
class Mat4 {
public:
    constexpr Mat4()
        : data_{
            T{1}, T{0}, T{0}, T{0},
            T{0}, T{1}, T{0}, T{0},
            T{0}, T{0}, T{1}, T{0},
            T{0}, T{0}, T{0}, T{1}
        }
    {
    }

    constexpr Mat4(
        T m00, T m01, T m02, T m03,
        T m10, T m11, T m12, T m13,
        T m20, T m21, T m22, T m23,
        T m30, T m31, T m32, T m33
    )
        : data_{
            m00, m01, m02, m03,
            m10, m11, m12, m13,
            m20, m21, m22, m23,
            m30, m31, m32, m33
        }
    {
    }

    [[nodiscard]] static constexpr auto identity() -> Mat4 {
        return {};
    }

    [[nodiscard]] static constexpr auto zero() -> Mat4 {
        return {
            T{0}, T{0}, T{0}, T{0},
            T{0}, T{0}, T{0}, T{0},
            T{0}, T{0}, T{0}, T{0},
            T{0}, T{0}, T{0}, T{0}
        };
    }

    [[nodiscard]] static constexpr auto translation(T x, T y, T z) -> Mat4 {
        return {
            T{1}, T{0}, T{0}, x,
            T{0}, T{1}, T{0}, y,
            T{0}, T{0}, T{1}, z,
            T{0}, T{0}, T{0}, T{1}
        };
    }

    [[nodiscard]] static constexpr auto translation(const Vec3<T>& offset) -> Mat4 {
        return translation(offset.x, offset.y, offset.z);
    }

    [[nodiscard]] static constexpr auto scaling(T x, T y, T z) -> Mat4 {
        return {
            x,    T{0}, T{0}, T{0},
            T{0}, y,    T{0}, T{0},
            T{0}, T{0}, z,    T{0},
            T{0}, T{0}, T{0}, T{1}
        };
    }

    [[nodiscard]] static constexpr auto scaling(T scale) -> Mat4 {
        return scaling(scale, scale, scale);
    }

    [[nodiscard]] static auto rotationX(T radians) -> Mat4 {
        const T c = static_cast<T>(std::cos(radians));
        const T s = static_cast<T>(std::sin(radians));

        return {
            T{1}, T{0}, T{0}, T{0},
            T{0}, c,    -s,   T{0},
            T{0}, s,     c,   T{0},
            T{0}, T{0}, T{0}, T{1}
        };
    }

    [[nodiscard]] static auto rotationY(T radians) -> Mat4 {
        const T c = static_cast<T>(std::cos(radians));
        const T s = static_cast<T>(std::sin(radians));

        return {
             c,   T{0}, s,    T{0},
            T{0}, T{1}, T{0}, T{0},
            -s,   T{0}, c,    T{0},
            T{0}, T{0}, T{0}, T{1}
        };
    }

    [[nodiscard]] static auto rotationZ(T radians) -> Mat4 {
        const T c = static_cast<T>(std::cos(radians));
        const T s = static_cast<T>(std::sin(radians));

        return {
            c,    -s,   T{0}, T{0},
            s,     c,   T{0}, T{0},
            T{0}, T{0}, T{1}, T{0},
            T{0}, T{0}, T{0}, T{1}
        };
    }

    [[nodiscard]] static auto rotation(T radians, const Vec3<T>& axis) -> Mat4 {
        const Vec3<T> n = axis.normalized();
        if (n.squaredLength() == T{0}) {
            return identity();
        }

        const T c = static_cast<T>(std::cos(radians));
        const T s = static_cast<T>(std::sin(radians));
        const T t = T{1} - c;

        const T xx = n.x * n.x;
        const T yy = n.y * n.y;
        const T zz = n.z * n.z;
        const T xy = n.x * n.y;
        const T xz = n.x * n.z;
        const T yz = n.y * n.z;

        return {
            t * xx + c,     t * xy - s * n.z, t * xz + s * n.y, T{0},
            t * xy + s * n.z, t * yy + c,     t * yz - s * n.x, T{0},
            t * xz - s * n.y, t * yz + s * n.x, t * zz + c,     T{0},
            T{0}, T{0}, T{0}, T{1}
        };
    }

    [[nodiscard]] static auto rotationDegrees(T degrees, const Vec3<T>& axis) -> Mat4 {
        return rotation(degrees * std::numbers::pi_v<T> / T{180}, axis);
    }

    [[nodiscard]] static auto rotationXDegrees(T degrees) -> Mat4 {
        return rotationDegrees(degrees, Vec3<T>{T{1}, T{}, T{}});
    }

    [[nodiscard]] static auto rotationYDegrees(T degrees) -> Mat4 {
        return rotationDegrees(degrees, Vec3<T>{T{}, T{1}, T{}});
    }

    [[nodiscard]] static auto rotationZDegrees(T degrees) -> Mat4 {
        return rotationDegrees(degrees, Vec3<T>{T{}, T{}, T{1}});
    }

    /**
     * Maps two points on a virtual trackball to a rotation matrix.
     * Coordinates are expected in a centered, normalized viewport space.
     */
    [[nodiscard]] static auto trackball(
        T from_x, T from_y,
        T to_x, T to_y,
        T radius = T{1}
    ) -> Mat4 {
        if (radius <= T{0}) {
            return identity();
        }

        const auto project = [radius](T x, T y) -> Vec3<T> {
            x /= radius;
            y /= radius;
            const T d = x * x + y * y;

            if (d <= T{0.5}) {
                return {x, y, static_cast<T>(std::sqrt(T{1} - d))};
            }

            const T z = T{0.5} / static_cast<T>(std::sqrt(d));
            return {x, y, z};
        };

        const Vec3<T> a = project(from_x, from_y).normalized();
        const Vec3<T> b = project(to_x, to_y).normalized();
        const Vec3<T> axis = a.cross(b);
        const T axis_length = static_cast<T>(axis.length());

        if (axis_length <= std::numeric_limits<T>::epsilon()) {
            return identity();
        }

        const T cosine = std::clamp(a.dot(b), T{-1}, T{1});
        const T angle = static_cast<T>(std::acos(cosine));
        return rotation(angle, axis);
    }

    [[nodiscard]] static auto lookAtLeftHand(
        const Vec3<T>& eye,
        const Vec3<T>& target,
        const Vec3<T>& up
    ) -> Mat4 {
        const Vec3<T> forward = (target - eye).normalized();
        const Vec3<T> right = up.cross(forward).normalized();
        const Vec3<T> corrected_up = forward.cross(right);

        return {
            right.x,       right.y,       right.z,       -right.dot(eye),
            corrected_up.x, corrected_up.y, corrected_up.z, -corrected_up.dot(eye),
            forward.x,     forward.y,     forward.z,     -forward.dot(eye),
            T{0},          T{0},          T{0},          T{1}
        };
    }

    [[nodiscard]] static auto perspectiveLeftHand(
        T vertical_fov_radians,
        T aspect_ratio,
        T near_plane,
        T far_plane
    ) -> Mat4 {
        if (aspect_ratio <= T{0} ||
            near_plane <= T{0} ||
            far_plane <= near_plane ||
            vertical_fov_radians <= T{0} ||
            vertical_fov_radians >= std::numbers::pi_v<T>) {
            return zero();
        }

        const T y_scale = T{1} /
            static_cast<T>(std::tan(vertical_fov_radians / T{2}));
        const T x_scale = y_scale / aspect_ratio;
        const T depth = far_plane / (far_plane - near_plane);

        return {
            x_scale, T{0},  T{0},                  T{0},
            T{0},    y_scale, T{0},                T{0},
            T{0},    T{0},  depth,                  -near_plane * depth,
            T{0},    T{0},  T{1},                   T{0}
        };
    }

    [[nodiscard]] static auto perspectiveLeftHandDegrees(
        T vertical_fov_degrees,
        T aspect_ratio,
        T near_plane,
        T far_plane
    ) -> Mat4 {
        return perspectiveLeftHand(
            vertical_fov_degrees * std::numbers::pi_v<T> / T{180},
            aspect_ratio,
            near_plane,
            far_plane
        );
    }

    [[nodiscard]] static auto orthoLeftHand(
        T left, T right,
        T bottom, T top,
        T near_plane, T far_plane
    ) -> Mat4 {
        if (right == left || top == bottom || far_plane == near_plane) {
            return zero();
        }

        const T width = right - left;
        const T height = top - bottom;
        const T depth = far_plane - near_plane;

        return {
            T{2} / width, T{0},          T{0},          -(right + left) / width,
            T{0},         T{2} / height, T{0},          -(top + bottom) / height,
            T{0},         T{0},          T{1} / depth,  -near_plane / depth,
            T{0},         T{0},          T{0},          T{1}
        };
    }

    constexpr auto operator()(std::size_t row, std::size_t column) -> T& {
        return data_[row * 4 + column];
    }

    constexpr auto operator()(std::size_t row, std::size_t column) const -> T {
        return data_[row * 4 + column];
    }

    [[nodiscard]] constexpr auto data() -> T* {
        return data_.data();
    }

    [[nodiscard]] constexpr auto data() const -> const T* {
        return data_.data();
    }

    [[nodiscard]] constexpr auto operator==(const Mat4&) const -> bool = default;

    [[nodiscard]] constexpr auto operator*(const Mat4& other) const -> Mat4 {
        Mat4 result = zero();

        for (std::size_t row = 0; row < 4; ++row) {
            for (std::size_t column = 0; column < 4; ++column) {
                for (std::size_t k = 0; k < 4; ++k) {
                    result(row, column) += (*this)(row, k) * other(k, column);
                }
            }
        }

        return result;
    }

    constexpr auto operator*=(const Mat4& other) -> Mat4& {
        *this = *this * other;
        return *this;
    }

    constexpr void setIdentity() {
        *this = identity();
    }

    constexpr void setZero() {
        *this = zero();
    }

    constexpr void transpose() {
        for (std::size_t row = 0; row < 4; ++row) {
            for (std::size_t column = row + 1; column < 4; ++column) {
                std::swap((*this)(row, column), (*this)(column, row));
            }
        }
    }

    [[nodiscard]] constexpr auto transposed() const -> Mat4 {
        Mat4 result = *this;
        result.transpose();
        return result;
    }

    constexpr void translateX(T value) {
        translate(value, T{0}, T{0});
    }

    constexpr void translateY(T value) {
        translate(T{0}, value, T{0});
    }

    constexpr void translateZ(T value) {
        translate(T{0}, T{0}, value);
    }

    constexpr void translate(T x, T y, T z) {
        *this *= translation(x, y, z);
    }

    constexpr void translate(const Vec3<T>& offset) {
        translate(offset.x, offset.y, offset.z);
    }

    constexpr void scale(T x, T y, T z) {
        *this *= scaling(x, y, z);
    }

    constexpr void scale(T factor) {
        scale(factor, factor, factor);
    }

    constexpr void scaleX(T factor) {
        scale(factor, T{1}, T{1});
    }

    constexpr void scaleY(T factor) {
        scale(T{1}, factor, T{1});
    }

    constexpr void scaleZ(T factor) {
        scale(T{1}, T{1}, factor);
    }

    void rotateX(T radians) {
        *this *= rotationX(radians);
    }

    void rotateY(T radians) {
        *this *= rotationY(radians);
    }

    void rotateZ(T radians) {
        *this *= rotationZ(radians);
    }

    void rotate(T radians, const Vec3<T>& axis) {
        *this *= rotation(radians, axis);
    }

    void rotate(T radians, T axis_x, T axis_y, T axis_z) {
        rotate(radians, Vec3<T>{axis_x, axis_y, axis_z});
    }

    [[nodiscard]] constexpr auto transformPoint(const Vec3<T>& point) const -> Vec3<T> {
        const T x = (*this)(0, 0) * point.x +
                    (*this)(0, 1) * point.y +
                    (*this)(0, 2) * point.z + (*this)(0, 3);
        const T y = (*this)(1, 0) * point.x +
                    (*this)(1, 1) * point.y +
                    (*this)(1, 2) * point.z + (*this)(1, 3);
        const T z = (*this)(2, 0) * point.x +
                    (*this)(2, 1) * point.y +
                    (*this)(2, 2) * point.z + (*this)(2, 3);
        const T w = (*this)(3, 0) * point.x +
                    (*this)(3, 1) * point.y +
                    (*this)(3, 2) * point.z + (*this)(3, 3);

        if (w == T{0} || w == T{1}) {
            return {x, y, z};
        }

        return {x / w, y / w, z / w};
    }

    [[nodiscard]] constexpr auto transformDirection(const Vec3<T>& direction) const -> Vec3<T> {
        return {
            (*this)(0, 0) * direction.x +
            (*this)(0, 1) * direction.y +
            (*this)(0, 2) * direction.z,

            (*this)(1, 0) * direction.x +
            (*this)(1, 1) * direction.y +
            (*this)(1, 2) * direction.z,

            (*this)(2, 0) * direction.x +
            (*this)(2, 1) * direction.y +
            (*this)(2, 2) * direction.z
        };
    }

    /**
     * Transforms a surface normal with the inverse-transpose of the upper-left
     * 3x3 matrix. Returns false if that matrix is singular.
     */
    [[nodiscard]] auto transformNormal(
        const Vec3<T>& normal,
        Vec3<T>& result,
        T epsilon = std::numeric_limits<T>::epsilon() * T{16}
    ) const -> bool {
        const T a = (*this)(0, 0), b = (*this)(0, 1), c = (*this)(0, 2);
        const T d = (*this)(1, 0), e = (*this)(1, 1), f = (*this)(1, 2);
        const T g = (*this)(2, 0), h = (*this)(2, 1), i = (*this)(2, 2);

        const T determinant =
            a * (e * i - f * h) -
            b * (d * i - f * g) +
            c * (d * h - e * g);

        if (std::abs(determinant) <= epsilon) {
            return false;
        }

        const T inv_det = T{1} / determinant;

        // inverse-transpose multiplied by the input normal
        result = {
            ((e * i - f * h) * normal.x +
             (f * g - d * i) * normal.y +
             (d * h - e * g) * normal.z) * inv_det,

            ((c * h - b * i) * normal.x +
             (a * i - c * g) * normal.y +
             (b * g - a * h) * normal.z) * inv_det,

            ((b * f - c * e) * normal.x +
             (c * d - a * f) * normal.y +
             (a * e - b * d) * normal.z) * inv_det
        };

        result.normalize();
        return true;
    }

    [[nodiscard]] auto transformedNormal(const Vec3<T>& normal) const -> Vec3<T> {
        Vec3<T> result{};
        if (!transformNormal(normal, result)) {
            return {};
        }
        return result;
    }

    [[nodiscard]] constexpr auto determinant() const -> T {
        T matrix[4][4]{};
        for (std::size_t row = 0; row < 4; ++row) {
            for (std::size_t column = 0; column < 4; ++column) {
                matrix[row][column] = (*this)(row, column);
            }
        }

        T det = T{1};
        int sign = 1;

        for (std::size_t column = 0; column < 4; ++column) {
            std::size_t pivot = column;
            for (std::size_t row = column + 1; row < 4; ++row) {
                if (std::abs(matrix[row][column]) > std::abs(matrix[pivot][column])) {
                    pivot = row;
                }
            }

            if (matrix[pivot][column] == T{0}) {
                return T{0};
            }

            if (pivot != column) {
                for (std::size_t k = 0; k < 4; ++k) {
                    std::swap(matrix[pivot][k], matrix[column][k]);
                }
                sign = -sign;
            }

            const T pivot_value = matrix[column][column];
            det *= pivot_value;

            for (std::size_t row = column + 1; row < 4; ++row) {
                const T factor = matrix[row][column] / pivot_value;
                for (std::size_t k = column + 1; k < 4; ++k) {
                    matrix[row][k] -= factor * matrix[column][k];
                }
            }
        }

        return sign < 0 ? -det : det;
    }

    [[nodiscard]] constexpr auto cofactor(std::size_t row, std::size_t column) const -> T {
        T minor[3][3]{};
        std::size_t minor_row = 0;

        for (std::size_t source_row = 0; source_row < 4; ++source_row) {
            if (source_row == row) {
                continue;
            }

            std::size_t minor_column = 0;
            for (std::size_t source_column = 0; source_column < 4; ++source_column) {
                if (source_column == column) {
                    continue;
                }

                minor[minor_row][minor_column] = (*this)(source_row, source_column);
                ++minor_column;
            }
            ++minor_row;
        }

        const T minor_det =
            minor[0][0] * (minor[1][1] * minor[2][2] - minor[1][2] * minor[2][1]) -
            minor[0][1] * (minor[1][0] * minor[2][2] - minor[1][2] * minor[2][0]) +
            minor[0][2] * (minor[1][0] * minor[2][1] - minor[1][1] * minor[2][0]);

        return ((row + column) % 2 == 0) ? minor_det : -minor_det;
    }

    [[nodiscard]] constexpr auto coFactor(std::size_t row, std::size_t column) const -> T {
        return cofactor(row, column);
    }

    [[nodiscard]] auto inverted(
        Mat4& result,
        T epsilon = std::numeric_limits<T>::epsilon() * T{16}
    ) const -> bool {
        T augmented[4][8]{};

        for (std::size_t row = 0; row < 4; ++row) {
            for (std::size_t column = 0; column < 4; ++column) {
                augmented[row][column] = (*this)(row, column);
            }
            augmented[row][row + 4] = T{1};
        }

        for (std::size_t column = 0; column < 4; ++column) {
            std::size_t pivot = column;
            for (std::size_t row = column + 1; row < 4; ++row) {
                if (std::abs(augmented[row][column]) > std::abs(augmented[pivot][column])) {
                    pivot = row;
                }
            }

            if (std::abs(augmented[pivot][column]) <= epsilon) {
                return false;
            }

            if (pivot != column) {
                for (std::size_t k = 0; k < 8; ++k) {
                    std::swap(augmented[pivot][k], augmented[column][k]);
                }
            }

            const T pivot_value = augmented[column][column];
            for (std::size_t k = 0; k < 8; ++k) {
                augmented[column][k] /= pivot_value;
            }

            for (std::size_t row = 0; row < 4; ++row) {
                if (row == column) {
                    continue;
                }

                const T factor = augmented[row][column];
                for (std::size_t k = 0; k < 8; ++k) {
                    augmented[row][k] -= factor * augmented[column][k];
                }
            }
        }

        Mat4 candidate = zero();
        for (std::size_t row = 0; row < 4; ++row) {
            for (std::size_t column = 0; column < 4; ++column) {
                candidate(row, column) = augmented[row][column + 4];
            }
        }

        result = candidate;
        return true;
    }

    auto invert(T epsilon = std::numeric_limits<T>::epsilon() * T{16}) -> bool {
        Mat4 result;
        if (!inverted(result, epsilon)) {
            return false;
        }
        *this = result;
        return true;
    }

private:
    std::array<T, 16> data_{};
};

using Mat4f = Mat4<float>;
using Mat4d = Mat4<double>;

} // namespace Grain
