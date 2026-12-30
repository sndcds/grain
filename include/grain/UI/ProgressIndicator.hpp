#pragma once

#include <grain/UI/Component.hpp>

namespace Grain {

class ProgressIndicator : public Component {
  public:
    static constexpr const char* kStyleKey = "ProgressIndicator";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }
    explicit ProgressIndicator(double min = 0.0, double max = 1.0, double value = 0.0);

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void layoutSizing() override;

    void setRange(double min, double max);
    void setValue(double value);

    [[nodiscard]] auto min() const noexcept -> double {
        return min_;
    }
    [[nodiscard]] auto max() const noexcept -> double {
        return max_;
    }
    [[nodiscard]] auto value() const noexcept -> double {
        return value_;
    }
    [[nodiscard]] auto normalizedValue() const noexcept -> double;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;

    Grain::Events::Emitter<double> valueChanged;

  private:
    [[nodiscard]] auto clampValue(double value) const noexcept -> double;

    double min_ = 0.0;
    double max_ = 1.0;
    double value_ = 0.0;
};

} // namespace Grain
