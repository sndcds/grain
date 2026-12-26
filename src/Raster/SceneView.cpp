#include <grain/Raster/SceneView.hpp>

#include "SceneRenderer.hpp"

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#include <grain/UI/LayoutStyle.hpp>

#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <utility>

namespace Grain::Raster {

namespace {

[[nodiscard]] auto isFinite(const Color& color) noexcept -> bool {
    return std::isfinite(color.red) && std::isfinite(color.green) && std::isfinite(color.blue)
        && std::isfinite(color.alpha);
}

[[nodiscard]] auto clampedColor(const Color& color) noexcept -> Color {
    return {
        std::clamp(color.red, 0.0F, 1.0F),
        std::clamp(color.green, 0.0F, 1.0F),
        std::clamp(color.blue, 0.0F, 1.0F),
        std::clamp(color.alpha, 0.0F, 1.0F)
    };
}

[[nodiscard]] auto dimensionToPixels(double value, std::uint32_t& result) noexcept -> bool {
    if (!std::isfinite(value) || value <= 0.0
        || value > static_cast<double>(std::numeric_limits<std::uint32_t>::max())) {
        return false;
    }

    result = static_cast<std::uint32_t>(std::max(1.0, std::ceil(value)));
    return true;
}

void fillImage(Image& image, const Color& color) noexcept {
    const auto red = static_cast<std::uint8_t>(std::lround(color.red * 255.0F));
    const auto green = static_cast<std::uint8_t>(std::lround(color.green * 255.0F));
    const auto blue = static_cast<std::uint8_t>(std::lround(color.blue * 255.0F));
    const auto alpha = static_cast<std::uint8_t>(std::lround(color.alpha * 255.0F));

    auto* bytes = image.mutPixelData();
    for (std::size_t offset = 0; offset < image.pixelDataSize(); offset += 4) {
        bytes[offset] = red;
        bytes[offset + 1] = green;
        bytes[offset + 2] = blue;
        bytes[offset + 3] = alpha;
    }
}

} // namespace

class SceneView::Impl {
  public:
    Scene scene_;
    Camera camera_;
    Color clear_color_{0.055F, 0.065F, 0.085F, 1.0F};
    std::unique_ptr<Detail::SceneRenderer> renderer_ = Detail::createSceneRenderer();
    std::string last_error_;

    Impl() {
        if (renderer_ != nullptr && !renderer_->isSupported()) {
            last_error_ = renderer_->availabilityError();
        }
    }
};

SceneView::SceneView() : impl_(std::make_unique<Impl>()) {
    setCanGetFocus(false);
    LayoutViewStyle layout_style = style();
    layout_style.background = Color::transparent();
    setStyle(layout_style);
}

SceneView::~SceneView() = default;

void SceneView::setScene(Scene scene) {
    impl_->scene_ = std::move(scene);
    requestRedraw();
    sceneChanged.emit();
}

auto SceneView::scene() const noexcept -> const Scene& {
    return impl_->scene_;
}

void SceneView::setCamera(const Camera& camera) {
    impl_->camera_ = camera;
    requestRedraw();
    cameraChanged.emit();
}

auto SceneView::camera() const noexcept -> const Camera& {
    return impl_->camera_;
}

void SceneView::setClearColor(const Color& color) {
    if (!isFinite(color)) {
        return;
    }

    const Color sanitized = clampedColor(color);
    if (impl_->clear_color_ == sanitized) {
        return;
    }

    impl_->clear_color_ = sanitized;
    requestRedraw();
    clearColorChanged.emit();
}

auto SceneView::clearColor() const noexcept -> const Color& {
    return impl_->clear_color_;
}

auto SceneView::isRenderingSupported() const noexcept -> bool {
    return impl_->renderer_ != nullptr && impl_->renderer_->isSupported();
}

auto SceneView::renderingBackendName() const -> std::string {
    return impl_->renderer_ != nullptr ? impl_->renderer_->backendName() : "Unavailable";
}

auto SceneView::lastError() const noexcept -> const std::string& {
    return impl_->last_error_;
}

auto SceneView::renderToImage(std::uint32_t width, std::uint32_t height) -> Image {
    const float aspect_ratio
        = width != 0 && height != 0 ? static_cast<float>(width) / static_cast<float>(height) : 0.0F;
    return renderToImage(width, height, aspect_ratio);
}

auto SceneView::renderToImage(std::uint32_t width, std::uint32_t height, float aspect_ratio)
    -> Image {
    Image output;
    impl_->last_error_.clear();

    if (width == 0 || height == 0) {
        impl_->last_error_ = "Raster::SceneView render dimensions must be non-zero";
        return output;
    }

    try {
        if (impl_->scene_.empty()) {
            if (!output.create(width, height, 4, Image::PixelType::UInt8)) {
                impl_->last_error_ = "Raster::SceneView could not allocate the output image";
                return Image{};
            }
            fillImage(output, impl_->clear_color_);
            return output;
        }

        if (impl_->renderer_ == nullptr) {
            impl_->last_error_ = "Raster::SceneView has no rendering backend";
            return output;
        }

        std::string render_error;
        const bool rendered = impl_->renderer_->render(
            impl_->scene_,
            impl_->camera_,
            impl_->clear_color_,
            width,
            height,
            aspect_ratio,
            output,
            render_error
        );

        if (!rendered) {
            impl_->last_error_ = render_error.empty() ? "Raster::SceneView rendering failed"
                                                      : std::move(render_error);
            return Image{};
        }

        return output;
    } catch (const std::exception& error) {
        impl_->last_error_ = error.what();
    } catch (...) {
        impl_->last_error_ = "Raster::SceneView rendering failed with an unknown error";
    }

    return Image{};
}

void SceneView::drawContent(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;

    const Rectd local_bounds{0.0, 0.0, bounds().width, bounds().height};
    if (local_bounds.width <= 0.0 || local_bounds.height <= 0.0) {
        return;
    }

    const auto fill_clear_color = [&]() {
        gc.setFillColor(impl_->clear_color_);
        gc.fillRect(local_bounds);
    };

    if (impl_->scene_.empty()) {
        fill_clear_color();
        return;
    }

    std::uint32_t pixel_width = 0;
    std::uint32_t pixel_height = 0;
    if (!dimensionToPixels(local_bounds.width, pixel_width)
        || !dimensionToPixels(local_bounds.height, pixel_height)) {
        impl_->last_error_ = "Raster::SceneView bounds are not renderable";
        fill_clear_color();
        return;
    }

    const float aspect_ratio = static_cast<float>(local_bounds.width / local_bounds.height);
    Image image = renderToImage(pixel_width, pixel_height, aspect_ratio);
    if (image.isUsable()) {
        gc.drawImage(image, local_bounds);
    } else {
        fill_clear_color();
    }
}

} // namespace Grain::Raster
