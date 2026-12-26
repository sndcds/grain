#include <grain/Raster/Scene.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace Grain::Raster {

namespace {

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

[[nodiscard]] auto isFinite(const Color& color) noexcept -> bool {
    return std::isfinite(color.red) && std::isfinite(color.green) && std::isfinite(color.blue)
        && std::isfinite(color.alpha);
}

void clampColor(Color& color) noexcept {
    color.red = std::clamp(color.red, 0.0F, 1.0F);
    color.green = std::clamp(color.green, 0.0F, 1.0F);
    color.blue = std::clamp(color.blue, 0.0F, 1.0F);
    color.alpha = std::clamp(color.alpha, 0.0F, 1.0F);
}

} // namespace

void Scene::add(MeshInstance instance) {
    if (instance.mesh == nullptr) {
        throw std::invalid_argument("Raster::Scene requires a mesh for every instance");
    }
    if (!isFinite(instance.model)) {
        throw std::invalid_argument("Raster::MeshInstance model transform must be finite");
    }
    if (!isFinite(instance.baseColor)) {
        throw std::invalid_argument("Raster::MeshInstance base color must be finite");
    }

    clampColor(instance.baseColor);
    instances_.push_back(std::move(instance));
}

void Scene::clear() noexcept {
    instances_.clear();
}

} // namespace Grain::Raster
