#include "TriangleMode.hpp"

#include <algorithm>

namespace Grain {

auto TriangleMode::contentSize() const -> Sized {
    return {1000.0, 800.0};
}

void TriangleMode::draw(
    GraphicContext& gc,
    const Rectd& dirty_rect,
    const Sized& size
) {
    (void)dirty_rect;

    const double width = size.width;
    const double height = size.height;

    if (width <= 0.0 || height <= 0.0) {
        return;
    }

    gc.setFillColor({0.97f, 0.97f, 0.98f, 1.0f});
    gc.fillRect({0.0, 0.0, width, height});

    const Vec2d a{width * 0.5, height * 0.2};
    const Vec2d b{width * 0.2, height * 0.8};
    const Vec2d c{width * 0.8, height * 0.8};

    gc.beginPath();
    gc.moveTo(a);
    gc.lineTo(b);
    gc.lineTo(c);
    gc.closePath();

    gc.setFillColor({0.3f, 0.5f, 0.85f, 0.25f});
    gc.fillPath();

    gc.setStrokeColor({0.12f, 0.25f, 0.5f, 1.0f});
    gc.setStrokeWidth(3.0);
    gc.strokePath();

    const Vec2d center{width * 0.5, height * 0.5};
    const double radius = std::min(width, height) * 0.3;

    gc.setStrokeColor({0.9f, 0.5f, 0.85f, 1.0f});
    gc.setStrokeWidth(1.0);
    gc.fillCircle(center, radius);
    gc.strokeCircle(center, radius);
}

} // namespace Grain
