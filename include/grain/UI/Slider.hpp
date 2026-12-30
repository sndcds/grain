#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Geometry/Rect.hpp>
#include <grain/Geometry/Size.hpp>
#include <grain/UI/ValueComponent.hpp>

#include <grain/Events/Emitter.hpp>

#include <cstdint>
#include <functional>

namespace Grain {

class Slider : public ValueComponent {
  public:
    static constexpr const char* kStyleKey = "Slider";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }
    enum class Orientation : int8_t { Horizontal, Vertical };

    explicit Slider(FixValue min = FixValue(0), FixValue max = FixValue(1),
                    FixValue value = FixValue(0));

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    auto handleEvent(const Event& event) -> bool override;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    [[nodiscard]] auto performAccessibilityAction(AccessibilityAction action) -> bool override;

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

    [[nodiscard]] auto orientation() const -> Orientation;

    Grain::Events::Emitter<Orientation> orientationChanged;

  private:
    void onInteractionCancelled() override;

    // Track geometry.
    [[nodiscard]] auto trackStart() const -> Vec2d;
    [[nodiscard]] auto trackEnd() const -> Vec2d;
    [[nodiscard]] auto handlePosition() const -> Vec2d;
    [[nodiscard]] auto trackRect() const -> Rectd;

    // Geometry of the handle and its centerline travel.
    [[nodiscard]] auto handleRect() const -> Rectd;
    [[nodiscard]] auto handleCenter() const -> Vec2d;

    // Converts a desired handle-center position into a fixed-point value.
    [[nodiscard]] auto valueFromPosition(const Vec2d& position) const -> FixValue;

    void updateValueFromPosition(const Vec2d& position);

    // Track geometry and interaction state remain independent of the value
    // representation owned by ValueComponent.
    double padding_ = 0.0;
    double track_size_ = 4.0;
    Sized handle_size_ = {12.0, 12.0};

    bool dragging_ = false;
    Vec2d drag_offset_;

    Orientation orientation_ = Orientation::Horizontal;
};

} // namespace Grain
