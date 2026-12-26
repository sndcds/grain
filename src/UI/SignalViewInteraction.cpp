#include <grain/UI/SignalView.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

namespace Grain {

namespace {

[[nodiscard]] auto hasSamples(const std::shared_ptr<Signal>& signal) noexcept -> bool {
    return signal != nullptr && signal->hasData() && signal->sampleCount() > 0;
}

[[nodiscard]] auto commandPressed(const Event& event) noexcept -> bool {
    return event.hasKeyModifier(KeyModifiers::Command) || event.hasKeyModifier(KeyModifiers::Super);
}

[[nodiscard]] auto nonNegativeFinite(double value, double fallback) noexcept -> double {
    return std::isfinite(value) ? std::max(0.0, value) : fallback;
}

[[nodiscard]] auto
offsetIndex(int64_t base, double delta, int64_t minimum, int64_t maximum) noexcept -> int64_t {
    long double result = static_cast<long double>(base) + static_cast<long double>(delta);
    result
        = std::clamp(result, static_cast<long double>(minimum), static_cast<long double>(maximum));
    return static_cast<int64_t>(result);
}

[[nodiscard]] auto boundedRegionRange(const SignalRegion* region, int64_t last_sample) noexcept
    -> std::optional<SignalSampleRange> {
    if (region == nullptr || last_sample < 0) {
        return std::nullopt;
    }

    const int64_t left = std::clamp(region->left(), int64_t{0}, last_sample);
    const int64_t right = std::clamp(region->right(), int64_t{0}, last_sample);
    return right >= left ? std::optional<SignalSampleRange>{SignalSampleRange{left, right}}
                         : std::nullopt;
}

} // namespace

auto SignalView::onMouseEvent(const Event& event) -> bool {
    last_mouse_position_ = event.mouse_pos_;

    const Vec2d previous_scroll = scrollPosition();
    const double previous_zoom = zoom();

    if (event.type_ == EventType::MouseWheel) {
        if (commandPressed(event)) {
            const double factor = std::exp(event.mouse_wheel_.y * 0.05);
            zoomAt(event.mouse_pos_, factor);
            return true;
        }

        if (!insideContentViewport(event.mouse_pos_)) {
            return false;
        }

        const double delta = std::abs(event.mouse_wheel_.x) > std::abs(event.mouse_wheel_.y)
            ? event.mouse_wheel_.x
            : event.mouse_wheel_.y;
        const double multiplier = event.mouse_wheel_is_precise_ ? 1.0 : 4.0;
        if (delta != 0.0 && hasSamples(signal_) && zoom() > 0.0) {
            scrollBy({-delta * multiplier / zoom(), 0.0});
        }
        return true;
    }

    if (Viewport::onMouseEvent(event)) {
        rebuildRegionLayout();
        emitViewportChange(previous_scroll, previous_zoom);
        return true;
    }

    switch (event.type_) {
    case EventType::MouseButtonDown: {
        if (event.mouse_button_ != MouseButton::Left || !insideContentViewport(event.mouse_pos_)
            || !hasSamples(signal_)) {
            return false;
        }

        cancelDrag();
        drag_start_position_ = event.mouse_pos_;
        drag_start_scroll_position_ = scrollPosition();

        if (commandPressed(event)) {
            drag_mode_ = DragMode::ZoomX;
            drag_start_zoom_ = zoom();
            return true;
        }

        if (event.hasKeyModifier(KeyModifiers::Alt) && event.hasKeyModifier(KeyModifiers::Shift)) {
            drag_mode_ = DragMode::ZoomY;
            drag_start_vertical_scale_ = vertical_scale_;
            return true;
        }

        rebuildRegionLayout();
        const double edge_slop = nonNegativeFinite(signal_style_.region_edge_hit_slop, 8.0);

        if (show_regions_) {
            for (auto iterator = region_layout_.rbegin(); iterator != region_layout_.rend();
                 ++iterator) {
                if (!iterator->handle.contains(event.mouse_pos_)) {
                    continue;
                }

                SignalRegion* region = iterator->region;
                setCurrentRegion(region);
                if (!region->isLocked()) {
                    if (const auto bounded = boundedRegionRange(region, lastSampleIndex());
                        bounded.has_value()) {
                        drag_mode_ = DragMode::RegionMove;
                        drag_original_range_ = *bounded;
                    }
                }
                return true;
            }
        }

        if (show_regions_ && canEditRegion()) {
            if (const auto bounded = boundedRegionRange(current_region_, lastSampleIndex());
                bounded.has_value()) {
                if (current_region_->left() == current_region_->right()) {
                    const double endpoint = regionLeftX();
                    if (std::abs(event.mouse_pos_.x - endpoint) < edge_slop) {
                        drag_mode_ = event.mouse_pos_.x < endpoint ? DragMode::RegionLeft
                                                                   : DragMode::RegionRight;
                        drag_original_range_ = *bounded;
                        return true;
                    }
                } else {
                    const double left_distance = std::abs(event.mouse_pos_.x - regionLeftX());
                    const double right_distance = std::abs(event.mouse_pos_.x - regionRightX());

                    if (left_distance < edge_slop && left_distance <= right_distance) {
                        drag_mode_ = DragMode::RegionLeft;
                        drag_original_range_ = *bounded;
                        return true;
                    }
                    if (right_distance < edge_slop && right_distance < left_distance) {
                        drag_mode_ = DragMode::RegionRight;
                        drag_original_range_ = *bounded;
                        return true;
                    }
                }
            }
        }

        if (can_select_) {
            const int64_t previous_anchor = selection_anchor_;
            const int64_t previous_focus = selection_focus_;
            selection_anchor_ = sampleIndexFromViewX(event.mouse_pos_.x);
            selection_focus_ = -1;
            drag_mode_ = DragMode::Select;

            if (previous_anchor != selection_anchor_ || previous_focus != selection_focus_) {
                selectionChanged.emit();
                emitAccessibilityChange();
            }
            requestRedraw();
            return true;
        }

        return false;
    }

    case EventType::MouseMove: {
        if (drag_mode_ == DragMode::None) {
            return false;
        }
        if (!hasSamples(signal_)) {
            cancelDrag();
            return false;
        }

        switch (drag_mode_) {
        case DragMode::ZoomX: {
            const double delta_x = event.mouse_pos_.x - drag_start_position_.x;
            if (!std::isfinite(delta_x) || drag_start_zoom_ <= 0.0) {
                return true;
            }

            const Vec2d old_scroll = scrollPosition();
            const double old_zoom = zoom();
            const double anchor_sample
                = drag_start_scroll_position_.x + drag_start_position_.x / drag_start_zoom_;

            fit_to_view_ = false;
            Viewport::setZoom(drag_start_zoom_ * std::exp(delta_x * 0.01));
            const double new_zoom = zoom();
            Viewport::setScrollPosition(
                {anchor_sample - drag_start_position_.x / new_zoom, drag_start_scroll_position_.y}
            );
            updateContentSize();
            rebuildRegionLayout();
            emitViewportChange(old_scroll, old_zoom);
            return true;
        }

        case DragMode::ZoomY: {
            const double delta_y = event.mouse_pos_.y - drag_start_position_.y;
            if (std::isfinite(delta_y)) {
                static_cast<void>(
                    setVerticalScale(drag_start_vertical_scale_ * std::exp(-delta_y * 0.01))
                );
            }
            return true;
        }

        case DragMode::Select: {
            const int64_t new_focus = sampleIndexFromViewX(event.mouse_pos_.x);
            if (new_focus != selection_focus_) {
                selection_focus_ = new_focus;
                requestRedraw();
                selectionChanged.emit();
                emitAccessibilityChange();
            }
            return true;
        }

        case DragMode::RegionLeft:
        case DragMode::RegionRight:
        case DragMode::RegionMove: {
            if (current_region_ == nullptr || signal_ == nullptr
                || !signal_->ownsRegion(current_region_)) {
                cancelDrag();
                return false;
            }
            if (current_region_->isLocked()) {
                cancelDrag();
                return false;
            }

            const double delta = std::round((event.mouse_pos_.x - drag_start_position_.x) / zoom());
            if (!std::isfinite(delta)) {
                return true;
            }

            SignalSampleRange new_range = drag_original_range_;
            if (drag_mode_ == DragMode::RegionLeft) {
                new_range.left
                    = offsetIndex(drag_original_range_.left, delta, 0, drag_original_range_.right);
            } else if (drag_mode_ == DragMode::RegionRight) {
                new_range.right = offsetIndex(
                    drag_original_range_.right,
                    delta,
                    drag_original_range_.left,
                    lastSampleIndex()
                );
            } else {
                const int64_t region_length = static_cast<int64_t>(drag_original_range_.length());
                const int64_t maximum_left = lastSampleIndex() - (region_length - 1);
                const int64_t new_left
                    = offsetIndex(drag_original_range_.left, delta, 0, maximum_left);
                new_range = {new_left, new_left + region_length - 1};
            }

            if (current_region_->setRange(new_range)) {
                rebuildRegionLayout();
                requestRedraw();
                regionEdited.emit(current_region_);
                emitAccessibilityChange();
            }
            return true;
        }

        case DragMode::None:
            return false;
        }
        return false;
    }

    case EventType::MouseButtonUp: {
        if (event.mouse_button_ != MouseButton::Left || drag_mode_ == DragMode::None) {
            return false;
        }

        if (drag_mode_ == DragMode::Select && !hasSelection()) {
            removeSelection();
        }
        cancelDrag();
        requestRedraw();
        return true;
    }

    default:
        return false;
    }
}

auto SignalView::onKeyEvent(const Event& event) -> bool {
    if (event.type_ != EventType::KeyDown) {
        return false;
    }

    const auto move_current_region = [this](int64_t delta) {
        if (current_region_ == nullptr || signal_ == nullptr
            || !signal_->ownsRegion(current_region_) || current_region_->isLocked()) {
            return false;
        }

        const auto original = boundedRegionRange(current_region_, lastSampleIndex());
        if (!original.has_value()) {
            return false;
        }

        const int64_t region_length = static_cast<int64_t>(original->length());
        const int64_t maximum_left = lastSampleIndex() - (region_length - 1);
        const int64_t new_left
            = offsetIndex(original->left, static_cast<double>(delta), 0, maximum_left);
        if (!current_region_->setRange({new_left, new_left + region_length - 1})) {
            return false;
        }

        rebuildRegionLayout();
        requestRedraw();
        regionEdited.emit(current_region_);
        emitAccessibilityChange();
        return true;
    };

    switch (event.key_) {
    case KeyCode::Left:
        if (event.hasKeyModifier(KeyModifiers::Alt)) {
            return move_current_region(-1);
        }
        scrollLeft();
        return hasSamples(signal_);

    case KeyCode::Right:
        if (event.hasKeyModifier(KeyModifiers::Alt)) {
            return move_current_region(1);
        }
        scrollRight();
        return hasSamples(signal_);

    case KeyCode::Home:
        centerAtIndex(0);
        return hasSamples(signal_);

    case KeyCode::End:
        centerAtIndex(lastSampleIndex());
        return hasSamples(signal_);

    case KeyCode::Num1:
    case KeyCode::Num2:
    case KeyCode::Num3:
    case KeyCode::Num4:
    case KeyCode::Num5:
    case KeyCode::Num6:
    case KeyCode::Num7:
    case KeyCode::Num8: {
        const int32_t requested_channel
            = static_cast<int32_t>(event.key_) - static_cast<int32_t>(KeyCode::Num1);
        if (signal_ == nullptr || !signal_->hasChannelAndData(requested_channel)) {
            return false;
        }
        static_cast<void>(setChannel(requested_channel));
        return true;
    }

    case KeyCode::R:
        if (current_region_ == nullptr) {
            return false;
        }
        zoomRegion();
        return true;

    case KeyCode::F:
        zoomFit();
        return hasSamples(signal_);

    case KeyCode::S:
        if (current_region_ == nullptr) {
            return false;
        }
        showRegionLeft();
        return true;

    case KeyCode::E:
        if (current_region_ == nullptr) {
            return false;
        }
        showRegionRight();
        return true;

    case KeyCode::I:
        return setRegionLeftToMouseX();

    case KeyCode::O:
        return setRegionRightToMouseX();

    case KeyCode::N:
        return addRegionAtSelection() != nullptr;

    case KeyCode::L:
        if (current_region_ == nullptr) {
            return false;
        }
        toggleRegionLock();
        return true;

    case KeyCode::Escape:
        if (selection_anchor_ < 0 && selection_focus_ < 0) {
            return false;
        }
        removeSelection();
        return true;

    case KeyCode::Delete:
        return removeCurrentRegion();

    default:
        break;
    }

    if (event.character_ == U'+' || event.character_ == U'=') {
        zoomIn();
        return hasSamples(signal_);
    }
    if (event.character_ == U'-' || event.character_ == U'_') {
        zoomOut();
        return hasSamples(signal_);
    }

    return false;
}

void SignalView::onInteractionCancelled() {
    if (drag_mode_ == DragMode::Select && !hasSelection()) {
        removeSelection();
    }
    cancelDrag();
    Viewport::onInteractionCancelled();
    requestRedraw();
}

void SignalView::cancelDrag() {
    drag_mode_ = DragMode::None;
    drag_original_range_ = {};
    drag_start_position_ = {};
    drag_start_scroll_position_ = {};
    drag_start_vertical_scale_ = vertical_scale_;
    drag_start_zoom_ = zoom();
}

auto SignalView::insideContentViewport(const Vec2d& position) const noexcept -> bool {
    const Sized size = contentViewportSize();
    return position.x >= 0.0 && position.y >= 0.0 && position.x < size.width
        && position.y < size.height;
}

} // namespace Grain
