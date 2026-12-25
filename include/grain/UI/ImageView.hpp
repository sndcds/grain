#pragma once

#include <grain/Geometry/Geometry.hpp>
#include <grain/UI/Component.hpp>

#include <memory>

namespace Grain {

class Image;

class ImageView : public Component {
  public:
    explicit ImageView(std::shared_ptr<const Image> image = nullptr);

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void layoutSizing() override;

    void setImage(std::shared_ptr<const Image> image);
    [[nodiscard]] auto image() const noexcept -> const std::shared_ptr<const Image>& {
        return image_;
    }

    void setFitMode(FitMode mode);
    [[nodiscard]] auto fitMode() const noexcept -> FitMode {
        return fit_mode_;
    }
    void setAlignment(Alignment alignment);
    [[nodiscard]] auto alignment() const noexcept -> Alignment {
        return alignment_;
    }
    void setAlpha(float alpha);
    [[nodiscard]] auto alpha() const noexcept -> float {
        return alpha_;
    }

    // Destination rectangle in the component's local coordinate system.
    [[nodiscard]] auto imageRect() const -> Rectd;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;

    Grain::Events::Emitter<> imageChanged;
    Grain::Events::Emitter<FitMode> fitModeChanged;
    Grain::Events::Emitter<Alignment> alignmentChanged;
    Grain::Events::Emitter<float> alphaChanged;

  private:
    std::shared_ptr<const Image> image_;
    FitMode fit_mode_ = FitMode::Fit;
    Alignment alignment_ = Alignment::Center;
    float alpha_ = 1.0F;
};

} // namespace Grain
