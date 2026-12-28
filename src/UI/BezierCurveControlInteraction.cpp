#include <grain/UI/BezierCurveControl.hpp>

#include "LayoutUtils.hpp"

#include <grain/Platform/Window.hpp>
#include <grain/UI/MenuPopup.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <limits>
#include <optional>
#include <utility>

namespace Grain {
namespace {

auto hasFiniteEdges(const Rectd& rect) noexcept -> bool {
    return Detail::layoutHasDrawableArea(rect) && std::isfinite(rect.right())
        && std::isfinite(rect.bottom());
}

auto commandPressed(const Event& event) noexcept -> bool {
    return event.hasKeyModifier(KeyModifiers::Command) || event.hasKeyModifier(KeyModifiers::Super);
}

auto shortcutPressed(const Event& event) noexcept -> bool {
    return commandPressed(event) || event.hasKeyModifier(KeyModifiers::Control)
        || event.hasKeyModifier(KeyModifiers::Alt);
}

auto historyShortcutPressed(const Event& event) noexcept -> bool {
    return !event.hasKeyModifier(KeyModifiers::Alt)
        && (commandPressed(event) || event.hasKeyModifier(KeyModifiers::Control));
}

auto pointTypeForKey(KeyCode key) noexcept -> std::optional<BezierCurveControl::PointType> {
    using PointType = BezierCurveControl::PointType;
    switch (key) {
    case KeyCode::Num1:
        return PointType::Linear;
    case KeyCode::Num2:
        return PointType::Corner;
    case KeyCode::Num3:
        return PointType::Smooth1;
    case KeyCode::Num4:
        return PointType::Smooth2;
    case KeyCode::Num5:
        return PointType::Right;
    case KeyCode::Num6:
        return PointType::Left;
    default:
        return std::nullopt;
    }
}

auto constrainedDelta(Vec2d delta, const Event& event) noexcept -> Vec2d {
    if (event.hasKeyModifierOnly(KeyModifiers::Shift)) {
        if (std::abs(delta.x) >= std::abs(delta.y)) {
            delta.y = 0.0;
        } else {
            delta.x = 0.0;
        }
    }
    return delta;
}

auto zoomFactor(double delta) noexcept -> double {
    constexpr double kStep = 100.0;
    const double factor = delta >= 0.0 ? 1.0 / (1.0 + delta / kStep) : 1.0 - delta / kStep;
    return std::clamp(factor, 0.01, 100.0);
}

auto menuTag(BezierCurveControl::MenuAction action) noexcept -> std::uint64_t {
    return static_cast<std::uint64_t>(action);
}

auto disabledIf(bool disabled) noexcept -> PopupItemStatus {
    return disabled ? PopupItemStatus::Disabled : PopupItemStatus::None;
}

} // namespace

auto BezierCurveControl::handleEvent(const Event& event) -> bool {
    if (!enabled_ || !visible()) {
        return false;
    }
    if (deferEditOperation([this, event] { static_cast<void>(handleEvent(event)); })) {
        return true;
    }

    std::uint64_t serial = interaction_serial_;
    try {
        switch (event.type_) {
        case EventType::KeyDown:
            return handleKeyDown(event);
        case EventType::MouseButtonDown:
            if (event.mouse_button_ == MouseButton::Right) {
                return showContextMenu(event.mouse_pos_);
            }
            if (event.mouse_button_ == MouseButton::Left && interactionActive()) {
                static_cast<void>(clearInteraction(true));
                serial = interaction_serial_;
            }
            return handleMouseDown(event);
        case EventType::MouseMove:
            return handleMouseMove(event);
        case EventType::MouseButtonUp:
            return handleMouseUp(event);
        case EventType::MouseWheel:
            if (interactionActive()) {
                static_cast<void>(clearInteraction(true));
                serial = interaction_serial_;
            }
            return handleMouseWheel(event);
        default:
            return false;
        }
    } catch (...) {
        const auto error = std::current_exception();
        if (serial == interaction_serial_) {
            try {
                static_cast<void>(clearInteraction(true));
            } catch (...) {
                // Preserve the original callback exception.
            }
        }
        std::rethrow_exception(error);
    }
}

auto BezierCurveControl::handleKeyDown(const Event& event) -> bool {
    if (curve_ == nullptr) {
        return false;
    }
    if (event.key_ == KeyCode::Escape) {
        return clearInteraction(true);
    }
    if (historyShortcutPressed(event) && event.key_ == KeyCode::Z) {
        return event.hasKeyModifier(KeyModifiers::Shift) ? redo() : undo();
    }
    if (historyShortcutPressed(event) && event.key_ == KeyCode::Y
        && !event.hasKeyModifier(KeyModifiers::Shift)) {
        return redo();
    }
    if (event.key_ == KeyCode::A && commandPressed(event)) {
        return selectAllPoints();
    }
    if (shortcutPressed(event)) {
        return false;
    }

    switch (event.key_) {
    case KeyCode::Delete:
    case KeyCode::Backspace:
        return removeSelectedPoints() > 0;
    case KeyCode::Left:
        return scrollBy({-range_.width() * 0.5, 0.0});
    case KeyCode::Right:
        return scrollBy({range_.width() * 0.5, 0.0});
    case KeyCode::Up:
        return scrollBy({0.0, range_.height() * 0.5});
    case KeyCode::Down:
        return scrollBy({0.0, -range_.height() * 0.5});
    case KeyCode::F:
        return fitToView();
    case KeyCode::T:
        return alignSelectedPoints(Alignment::Top);
    case KeyCode::B:
        return alignSelectedPoints(Alignment::Bottom);
    case KeyCode::C:
        return alignSelectedPoints(Alignment::Center);
    case KeyCode::Z:
        return alignSelectedPoints(Alignment::No);
    case KeyCode::H:
        return horizontalCenterSelectedPoints();
    case KeyCode::V:
        return verticalCenterSelectedPoints();
    default:
        break;
    }

    if (const auto point_type = pointTypeForKey(event.key_); point_type.has_value()) {
        return setPointTypeOfSelectedPoints(*point_type);
    }
    if (event.character_ == U'+') {
        return zoomIn();
    }
    if (event.character_ == U'-') {
        return zoomOut();
    }
    return false;
}

auto BezierCurveControl::handleMouseDown(const Event& event) -> bool {
    if (event.mouse_button_ != MouseButton::Left || curve_ == nullptr
        || !std::isfinite(event.mouse_pos_.x) || !std::isfinite(event.mouse_pos_.y)
        || !layout_result_.bounds.contains(event.mouse_pos_) || !hasFiniteEdges(curveRect())) {
        return false;
    }

    const std::uint64_t serial = interaction_serial_;
    static_cast<void>(curve_->_update());
    drag_start_mouse_pos_ = event.mouse_pos_;
    drag_type_toggled_ = false;
    drag_rect_ = {};

    if (event.hasKeyModifierOnly(KeyModifiers::Alt)) {
        drag_mode_ = DragMode::Zoom;
        drag_start_range_ = range_;
        drag_pivot_ = posFromView(event.mouse_pos_);
        invalidate();
        emitAccessibilityState();
        return serial == interaction_serial_ && interactionActive();
    }

    Part part = Part::None;
    const auto hit_index = pointIndexAtPos(event.mouse_pos_, &part);
    if (hit_index >= 0) {
        auto* point = curve_->mutPointAtIndex(hit_index);
        if (point == nullptr) {
            return false;
        }
        const auto previous_modification = curve_->modificationCount();
        const auto previous_selection = selectionSnapshot();
        if (part == Part::Point) {
            if (event.hasKeyModifier(KeyModifiers::Shift)) {
                point->invertSelection();
            } else if (!point->isSelected()) {
                curve_->deselectAllPoints();
                static_cast<void>(point->select());
            }
        }

        drag_mode_ = part == Part::Left ? DragMode::Left
            : part == Part::Right       ? DragMode::Right
                                        : DragMode::Point;
        drag_point_index_ = hit_index;
        const auto anchor = tryPosToView(point->pos());
        const Vec2d origin = part == Part::Left ? point->pos() + point->left()
            : part == Part::Right               ? point->pos() + point->right()
                                                : point->pos();
        const auto origin_view = tryPosToView(origin);
        if (!anchor.has_value() || !origin_view.has_value()) {
            return false;
        }
        drag_anchor_view_ = *anchor;
        drag_origin_view_ = *origin_view;
        const Vec2d opposite = part == Part::Left ? point->pos() + point->right()
            : part == Part::Right                 ? point->pos() + point->left()
                                                  : point->pos();
        const auto opposite_view = tryPosToView(opposite);
        drag_opposite_length_valid_ = opposite_view.has_value();
        drag_opposite_length_ = drag_opposite_length_valid_
            ? opposite_view->distance(drag_anchor_view_)
            : 0.0;
        curve_->rememberAllPoints();
        static_cast<void>(commitChanges(previous_modification, previous_selection));
        return serial == interaction_serial_ && interactionActive();
    }

    if (bezier_curve_style_.curve_hit_radius > 0.0) {
        for (std::int32_t index = 1; index < curve_->pointCount(); ++index) {
            const auto model = segmentBezier(index - 1);
            std::array<Vec2d, 4> view;
            bool view_valid = true;
            for (std::size_t point_index = 0; point_index < view.size(); ++point_index) {
                const auto projected = tryPosToView(model.pos_[point_index]);
                if (!projected.has_value()) {
                    view_valid = false;
                    break;
                }
                view[point_index] = *projected;
            }
            if (!view_valid) {
                continue;
            }
            const Bezier view_bezier{view[0], view[1], view[2], view[3]};
            const double t
                = view_bezier.hit(event.mouse_pos_, bezier_curve_style_.curve_hit_radius);
            if (!std::isfinite(t) || t <= 0.0 || t >= 1.0
                || t == std::numeric_limits<double>::max()) {
                continue;
            }
            const float narrowed = static_cast<float>(t);
            if (!std::isfinite(narrowed) || narrowed <= 0.0F || narrowed >= 1.0F
                || !curve_->canSplitSegment(index - 1, narrowed)) {
                return false;
            }

            const auto previous_modification = curve_->modificationCount();
            const auto previous_selection = selectionSnapshot();
            curve_->deselectAllPoints();
            const bool split = curve_->split(index - 1, narrowed, true);
            static_cast<void>(curve_->_update());
            static_cast<void>(commitChanges(previous_modification, previous_selection));
            return split;
        }
    }

    const auto previous_modification = curve_->modificationCount();
    const auto previous_selection = selectionSnapshot();
    if (!event.hasKeyModifier(KeyModifiers::Shift)) {
        curve_->deselectAllPoints();
    }
    drag_mode_ = DragMode::Select;
    drag_point_index_ = -1;
    drag_rect_ = Rectd{event.mouse_pos_.x, event.mouse_pos_.y, 0.0, 0.0};
    curve_->rememberAllPoints();
    static_cast<void>(commitChanges(previous_modification, previous_selection));
    return serial == interaction_serial_ && interactionActive();
}

auto BezierCurveControl::handleMouseMove(const Event& event) -> bool {
    if (drag_mode_ == DragMode::None || curve_ == nullptr || !std::isfinite(event.mouse_pos_.x)
        || !std::isfinite(event.mouse_pos_.y)) {
        return false;
    }

    const std::uint64_t serial = interaction_serial_;
    const Vec2d view_delta = constrainedDelta(event.mouse_pos_ - drag_start_mouse_pos_, event);
    if (!std::isfinite(view_delta.x) || !std::isfinite(view_delta.y)) {
        return false;
    }

    if (drag_mode_ == DragMode::Select) {
        drag_rect_ = Rectd{
            drag_start_mouse_pos_.x,
            drag_start_mouse_pos_.y,
            event.mouse_pos_.x - drag_start_mouse_pos_.x,
            event.mouse_pos_.y - drag_start_mouse_pos_.y
        };
        drag_rect_.makePositiveSize();
        invalidate();
        const auto model_rect = rectFromView(drag_rect_);
        if (model_rect.has_value()) {
            const auto previous_modification = curve_->modificationCount();
            const auto previous_selection = selectionSnapshot();
            curve_->selectPointsInRect(*model_rect);
            static_cast<void>(commitChanges(previous_modification, previous_selection));
        }
        return serial == interaction_serial_ && interactionActive();
    }

    if (drag_mode_ == DragMode::Zoom) {
        const double factor_x = zoomFactor(view_delta.x);
        const double factor_y = zoomFactor(view_delta.y);
        static_cast<void>(updateRange(
            Boundsd{
                drag_pivot_.x + (drag_start_range_.min_x_ - drag_pivot_.x) * factor_x,
                drag_pivot_.y + (drag_start_range_.min_y_ - drag_pivot_.y) * factor_y,
                drag_pivot_.x + (drag_start_range_.max_x_ - drag_pivot_.x) * factor_x,
                drag_pivot_.y + (drag_start_range_.max_y_ - drag_pivot_.y) * factor_y
            }
        ));
        return serial == interaction_serial_ && interactionActive();
    }

    if (drag_mode_ == DragMode::Point) {
        const auto previous_modification = curve_->modificationCount();
        const auto previous_selection = selectionSnapshot();
        if (curve_->moveRememberedSelectedPoints(deltaFromView(view_delta))) {
            static_cast<void>(curve_->_update());
            static_cast<void>(commitChanges(previous_modification, previous_selection));
        }
        return serial == interaction_serial_ && interactionActive();
    }

    auto* point = curve_->mutPointAtIndex(drag_point_index_);
    if (point == nullptr) {
        static_cast<void>(clearInteraction(true));
        return false;
    }
    const auto previous_modification = curve_->modificationCount();
    const auto previous_selection = selectionSnapshot();
    const bool first_move = !drag_type_toggled_;
    drag_type_toggled_ = true;
    if (first_move && event.hasKeyModifierOnly(KeyModifiers::Control)) {
        const auto new_type
            = point->pointType() == PointType::Corner ? PointType::Smooth1 : PointType::Corner;
        static_cast<void>(point->setPointType(new_type));
    }

    const Vec2d new_origin = drag_origin_view_ + view_delta;
    const Vec2d relative = posFromView(new_origin) - point->pos();
    if (drag_mode_ == DragMode::Left) {
        point->setLeft(relative);
    } else {
        point->setRight(relative);
    }

    const bool update_opposite = point->isSmooth()
        && (point->pointType() != PointType::Smooth1 || drag_opposite_length_valid_);
    if (update_opposite) {
        Vec2d tangent = drag_anchor_view_ - new_origin;
        if (point->pointType() == PointType::Smooth1) {
            tangent.setLength(drag_opposite_length_);
        }
        const Vec2d opposite = posFromView(drag_anchor_view_ + tangent) - point->pos();
        if (drag_mode_ == DragMode::Left) {
            point->setRight(opposite);
        } else {
            point->setLeft(opposite);
        }
    }

    static_cast<void>(curve_->_update());
    static_cast<void>(commitChanges(previous_modification, previous_selection));
    return serial == interaction_serial_ && interactionActive();
}

auto BezierCurveControl::handleMouseUp(const Event& event) -> bool {
    if (event.mouse_button_ != MouseButton::Left || !interactionActive()) {
        return false;
    }
    return clearInteraction(true);
}

auto BezierCurveControl::makeContextMenu(
    Window& parent,
    std::vector<PopupItem> items,
    const Rectd& anchor,
    const Sized& size,
    const MenuPopupLayout& layout,
    const PopupOptions& options
) -> std::unique_ptr<MenuPopup> {
    return std::make_unique<MenuPopup>(parent, std::move(items), anchor, size, layout, options);
}

auto BezierCurveControl::finishContextMenuShow(MenuPopup* menu) -> bool {
    if (menu == nullptr || context_menu_.get() != menu) {
        return false;
    }
    if (context_menu_reset_pending_ || context_menu_hide_pending_) {
        processContextMenuCleanup();
        return false;
    }
    if (!menu->isVisible()) {
        resetContextMenu();
        return false;
    }
    return true;
}

auto BezierCurveControl::showContextMenu(const Vec2d& pos) -> bool {
    if (!enabled_ || !visible() || curve_ == nullptr || !std::isfinite(pos.x)
        || !std::isfinite(pos.y)) {
        return false;
    }
    static_cast<void>(clearInteraction(true));
    auto* window = hostWindow();
    if (window == nullptr) {
        return false;
    }

    resetContextMenu();
    if (context_menu_ != nullptr || context_menu_reset_pending_) {
        return false;
    }
    PopupOptions options;
    options.accepts_keyboard_focus = true;
    options.dismiss_on_outside_click = true;
    const bool has_points = curve_->hasPoints();
    const bool has_selection = selectedPointsCount() > 0;
    const std::vector<PopupItem> items{
        {.label = "Undo", .status = disabledIf(!canUndo()), .tag = menuTag(MenuAction::Undo)},
        {.label = "Redo", .status = disabledIf(!canRedo()), .tag = menuTag(MenuAction::Redo)},
        {.type = PopupItemType::Separator},
        {.label = "Linear",
         .status = disabledIf(!has_selection),
         .tag = menuTag(MenuAction::Linear)},
        {.label = "Corner",
         .status = disabledIf(!has_selection),
         .tag = menuTag(MenuAction::Corner)},
        {.label = "Smooth 1st degree",
         .status = disabledIf(!has_selection),
         .tag = menuTag(MenuAction::Smooth1)},
        {.label = "Smooth 2nd degree",
         .status = disabledIf(!has_selection),
         .tag = menuTag(MenuAction::Smooth2)},
        {.label = "Continue right",
         .status = disabledIf(!has_selection),
         .tag = menuTag(MenuAction::Right)},
        {.label = "Continue left",
         .status = disabledIf(!has_selection),
         .tag = menuTag(MenuAction::Left)},
        {.type = PopupItemType::Separator},
        {.label = "Delete",
         .status = disabledIf(!has_selection),
         .tag = menuTag(MenuAction::Delete)},
        {.type = PopupItemType::Separator},
        {.label = "Flip vertical",
         .status = disabledIf(!has_points),
         .tag = menuTag(MenuAction::FlipVertical)},
        {.label = "Align Top",
         .status = disabledIf(!has_selection),
         .tag = menuTag(MenuAction::AlignTop)},
        {.label = "Align Center",
         .status = disabledIf(!has_selection),
         .tag = menuTag(MenuAction::AlignCenter)},
        {.label = "Align Bottom",
         .status = disabledIf(!has_selection),
         .tag = menuTag(MenuAction::AlignBottom)},
        {.label = "Align Zero",
         .status = disabledIf(!has_selection),
         .tag = menuTag(MenuAction::AlignZero)},
    };

    const auto anchor = mapRectToRoot(Rectd{pos.x + 2.0, pos.y + 8.0, 0.0, 0.0});
    auto new_menu
        = makeContextMenu(*window, items, anchor, Sized{300.0, 420.0}, MenuPopupLayout{}, options);
    if (context_menu_ != nullptr || context_menu_reset_pending_) {
        return false;
    }
    context_menu_ = std::move(new_menu);
    if (context_menu_ == nullptr || !context_menu_->isSupported()) {
        resetContextMenu();
        return false;
    }

    static_cast<void>(context_menu_->selected.connect([this](std::uint64_t tag) {
        if (!enabled_ || !visible()) {
            return;
        }
        try {
            static_cast<void>(performMenuAction(static_cast<MenuAction>(tag)));
        } catch (...) {
            const auto error = std::current_exception();
            try {
                hideContextMenu();
            } catch (...) {
                // Preserve the action exception if menu cleanup also fails.
            }
            std::rethrow_exception(error);
        }
    }));
    auto* menu = context_menu_.get();
    try {
        menu->show();
    } catch (...) {
        const auto error = std::current_exception();
        try {
            static_cast<void>(finishContextMenuShow(menu));
        } catch (...) {
            // Preserve the presentation exception. Any request not serviced by
            // failed cleanup remains pending for the next safe operation.
        }
        std::rethrow_exception(error);
    }
    return finishContextMenuShow(menu);
}

auto BezierCurveControl::performMenuAction(MenuAction action) -> bool {
    if (curve_ == nullptr) {
        return false;
    }
    switch (action) {
    case MenuAction::Linear:
        return setPointTypeOfSelectedPoints(PointType::Linear);
    case MenuAction::Corner:
        return setPointTypeOfSelectedPoints(PointType::Corner);
    case MenuAction::Smooth1:
        return setPointTypeOfSelectedPoints(PointType::Smooth1);
    case MenuAction::Smooth2:
        return setPointTypeOfSelectedPoints(PointType::Smooth2);
    case MenuAction::Right:
        return setPointTypeOfSelectedPoints(PointType::Right);
    case MenuAction::Left:
        return setPointTypeOfSelectedPoints(PointType::Left);
    case MenuAction::Delete:
        return removeSelectedPoints() > 0;
    case MenuAction::FlipVertical:
        return flipVertical();
    case MenuAction::AlignTop:
        return alignSelectedPoints(Alignment::Top);
    case MenuAction::AlignCenter:
        return alignSelectedPoints(Alignment::Center);
    case MenuAction::AlignBottom:
        return alignSelectedPoints(Alignment::Bottom);
    case MenuAction::AlignZero:
        return alignSelectedPoints(Alignment::No);
    case MenuAction::Undo:
        return undo();
    case MenuAction::Redo:
        return redo();
    default:
        return false;
    }
}

auto BezierCurveControl::handleMouseWheel(const Event& event) -> bool {
    if (!std::isfinite(event.mouse_pos_.x) || !std::isfinite(event.mouse_pos_.y)
        || !std::isfinite(event.mouse_wheel_.x) || !std::isfinite(event.mouse_wheel_.y)
        || !layout_result_.bounds.contains(event.mouse_pos_)) {
        return false;
    }

    const auto rect = curveRect();
    if (!hasFiniteEdges(rect)) {
        return false;
    }
    if (commandPressed(event)) {
        if (event.mouse_wheel_.y == 0.0) {
            return false;
        }
        return zoomAt(posFromView(event.mouse_pos_), std::exp(event.mouse_wheel_.y * 0.05));
    }

    const Vec2d delta{
        -event.mouse_wheel_.x * range_.width() / rect.width,
        event.mouse_wheel_.y * range_.height() / rect.height
    };
    if (delta.x == 0.0 && delta.y == 0.0) {
        return false;
    }
    return scrollBy(delta);
}

} // namespace Grain
