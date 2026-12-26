#include "SceneRenderer.hpp"

namespace Grain::Raster::Detail {

namespace {

constexpr const char* kUnsupportedError = "Raster 3D rendering is unsupported on this platform; "
                                          "the OpenGL backend is not implemented yet";

class UnsupportedSceneRenderer final : public SceneRenderer {
  public:
    [[nodiscard]] auto isSupported() const noexcept -> bool override {
        return false;
    }

    [[nodiscard]] auto backendName() const noexcept -> const char* override {
        return "Unsupported";
    }

    [[nodiscard]] auto availabilityError() const -> std::string override {
        return kUnsupportedError;
    }

    auto render(
        const Scene& scene,
        const Camera& camera,
        const Color& clear_color,
        std::uint32_t width,
        std::uint32_t height,
        float aspect_ratio,
        Image& output,
        std::string& error
    ) -> bool override {
        (void)scene;
        (void)camera;
        (void)clear_color;
        (void)width;
        (void)height;
        (void)aspect_ratio;
        (void)output;
        error = kUnsupportedError;
        return false;
    }
};

} // namespace

auto createSceneRenderer() -> std::unique_ptr<SceneRenderer> {
    return std::make_unique<UnsupportedSceneRenderer>();
}

} // namespace Grain::Raster::Detail
