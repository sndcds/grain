#pragma once

#include <grain/Events/Emitter.hpp>
#include <grain/Raster/Camera.hpp>
#include <grain/Raster/Scene.hpp>
#include <grain/UI/View.hpp>

#include <cstdint>
#include <memory>
#include <string>

namespace Grain {

class Image;

namespace Raster {

// Draws a raster scene through Grain's normal clipped and composited view hierarchy.
// Scene and camera changes are value snapshots; call the setters again after editing a copy.
class SceneView : public View {
  public:
    SceneView();
    ~SceneView() override;

    void setScene(Scene scene);
    [[nodiscard]] auto scene() const noexcept -> const Scene&;

    void setCamera(const Camera& camera);
    [[nodiscard]] auto camera() const noexcept -> const Camera&;

    void setClearColor(const Color& color);
    [[nodiscard]] auto clearColor() const noexcept -> const Color&;

    [[nodiscard]] auto isRenderingSupported() const noexcept -> bool;
    [[nodiscard]] auto renderingBackendName() const -> std::string;
    // Describes an unavailable backend or the most recent rendering failure.
    [[nodiscard]] auto lastError() const noexcept -> const std::string&;

    // Renders synchronously without attaching the view to a window. An empty image indicates
    // failure; lastError() then describes the problem. No Metal or OpenGL types are exposed.
    [[nodiscard]] auto renderToImage(std::uint32_t width, std::uint32_t height) -> Image;

    Events::Emitter<> sceneChanged;
    Events::Emitter<> cameraChanged;
    Events::Emitter<> clearColorChanged;

  protected:
    void drawContent(GraphicContext& gc, const Rectd& dirty_rect) override;

  private:
    [[nodiscard]] auto renderToImage(std::uint32_t width, std::uint32_t height, float aspect_ratio)
        -> Image;

    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace Raster
} // namespace Grain
