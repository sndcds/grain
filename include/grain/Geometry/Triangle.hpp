#pragma once
#include <cstdint>

#include <grain/Math/Vec2.hpp>


namespace Grain {

template <typename T>
class Triangle {
public:
    Vec2<T> points_[3]{};

public:
    Triangle() noexcept = default;

    Triangle(
        const Vec2<T>& p1,
        const Vec2<T>& p2,
        const Vec2<T>& p3
    ) noexcept;

    [[nodiscard]] auto sideLength(std::int16_t side_index) const noexcept -> double;
    [[nodiscard]] auto perimeter() const noexcept -> double;
    [[nodiscard]] auto area() const noexcept -> double;
    [[nodiscard]] auto altitude(std::int16_t side_index) const noexcept -> double;

    [[nodiscard]] auto isDegenerate() const noexcept -> bool;
    [[nodiscard]] auto angle(std::int16_t vertex_index) const noexcept -> double;

    [[nodiscard]] auto circumcenter() const noexcept -> Vec2d;
    [[nodiscard]] auto circumradius() const noexcept -> double;

    [[nodiscard]] auto incenter() const noexcept -> Vec2d;
    [[nodiscard]] auto inradius() const noexcept -> double;

    [[nodiscard]] auto centroid() const noexcept -> Vec2<T>;

    // Positive distance offsets outward, independent of vertex winding.
    [[nodiscard]] auto offsetTriangle(double distance) const noexcept -> Triangle<T>;

    // Compatibility with the previous API.
    [[nodiscard]] auto offsettedTriangle(double distance) const noexcept -> Triangle<T> {
        return offsetTriangle(distance);
    }
};


// Standard types
using Trianglei = Triangle<int32_t>;
using Trianglel = Triangle<int64_t>;
using Trianglef = Triangle<float>;
using Triangled = Triangle<double>;

} // namespace Grain
