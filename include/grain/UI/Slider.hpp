
#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Geometry/Rect.hpp>
#include <grain/Geometry/Size.hpp>
#include <grain/UI/Component.hpp>

#include <grain/Events/Emitter.hpp>

#include <cstdint>
#include <functional>

namespace Grain {

class Slider : public Component {
  public:
    enum class Orientation : int8_t { Horizontal, Vertical };

    explicit Slider(double min = 0.0, double max = 1.0, double value = 0.0);

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    auto handleEvent(const Event& event) -> bool override;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    [[nodiscard]] auto performAccessibilityAction(AccessibilityAction action) -> bool override;

    void setRange(double min, double max);
    void setValue(double value);
    void setStep(double step);
    void setOrientation(Orientation orientation);

    void setPadding(double padding);
    [[nodiscard]] auto padding() const -> double {
        return padding_;
    }

    void setTrackColor(const Color& color);
    [[nodiscard]] auto trackColor() const -> Color;
    void setTrackSize(double track_size);
    [[nodiscard]] auto trackSize() const -> double {
        return track_size_;
    }

    void setHandleColor(const Color& color);
    [[nodiscard]] auto handleColor() const -> Color;
    void setHandleSize(const Sized& handle_size);
    [[nodiscard]] auto handleSize() const -> const Sized& {
        return handle_size_;
    }

    void setIndicatorColor(const Color& color);
    [[nodiscard]] auto indicatorColor() const -> Color;

    [[nodiscard]] auto min() const -> double {
        return min_;
    }

    [[nodiscard]] auto max() const -> double {
        return max_;
    }

    [[nodiscard]] auto value() const -> double {
        return value_;
    }

    [[nodiscard]] auto step() const -> double {
        return step_;
    }

    [[nodiscard]] auto normalizedValue() const -> double;

    [[nodiscard]] auto orientation() const -> Orientation;

    Grain::Events::Emitter<double> valueChanged;
    Grain::Events::Emitter<Orientation> orientationChanged;

  private:
    void onInteractionCancelled() override;

    [[nodiscard]] auto clampValue(double value) const -> double;
    [[nodiscard]] auto normalStep() const -> double;
    void adjustValue(double direction, int multiplier = 1);

    // Track geometry.
    [[nodiscard]] auto trackStart() const -> Vec2d;
    [[nodiscard]] auto trackEnd() const -> Vec2d;
    [[nodiscard]] auto handlePosition() const -> Vec2d;
    [[nodiscard]] auto trackRect() const -> Rectd;

    // Geometry of the handle and its centerline travel.
    [[nodiscard]] auto handleRect() const -> Rectd;
    [[nodiscard]] auto handleCenter() const -> Vec2d;

    // Converts a desired handle-center position into a value.
    [[nodiscard]] auto valueFromPosition(const Vec2d& position) const -> double;

    void updateValueFromPosition(const Vec2d& position);

    double min_ = 0.0;
    double max_ = 1.0;
    double value_ = 0.0;
    double step_ = 0.0;

    double padding_ = 0.0;
    double track_size_ = 4.0;
    Sized handle_size_ = {12.0, 12.0};

    bool dragging_ = false;
    Vec2d drag_offset_;

    Orientation orientation_ = Orientation::Horizontal;
};

} // namespace Grain
