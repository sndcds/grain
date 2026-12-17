
/*
    GrTriangle.cpp

    Created by Roald Christesen on 16.01.18.
    Copyright (C) 2025 Roald Christesen. All rights reserved.

    This file is part of GrainLib, see https://grain.one
*/

#include "Grain.hpp"
#include "GrTriangle.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>


namespace Grain {


template <typename T>
Triangle<T>::Triangle(
    const Vec2<T>& p1,
    const Vec2<T>& p2,
    const Vec2<T>& p3
) noexcept {
    points_[0] = p1;
    points_[1] = p2;
    points_[2] = p3;
}


template <typename T>
auto Triangle<T>::sideLength(std::int16_t side_index) const noexcept -> double {
    if (side_index < 0 || side_index > 2) {
        return 0.0;
    }

    const auto next_index = (side_index + 1) % 3;

    return points_[side_index].distance(points_[next_index]);
}


template <typename T>
auto Triangle<T>::perimeter() const noexcept -> double {
    return
        sideLength(0) +
        sideLength(1) +
        sideLength(2);
}


template <typename T>
auto Triangle<T>::area() const noexcept -> double {
    const double x1 = static_cast<double>(points_[0].x);
    const double y1 = static_cast<double>(points_[0].y);

    const double x2 = static_cast<double>(points_[1].x);
    const double y2 = static_cast<double>(points_[1].y);

    const double x3 = static_cast<double>(points_[2].x);
    const double y3 = static_cast<double>(points_[2].y);

    const double cross =
        (x2 - x1) * (y3 - y1) -
        (y2 - y1) * (x3 - x1);

    return std::abs(cross) * 0.5;
}


template <typename T>
auto Triangle<T>::altitude(std::int16_t side_index) const noexcept -> double {
    if (side_index < 0 || side_index > 2) {
        return 0.0;
    }

    const double side_length = this->sideLength(side_index);

    if (side_length <= 0.0 || !std::isfinite(side_length)) {
        return 0.0;
    }

    return (2.0 * area()) / side_length;
}



template <typename T>
auto Triangle<T>::isDegenerate() const noexcept -> bool {
    const double dx1 =
        static_cast<double>(points_[1].x) - points_[0].x;

    const double dy1 =
        static_cast<double>(points_[1].y) - points_[0].y;

    const double dx2 =
        static_cast<double>(points_[2].x) - points_[0].x;

    const double dy2 =
        static_cast<double>(points_[2].y) - points_[0].y;

    const double cross = dx1 * dy2 - dy1 * dx2;

    return !std::isfinite(cross) || cross == 0.0;
}


template <typename T>
auto Triangle<T>::angle(std::int16_t vertex_index) const noexcept -> double {
    if (vertex_index < 0 || vertex_index > 2) {
        return 0.0;
    }

    const int next_index = (vertex_index + 1) % 3;
    const int previous_index = (vertex_index + 2) % 3;

    const double ax =
        static_cast<double>(points_[next_index].x) -
        points_[vertex_index].x;

    const double ay =
        static_cast<double>(points_[next_index].y) -
        points_[vertex_index].y;

    const double bx =
        static_cast<double>(points_[previous_index].x) -
        points_[vertex_index].x;

    const double by =
        static_cast<double>(points_[previous_index].y) -
        points_[vertex_index].y;

    const double cross = ax * by - ay * bx;
    const double dot = ax * bx + ay * by;

    if ((ax == 0.0 && ay == 0.0) ||
        (bx == 0.0 && by == 0.0)) {
        return 0.0;
    }

    return std::atan2(std::abs(cross), dot) *
           180.0 / std::numbers::pi;
}


template <typename T>
auto Triangle<T>::circumcenter() const noexcept -> Vec2d {
    const double x0 = static_cast<double>(points_[0].x);
    const double y0 = static_cast<double>(points_[0].y);

    const double dx1 = static_cast<double>(points_[1].x) - x0;
    const double dy1 = static_cast<double>(points_[1].y) - y0;

    const double dx2 = static_cast<double>(points_[2].x) - x0;
    const double dy2 = static_cast<double>(points_[2].y) - y0;

    const double cross = dx1 * dy2 - dy1 * dx2;
    const double denominator = 2.0 * cross;

    if (denominator == 0.0 || !std::isfinite(denominator)) {
        const double nan = std::numeric_limits<double>::quiet_NaN();
        return Vec2d(nan, nan);
    }

    const double length1 = dx1 * dx1 + dy1 * dy1;
    const double length2 = dx2 * dx2 + dy2 * dy2;

    const double x =
        x0 + (dy2 * length1 - dy1 * length2) / denominator;

    const double y =
        y0 + (dx1 * length2 - dx2 * length1) / denominator;

    if (!std::isfinite(x) || !std::isfinite(y)) {
        const double nan = std::numeric_limits<double>::quiet_NaN();
        return Vec2d(nan, nan);
    }

    return Vec2d(x, y);
}


template <typename T>
auto Triangle<T>::circumradius() const noexcept -> double {
    if (isDegenerate()) {
        return 0.0;
    }

    const double a = sideLength(0);
    const double b = sideLength(1);
    const double c = sideLength(2);

    return (a * b * c) / (4.0 * area());
}


template <typename T>
auto Triangle<T>::incenter() const noexcept -> Vec2d {
    if (isDegenerate()) {
        const double nan = std::numeric_limits<double>::quiet_NaN();
        return Vec2d(nan, nan);
    }

    // Each vertex is weighted by the length of its opposite side.
    const double a = sideLength(1); // Opposite P0
    const double b = sideLength(2); // Opposite P1
    const double c = sideLength(0); // Opposite P2

    const double perimeter = a + b + c;

    if (perimeter <= 0.0 || !std::isfinite(perimeter)) {
        const double nan = std::numeric_limits<double>::quiet_NaN();
        return Vec2d(nan, nan);
    }

    const double x =
        (a * static_cast<double>(points_[0].x) +
         b * static_cast<double>(points_[1].x) +
         c * static_cast<double>(points_[2].x)) / perimeter;

    const double y =
        (a * static_cast<double>(points_[0].y) +
         b * static_cast<double>(points_[1].y) +
         c * static_cast<double>(points_[2].y)) / perimeter;

    return Vec2d(x, y);
}


template <typename T>
auto Triangle<T>::inradius() const noexcept -> double {
    const double triangle_perimeter = perimeter();

    if (triangle_perimeter <= 0.0 ||
        !std::isfinite(triangle_perimeter) ||
        isDegenerate()) {
        return 0.0;
    }

    return (2.0 * area()) / triangle_perimeter;
}


template <typename T>
auto Triangle<T>::centroid() const noexcept -> Vec2<T> {
    const double x =
        (
            static_cast<double>(points_[0].x) +
            static_cast<double>(points_[1].x) +
            static_cast<double>(points_[2].x)
        ) / 3.0;

    const double y =
        (
            static_cast<double>(points_[0].y) +
            static_cast<double>(points_[1].y) +
            static_cast<double>(points_[2].y)
        ) / 3.0;

    return Vec2<T>(
        static_cast<T>(x),
        static_cast<T>(y)
    );
}


template <typename T>
auto Triangle<T>::offsetTriangle(double distance) const noexcept -> Triangle<T> {

    if (distance == 0.0 || !std::isfinite(distance)) {
        return *this;
    }

    struct Point {
        double x;
        double y;
    };

    const Point p[3] = {
        {
            static_cast<double>(points_[0].x),
            static_cast<double>(points_[0].y)
        },
        {
            static_cast<double>(points_[1].x),
            static_cast<double>(points_[1].y)
        },
        {
            static_cast<double>(points_[2].x),
            static_cast<double>(points_[2].yy)
        }
    };

    // Determine the triangle's winding order.
    const double signed_area =
        (p[1].x - p[0].x) * (p[2].y - p[0].y) -
        (p[1].y - p[0].y) * (p[2].x - p[0].x);

    if (signed_area == 0.0 || !std::isfinite(signed_area)) {
        return *this;
    }

    // Positive for counter-clockwise, negative for clockwise.
    const double orientation = signed_area > 0.0 ? 1.0 : -1.0;

    // Calculate outward normals for all three edges.
    Point normals[3];

    for (int i = 0; i < 3; ++i) {
        const int next = (i + 1) % 3;

        const double dx = p[next].x - p[i].x;
        const double dy = p[next].y - p[i].y;

        const double length = std::hypot(dx, dy);

        if (length <= 0.0 || !std::isfinite(length)) {
            return *this;
        }

        normals[i] = {
            orientation * dy / length,
            -orientation * dx / length
        };
    }

    // Intersect two shifted lines at each vertex.
    Point result[3];

    for (int i = 0; i < 3; ++i) {
        const int previous = (i + 2) % 3;
        const int next = (i + 1) % 3;

        // Previous shifted edge.
        const Point a = {
            p[previous].x + normals[previous].x * distance,
            p[previous].y + normals[previous].y * distance
        };

        const Point b = {
            p[i].x + normals[previous].x * distance,
            p[i].y + normals[previous].y * distance
        };

        // Current shifted edge.
        const Point c = {
            p[i].x + normals[i].x * distance,
            p[i].y + normals[i].y * distance
        };

        const Point d = {
            p[next].x + normals[i].x * distance,
            p[next].y + normals[i].y * distance
        };

        const double rx = b.x - a.x;
        const double ry = b.y - a.y;

        const double sx = d.x - c.x;
        const double sy = d.y - c.y;

        const double denominator = rx * sy - ry * sx;

        const double scale = std::hypot(rx, ry) * std::hypot(sx, sy);
        const double epsilon =
            std::numeric_limits<double>::epsilon() * scale * 16.0;

        if (std::abs(denominator) <= epsilon) {
            return *this;
        }

        const double qx = c.x - a.x;
        const double qy = c.y - a.y;

        const double t = (qx * sy - qy * sx) / denominator;

        result[i] = {
            a.x + t * rx,
            a.y + t * ry
        };

        if (!std::isfinite(result[i].x) || !std::isfinite(result[i].y)) {
            return *this;
        }
    }

    return Triangle<T>(
        Vec2<T>(
            static_cast<T>(result[0].x),
            static_cast<T>(result[0].y)
        ),
        Vec2<T>(
            static_cast<T>(result[1].x),
            static_cast<T>(result[1].y)
        ),
        Vec2<T>(
            static_cast<T>(result[2].x),
            static_cast<T>(result[2].y)
        )
    );
}


template class Triangle<int32_t>;
template class Triangle<int64_t>;
template class Triangle<float>;
template class Triangle<double>;


} // namespace Grain
