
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


// MARK: - Measurements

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


// MARK: - Center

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


// MARK: - Offset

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


// MARK: - Template instantiation

template class Triangle<int32_t>;
template class Triangle<int64_t>;
template class Triangle<float>;
template class Triangle<double>;


} // namespace Grain
