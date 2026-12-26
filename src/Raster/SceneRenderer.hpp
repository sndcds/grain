#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Raster/Camera.hpp>
#include <grain/Raster/Scene.hpp>

#include <cstdint>
#include <memory>
#include <string>

namespace Grain {

class Image;

namespace Raster::Detail {

class SceneRenderer {
  public:
    virtual ~SceneRenderer() = default;

    [[nodiscard]] virtual auto isSupported() const noexcept -> bool = 0;
    [[nodiscard]] virtual auto backendName() const noexcept -> const char* = 0;
    [[nodiscard]] virtual auto availabilityError() const -> std::string = 0;

    virtual auto render(
        const Scene& scene,
        const Camera& camera,
        const Color& clear_color,
        std::uint32_t width,
        std::uint32_t height,
        float aspect_ratio,
        Image& output,
        std::string& error
    ) -> bool = 0;
};

[[nodiscard]] auto createSceneRenderer() -> std::unique_ptr<SceneRenderer>;

} // namespace Raster::Detail
} // namespace Grain
