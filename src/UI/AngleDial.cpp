#include <grain/UI/AngleDial.hpp>

#include "LayoutUtils.hpp"

#include <grain/Color/HSVColor.hpp>
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <numbers>

namespace Grain {

namespace {

constexpr double kTwoPi = 2.0 * std::numbers::pi_v<double>;
using WideInt = __int128;

auto hasShortcutModifier(const Event& event) -> bool {
    return event.hasKeyModifier(KeyModifiers::Command) || event.hasKeyModifier(KeyModifiers::Super)
        || event.hasKeyModifier(KeyModifiers::Control) || event.hasKeyModifier(KeyModifiers::Alt);
}

auto pointOnCircle(const Vec2d& center, double normalized_angle, double radius) -> Vec2d {
    if (!std::isfinite(normalized_angle) || !std::isfinite(radius)) {
        return center;
    }

    const double angle = normalized_angle * kTwoPi;
    return {center.x + std::sin(angle) * radius, center.y - std::cos(angle) * radius};
}

auto wrapCyclicPosition(double position) -> double {
    if (!std::isfinite(position)) {
        return 0.0;
    }

    // Preserve exact endpoints and absorb only floating-point noise at the
    // wrap boundary. In particular, an origin of 1.0 must not become 0.0 on
    // a zero-delta mouse move.
    constexpr double epsilon = 1e-12;
    if (std::abs(position) <= epsilon) {
        return 0.0;
    }
    if (std::abs(position - 1.0) <= epsilon) {
        return 1.0;
    }
    if (position < 0.0 || position > 1.0) {
        position -= std::floor(position);
    }
    if (position <= epsilon) {
        return 0.0;
    }
    if (position >= 1.0 - epsilon) {
        return 1.0;
    }
    return position;
}

constexpr std::uint32_t kHueWheelSize = 512;

auto colorByte(float value) -> std::uint8_t {
    return static_cast<std::uint8_t>(std::clamp(value, 0.0F, 1.0F) * 255.0F + 0.5F);
}

auto makeHueWheelImage() -> std::shared_ptr<const Image> {
    auto image = std::make_shared<Image>();
    if (!image->create(kHueWheelSize, kHueWheelSize, 4, Image::PixelType::UInt8)) {
        return nullptr;
    }

    auto* pixels = image->mutPixelData();
    if (pixels == nullptr) {
        return nullptr;
    }

    // Pixel centers map to the square's edges when drawImage scales the wheel.
    // atan2(dx, -dy) gives zero at the top and increases clockwise, matching
    // AngleDial's interaction and indicator geometry.
    const double center = static_cast<double>(kHueWheelSize) * 0.5;
    const std::size_t row_stride = image->bytesPerRow();
    for (std::uint32_t y = 0; y < kHueWheelSize; ++y) {
        const double dy = static_cast<double>(y) + 0.5 - center;
        for (std::uint32_t x = 0; x < kHueWheelSize; ++x) {
            const double dx = static_cast<double>(x) + 0.5 - center;
            double angle = std::atan2(dx, -dy);
            if (angle < 0.0) {
                angle += kTwoPi;
            }

            const float hue = static_cast<float>(angle / kTwoPi);
            const Color color = HSVColor(hue, 1.0F, 1.0F).toColor();
            auto* destination = pixels + static_cast<std::size_t>(y) * row_stride
                + static_cast<std::size_t>(x) * 4;
            destination[0] = colorByte(color.red);
            destination[1] = colorByte(color.green);
            destination[2] = colorByte(color.blue);
            destination[3] = 255;
        }
    }

    if (!image->freeze()) {
        return nullptr;
    }
    return image;
}

auto hueWheelImage() -> const std::shared_ptr<const Image>& {
    // The pixels are immutable after construction and frozen for native-cache
    // lookups. UI drawing is main-thread only, so all dials can share this cache
    // without repeating full-buffer coherence checks on every draw.
    static const auto image = makeHueWheelImage();
    return image;
}

void drawSegmentedHueRing(
    GraphicContext& gc,
    const Vec2d& center,
    double outer_radius,
    double inner_radius,
    double alpha
) {
    // Allocation failure fallback. The normal path below uses the cached image
    // instead of issuing hundreds of path fills for every frame.
    constexpr int segment_count = 720;
    for (int index = 0; index < segment_count; ++index) {
        const double start = static_cast<double>(index) / segment_count;
        const double end = static_cast<double>(index + 1) / segment_count;
        const Vec2d outer_start = pointOnCircle(center, start, outer_radius);
        const Vec2d outer_end = pointOnCircle(center, end, outer_radius);
        const Vec2d inner_end = pointOnCircle(center, end, inner_radius);
        const Vec2d inner_start = pointOnCircle(center, start, inner_radius);

        gc.beginPath();
        gc.moveTo(outer_start);
        gc.lineTo(outer_end);
        gc.lineTo(inner_end);
        gc.lineTo(inner_start);
        gc.closePath();
        const float hue = static_cast<float>(index) / static_cast<float>(segment_count);
        gc.setFillColor(HSVColor(hue, 1.0F, 1.0F).toColor(static_cast<float>(alpha)));
        gc.fillPath();
    }
}

} // namespace

AngleDial::AngleDial(FixValue min, FixValue max, FixValue value) {
    style_.visual = defaultAngleDialVisualStyle();
    setup(min, max, min, value, FixValue(1), FixValue(10));
}

void AngleDial::layoutSizing() {
    layout_result_.intrinsic_size = {120.0, 120.0};
}

void AngleDial::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;
    const auto bounds = layout_result_.bounds;
    if (!Detail::layoutHasDrawableArea(bounds)) {
        return;
    }

    const Vec2d center = dialCenter();
    const double outer_radius = outerRadius();
    const double inner_radius = innerRadius();
    if (!(outer_radius > 0.0) || !std::isfinite(outer_radius) || !std::isfinite(inner_radius)) {
        return;
    }

    const auto& colors = enabled() ? style_.visual.normal : style_.visual.disabled;
    const bool has_ring = outer_radius > inner_radius;

    gc.save();
    // Component invalidation covers layout_result_.bounds. Clip drawing to the
    // same rectangle so a handle at the edge cannot leave stale pixels outside
    // the redrawn area when the value changes.
    gc.clip(bounds);

    if (has_ring) {
        // The solid track remains visible when the hue ring is disabled and
        // provides an antialiased base beneath the cached hue rendering.
        gc.setFillColor(colors.background);
        gc.beginPath();
        if (inner_radius > 0.0) {
            gc.addRingPath(center, outer_radius, inner_radius);
            gc.fillPathEvenOdd();
        } else {
            gc.addCirclePath(center, outer_radius);
            gc.fillPath();
        }

        if (hue_ring_visible_) {
            drawHueRing(gc, center, outer_radius, inner_radius, enabled() ? 1.0 : 0.35);
        }

        // A radial indicator makes the current angle readable independently
        // of the handle and uses the same accent color as other value controls.
        const double normalized = normalizedValue();
        gc.setStrokeColor(colors.accent);
        gc.setStrokeWidth(std::clamp(track_size_ * 0.25, 1.0, 4.0));
        gc.setStrokeCapStyle(StrokeCapStyle::Round);
        gc.beginPath();
        gc.moveTo(pointAtAngle(normalized, inner_radius));
        gc.lineTo(pointAtAngle(normalized, outer_radius));
        gc.strokePath();
    }

    if (handle_size_ > 0.0) {
        gc.setFillColor(colors.foreground);
        gc.beginPath();
        gc.addCirclePath(handleCenter(), handle_size_ * 0.5);
        gc.fillPath();
    }

    gc.restore();
}

auto AngleDial::handleEvent(const Event& event) -> bool {
    if (!enabled_) {
        return false;
    }

    switch (event.type_) {
    case EventType::KeyDown: {
        if (dragging_) {
            return false;
        }

        if (ValueComponent::handleKeyDown(event)) {
            return true;
        }
        if (hasShortcutModifier(event)) {
            return false;
        }

        switch (event.key_) {
        case KeyCode::PageUp:
            static_cast<void>(incrementValue(true));
            return true;
        case KeyCode::PageDown:
            static_cast<void>(decrementValue(true));
            return true;
        case KeyCode::Home:
            static_cast<void>(setValue(min_));
            return true;
        case KeyCode::End:
            static_cast<void>(setValue(max_));
            return true;
        default:
            return false;
        }
    }

    case EventType::MouseButtonDown: {
        if (event.mouse_button_ != MouseButton::Left || !containsDialPosition(event.mouse_pos_)) {
            return false;
        }

        if (event.mouse_click_count_ > 1) {
            clearDragState();
            // Mark the reset as an active interaction so cancellation from a
            // valueChanged callback is observable before View stores capture.
            dragging_ = true;
            static_cast<void>(resetValue());
            const bool handled = dragging_ && enabled_;
            clearDragState();
            return handled;
        }

        return updateValueFromPosition(event.mouse_pos_, true);
    }

    case EventType::MouseMove: {
        if (!dragging_) {
            return false;
        }

        // Keep capture even when a drag passes through the undefined center
        // point or a non-finite position; the last valid value is retained.
        // A callback that cancels the interaction, however, must not be
        // reported as handled and re-established as the capture target.
        static_cast<void>(updateValueFromPosition(event.mouse_pos_, false));
        return dragging_ && enabled_;
    }

    case EventType::MouseButtonUp: {
        if (!dragging_ || event.mouse_button_ != MouseButton::Left) {
            return false;
        }
        clearDragState();
        return true;
    }

    default:
        return false;
    }
}

void AngleDial::onInteractionCancelled() {
    clearDragState();
    ValueComponent::onInteractionCancelled();
}

void AngleDial::clearDragState() {
    dragging_ = false;
    drag_normalized_ = 0.0;
    last_drag_angle_ = 0.0;
}

void AngleDial::setPadding(double padding) {
    if (!std::isfinite(padding) || padding < 0.0 || padding_ == padding) {
        return;
    }
    padding_ = padding;
    invalidateLayout();
}

void AngleDial::setTrackColor(const Color& color) {
    auto updated = style_;
    updated.visual.normal.background = color;
    updated.visual.disabled.background = color;
    setStyle(updated);
}

auto AngleDial::trackColor() const -> Color {
    return style_.visual.normal.background;
}

void AngleDial::setTrackSize(double track_size) {
    if (!std::isfinite(track_size) || track_size < 0.0 || track_size_ == track_size) {
        return;
    }
    track_size_ = track_size;
    invalidateLayout();
}

void AngleDial::setHandleColor(const Color& color) {
    auto updated = style_;
    updated.visual.normal.foreground = color;
    updated.visual.disabled.foreground = color;
    setStyle(updated);
}

auto AngleDial::handleColor() const -> Color {
    return style_.visual.normal.foreground;
}

void AngleDial::setHandleSize(double handle_size) {
    if (!std::isfinite(handle_size) || handle_size < 0.0 || handle_size_ == handle_size) {
        return;
    }
    handle_size_ = handle_size;
    invalidateLayout();
}

void AngleDial::setIndicatorColor(const Color& color) {
    auto updated = style_;
    updated.visual.normal.accent = color;
    updated.visual.disabled.accent = color;
    setStyle(updated);
}

auto AngleDial::indicatorColor() const -> Color {
    return style_.visual.normal.accent;
}

void AngleDial::setHueRingVisible(bool visible) {
    if (hue_ring_visible_ == visible) {
        return;
    }
    hue_ring_visible_ = visible;
    invalidate();
}

auto AngleDial::dialCenter() const -> Vec2d {
    return layout_result_.bounds.center();
}

auto AngleDial::outerRadius() const -> double {
    const double side = layout_result_.bounds.shortSide();
    if (!std::isfinite(side) || side <= 0.0) {
        return 0.0;
    }
    return std::max(0.0, side * 0.5 - padding_);
}

auto AngleDial::innerRadius() const -> double {
    return std::max(0.0, outerRadius() - std::max(0.0, track_size_));
}

auto AngleDial::handleCenter() const -> Vec2d {
    const double radius = (outerRadius() + innerRadius()) * 0.5;
    return pointAtAngle(normalizedValue(), radius);
}

auto AngleDial::normalizedAngleFromPosition(const Vec2d& position) const -> double {
    if (!std::isfinite(position.x) || !std::isfinite(position.y)) {
        return std::numeric_limits<double>::quiet_NaN();
    }

    const Vec2d delta = position - dialCenter();
    const double distance = delta.length();
    if (!std::isfinite(distance) || distance <= std::numeric_limits<double>::epsilon()) {
        return std::numeric_limits<double>::quiet_NaN();
    }

    // atan2(dx, -dy) is zero at the top and increases clockwise.
    double angle = std::atan2(delta.x, -delta.y);
    if (angle < 0.0) {
        angle += kTwoPi;
    }
    return angle / kTwoPi;
}

auto AngleDial::pointAtAngle(double normalized_angle, double radius) const -> Vec2d {
    return pointOnCircle(dialCenter(), normalized_angle, radius);
}

auto AngleDial::contains(const Vec2d& pos) const -> bool {
    return containsDialPosition(pos);
}

auto AngleDial::containsDialPosition(const Vec2d& position) const -> bool {
    if (!std::isfinite(position.x) || !std::isfinite(position.y)) {
        return false;
    }

    // Drawing is clipped to the component bounds, so clipped handle pixels must
    // not remain interactive. This also keeps hit-testing consistent with the
    // bounds-based redraw region used by Component::invalidate().
    if (!layout_result_.bounds.contains(position)) {
        return false;
    }

    const double distance = (position - dialCenter()).length();
    if (!std::isfinite(distance) || distance <= std::numeric_limits<double>::epsilon()) {
        return false;
    }

    const double outer_radius = outerRadius();
    if (!(outer_radius > 0.0)) {
        return false;
    }

    constexpr double tolerance = 2.0;
    bool hit = false;
    if (track_size_ > 0.0) {
        const double inner = std::max(0.0, innerRadius() - tolerance);
        const double outer = outer_radius + tolerance;
        hit = distance >= inner && distance <= outer;
    }

    if (handle_size_ > 0.0) {
        const double handle_distance = (position - handleCenter()).length();
        hit = hit
            || (std::isfinite(handle_distance)
                && handle_distance <= handle_size_ * 0.5 + tolerance);
    }
    return hit;
}

auto AngleDial::isCyclic() const -> bool {
    const WideInt range = static_cast<WideInt>(max_.raw()) - static_cast<WideInt>(min_.raw());
    return range == static_cast<WideInt>(FixValue(360).raw());
}

auto AngleDial::updateValueFromPosition(const Vec2d& position, bool begin_drag) -> bool {
    const double angle = normalizedAngleFromPosition(position);
    if (!std::isfinite(angle)) {
        return false;
    }

    if (begin_drag) {
        double initial_position = angle;
        if (isCyclic()) {
            // Select the equivalent turn nearest the current value. This
            // avoids a full-turn jump and retains 1.0 as the maximum origin.
            initial_position += std::round(normalizedValue() - angle);
        } else if (angle == 0.0 && normalizedValue() > 0.5) {
            // The top is both endpoints of a limited circular mapping.
            initial_position = 1.0;
        }

        // Set up continuous state before notifications so a callback that
        // cancels interaction cannot be overwritten by stale drag state.
        dragging_ = true;
        drag_normalized_ = initial_position;
        last_drag_angle_ = angle;
        const double value_position
            = isCyclic() ? wrapCyclicPosition(initial_position) : initial_position;
        static_cast<void>(setValue(valueForNormalized(value_position)));
        return dragging_ && enabled_;
    }

    if (!dragging_) {
        return false;
    }

    double delta = angle - last_drag_angle_;
    if (delta > 0.5) {
        delta -= 1.0;
    } else if (delta < -0.5) {
        delta += 1.0;
    }
    last_drag_angle_ = angle;

    if (isCyclic()) {
        drag_normalized_ += delta;
        static_cast<void>(setValue(valueForNormalized(wrapCyclicPosition(drag_normalized_))));
    } else {
        // Accumulate before quantization so several sub-detent events are
        // not discarded. Clamping the continuous position also makes reverse
        // motion immediate after reaching an endpoint.
        drag_normalized_ = std::clamp(drag_normalized_ + delta, 0.0, 1.0);
        static_cast<void>(setValue(valueForNormalized(drag_normalized_)));
    }
    return dragging_ && enabled_;
}

auto AngleDial::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::Slider;
}

auto AngleDial::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Component::accessibilityInfo();
    info.numeric_value = AccessibilityNumericValue{
        value_.asDouble(),
        min_.asDouble(),
        max_.asDouble(),
        normalStep().asDouble()
    };
    if (enabled_) {
        info.actions = AccessibilityAction::Increment | AccessibilityAction::Decrement;
    }
    return info;
}

auto AngleDial::performAccessibilityAction(AccessibilityAction action) -> bool {
    if (!enabled_) {
        return false;
    }

    switch (action) {
    case AccessibilityAction::Increment:
        static_cast<void>(incrementValue(false));
        return true;
    case AccessibilityAction::Decrement:
        static_cast<void>(decrementValue(false));
        return true;
    default:
        return false;
    }
}

void AngleDial::drawHueRing(
    GraphicContext& gc,
    const Vec2d& center,
    double outer_radius,
    double inner_radius,
    double alpha
) const {
    if (!(outer_radius > inner_radius) || inner_radius < 0.0) {
        return;
    }

    const double clamped_alpha = std::clamp(alpha, 0.0, 1.0);
    const auto& image = hueWheelImage();
    if (image == nullptr) {
        drawSegmentedHueRing(gc, center, outer_radius, inner_radius, clamped_alpha);
        return;
    }

    // Clip the interpolated image to the vector ring. This keeps the inner and
    // outer edges antialiased while avoiding flat angular color segments and
    // repeated path construction on every draw.
    gc.save();
    gc.beginPath();
    if (inner_radius > 0.0) {
        gc.addRingPath(center, outer_radius, inner_radius);
        gc.clipPathEvenOdd();
    } else {
        gc.addCirclePath(center, outer_radius);
        gc.clipPath();
    }
    gc.drawImage(
        *image,
        Rectd{
            center.x - outer_radius,
            center.y - outer_radius,
            outer_radius * 2.0,
            outer_radius * 2.0
        },
        static_cast<float>(clamped_alpha)
    );
    gc.restore();
}

} // namespace Grain
