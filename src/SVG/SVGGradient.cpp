#include <grain/SVG/SVGGradient.hpp>

#include <algorithm>

namespace Grain {

auto SVGGradient::buildGradient(Gradient& out_gradient, double alpha_scale) const -> void {
    out_gradient.removeAllStops();

    // W3C: stop offsets are clamped to [0,1] and to be monotonically
    // non-decreasing in document order.
    double previous_offset = 0.0;
    for (const auto& stop : stops) {
        const double offset = std::clamp(std::max(stop.offset, previous_offset), 0.0, 1.0);
        previous_offset = offset;
        Color color = stop.color;
        color.alpha *= static_cast<float>(std::clamp(alpha_scale, 0.0, 1.0));
        out_gradient.addStop(static_cast<float>(offset), color);
    }

    out_gradient.sortStops();
}

} // namespace Grain
