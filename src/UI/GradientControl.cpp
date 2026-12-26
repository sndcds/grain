#include <grain/UI/GradientControl.hpp>

#include "ControlLayout.hpp"
#include "LayoutUtils.hpp"

#include <grain/UI/MenuPopup.hpp>

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

namespace Grain {
namespace {

constexpr float kPositionEpsilon = 1.0e-6F;

void recordError(std::exception_ptr& target) {
    if (target == nullptr) {
        target = std::current_exception();
    }
}

} // namespace

GradientControl::GradientControl() {
    style_.visual = defaultGradientControlVisualStyle();
    setCanGetFocus(true);
}

GradientControl::~GradientControl() {
    context_menu_.reset();
}

void GradientControl::prepareForDestruction() {
    context_menu_.reset();
    clearInteraction(false);
    UIElement::prepareForDestruction();
}

void GradientControl::layoutSizing() {
    layout_result_.intrinsic_size = {240.0, 48.0};
}

auto GradientControl::contentBounds() const -> Rectd {
    return Detail::controlContentRect(layout_result_.bounds, style_.element.padding);
}

auto GradientControl::gradientRect() const -> Rectd {
    const auto content = contentBounds();
    return {
        content.x + kSideInset,
        content.y,
        std::max(0.0, content.width - 2.0 * kSideInset),
        std::max(0.0, content.height - kStopStripHeight)
    };
}

auto GradientControl::spotsRect() const -> Rectd {
    const auto content = contentBounds();
    const double gradient_height = std::max(0.0, content.height - kStopStripHeight);
    return {
        content.x,
        content.y + gradient_height,
        std::max(0.0, content.width),
        std::min(kStopStripHeight, std::max(0.0, content.height))
    };
}

auto GradientControl::viewPosToX(float pos) const -> double {
    const auto rect = gradientRect();
    if (!std::isfinite(pos)) {
        return rect.x;
    }
    return rect.x + static_cast<double>(std::clamp(pos, 0.0F, 1.0F)) * rect.width;
}

auto GradientControl::viewXToPos(double x) const -> double {
    const auto rect = gradientRect();
    if (!std::isfinite(x) || rect.width < 1.0) {
        return 0.0;
    }
    return std::clamp((x - rect.x) / rect.width, 0.0, 1.0);
}

auto GradientControl::stopRect(std::int32_t index) const -> Rectd {
    const auto* stop = gradient_.stopPtrAtIndex(index);
    if (stop == nullptr) {
        return {};
    }

    const auto spots = spotsRect();
    return {
        viewPosToX(stop->pos()) - kSpotIconWidth * 0.5,
        spots.y,
        kSpotIconWidth,
        kSpotIconHeight
    };
}

auto GradientControl::stopIndexAtPos(const Vec2d& pos) const -> std::int32_t {
    if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !layout_result_.bounds.contains(pos)) {
        return -1;
    }

    // Later stops are drawn last, so hit-test them first when icons overlap.
    for (std::int32_t index = gradient_.lastStopIndex(); index >= 0; --index) {
        if (stopRect(index).contains(pos)) {
            return index;
        }
    }
    return -1;
}

auto GradientControl::selectionState() const -> std::vector<bool> {
    std::vector<bool> result;
    result.reserve(static_cast<std::size_t>(gradient_.stopCount()));
    for (std::int32_t index = 0; index < gradient_.stopCount(); ++index) {
        const auto* stop = gradient_.stopPtrAtIndex(index);
        result.push_back(stop != nullptr && stop->isSelected());
    }
    return result;
}

auto GradientControl::commitSelectionChange(const std::vector<bool>& previous) -> bool {
    if (previous == selectionState()) {
        return false;
    }
    invalidate();
    selectionChanged.emit();
    return true;
}

auto GradientControl::commitGradientChange() -> bool {
    gradient_.sortStops();
    invalidate();
    gradientChanged.emit();
    return true;
}

auto GradientControl::sortedStops(const Gradient& gradient) const
    -> std::vector<const GradientStop*> {
    std::vector<const GradientStop*> result;
    result.reserve(gradient.stops_.size());
    for (const auto& stop : gradient.stops_) {
        result.push_back(&stop);
    }
    std::stable_sort(
        result.begin(),
        result.end(),
        [](const GradientStop* left, const GradientStop* right) {
            return left->pos() < right->pos();
        }
    );
    return result;
}

auto GradientControl::gradientContentEquals(const Gradient& other) const -> bool {
    if (gradient_.colorSpace() != other.colorSpace()
        || gradient_.blendMode() != other.blendMode()) {
        return false;
    }

    const auto left_stops = sortedStops(gradient_);
    const auto right_stops = sortedStops(other);
    if (left_stops.size() != right_stops.size()) {
        return false;
    }

    for (std::size_t index = 0; index < left_stops.size(); ++index) {
        const auto* left = left_stops[index];
        const auto* right = right_stops[index];
        if (left->pos_ != right->pos_ || left->colors_ != right->colors_
            || left->step_count_ != right->step_count_ || left->two_colored_ != right->two_colored_
            || left->blend_mode_ != right->blend_mode_
            || left->level_curve_values_ != right->level_curve_values_) {
            return false;
        }
    }
    return true;
}

auto GradientControl::selectionEquals(const Gradient& other) const -> bool {
    const auto left_stops = sortedStops(gradient_);
    const auto right_stops = sortedStops(other);
    if (left_stops.size() != right_stops.size()) {
        return false;
    }

    for (std::size_t index = 0; index < left_stops.size(); ++index) {
        if (left_stops[index]->selected_ != right_stops[index]->selected_
            || left_stops[index]->second_active_ != right_stops[index]->second_active_) {
            return false;
        }
    }
    return true;
}

auto GradientControl::setGradient(const Gradient& gradient) -> bool {
    if (&gradient == &gradient_) {
        return false;
    }

    const bool content_changed = !gradientContentEquals(gradient);
    const bool selection_changed = !selectionEquals(gradient);
    if (!content_changed && !selection_changed) {
        return false;
    }

    gradient_.set(&gradient);
    gradient_.setBlendMode(gradient.blendMode());
    gradient_.sortStops();
    if (!content_changed) {
        invalidate();
        selectionChanged.emit();
        return true;
    }

    static_cast<void>(commitGradientChange());
    if (selection_changed) {
        selectionChanged.emit();
    }
    return true;
}

auto GradientControl::resetGradient() -> bool {
    Gradient default_gradient;
    default_gradient.setColorSpace(gradient_.colorSpace());
    default_gradient.setBlendMode(gradient_.blendMode());
    default_gradient.addStop(0.0F, Color::black());
    default_gradient.addStop(0.5F, Color(1.0F, 0.0F, 0.4F, 1.0F), Color(0.2F, 0.0F, 1.0F, 0.5F));
    default_gradient.addStop(0.8F, Color(0.2F, 0.9F, 0.3F, 1.0F));
    default_gradient.addStop(1.0F, Color::white());
    if (default_gradient.stopCount() != 4) {
        return false;
    }
    return setGradient(default_gradient);
}

auto GradientControl::selectAllStops() -> bool {
    const auto previous = selectionState();
    gradient_.selectAllStops();
    return commitSelectionChange(previous);
}

auto GradientControl::revertStopSelection() -> bool {
    const auto previous = selectionState();
    gradient_.revertStopSelection();
    return commitSelectionChange(previous);
}

auto GradientControl::selectEachSecondStop() -> bool {
    const auto previous = selectionState();
    gradient_.selectStopEach(2);
    return commitSelectionChange(previous);
}

auto GradientControl::distributeSelectedStops() -> bool {
    gradient_.sortStops();

    const std::int32_t first_index = gradient_.firstSelectedStopIndex();
    const std::int32_t last_index = gradient_.lastSelectedStopIndex();
    if (first_index < 0 || last_index <= first_index) {
        return false;
    }

    // Distribution covers the complete selected index range, including
    // unselected stops between its endpoints. The denominator must therefore
    // use that range rather than the number of selected stops.
    const std::int32_t range = last_index - first_index + 1;
    if (range <= 2) {
        return false;
    }

    const auto* first = gradient_.stopPtrAtIndex(first_index);
    const auto* last = gradient_.stopPtrAtIndex(last_index);
    if (first == nullptr || last == nullptr) {
        return false;
    }

    const float first_pos = first->pos();
    const float step = (last->pos() - first_pos) / static_cast<float>(range - 1);
    bool changed = false;
    for (std::int32_t index = first_index + 1; index < last_index; ++index) {
        auto* stop = gradient_.mutStopPtrAtIndex(index);
        if (stop == nullptr) {
            continue;
        }
        const float new_pos = first_pos + step * static_cast<float>(index - first_index);
        if (stop->pos() != new_pos) {
            static_cast<void>(stop->setPos(new_pos));
            changed = true;
        }
    }

    if (!changed) {
        return false;
    }
    gradient_.needsUpdate();
    return commitGradientChange();
}

auto GradientControl::stretchStops() -> bool {
    gradient_.sortStops();
    if (gradient_.stopCount() < 2) {
        return false;
    }

    const auto* first = gradient_.stopPtrAtIndex(0);
    const auto* last = gradient_.stopPtrAtIndex(gradient_.lastStopIndex());
    if (first == nullptr || last == nullptr) {
        return false;
    }

    const float first_pos = first->pos();
    const float range = last->pos() - first_pos;
    if (range <= kPositionEpsilon) {
        return false;
    }

    bool changed = false;
    for (std::int32_t index = 0; index < gradient_.stopCount(); ++index) {
        auto* stop = gradient_.mutStopPtrAtIndex(index);
        if (stop == nullptr) {
            continue;
        }
        const float new_pos = (stop->pos() - first_pos) / range;
        if (stop->pos() != new_pos) {
            static_cast<void>(stop->setPos(new_pos));
            changed = true;
        }
    }

    if (!changed) {
        return false;
    }
    gradient_.needsUpdate();
    return commitGradientChange();
}

auto GradientControl::flipStops() -> bool {
    if (gradient_.stopCount() < 2) {
        return false;
    }

    bool changed = false;
    for (std::int32_t index = 0; index < gradient_.stopCount(); ++index) {
        auto* stop = gradient_.mutStopPtrAtIndex(index);
        if (stop == nullptr) {
            continue;
        }
        const float new_pos = 1.0F - stop->pos();
        if (stop->pos() != new_pos) {
            static_cast<void>(stop->setPos(new_pos));
            changed = true;
        }
    }

    if (!changed) {
        return false;
    }
    gradient_.needsUpdate();
    return commitGradientChange();
}

auto GradientControl::removeSelectedStops() -> bool {
    if (gradient_.removeSelectedStops() == 0) {
        return false;
    }
    static_cast<void>(commitGradientChange());
    selectionChanged.emit();
    return true;
}

auto GradientControl::setSelectedStopsTwoColored(bool two_colored) -> bool {
    if (!gradient_.setColorModeOfSetectedStops(two_colored)) {
        return false;
    }
    return commitGradientChange();
}

auto GradientControl::setSelectedColor(const Color& color, std::int32_t part) -> bool {
    if (part < 0 || part > 1) {
        return false;
    }

    bool changed = false;
    for (std::int32_t index = 0; index < gradient_.stopCount(); ++index) {
        const auto* stop = gradient_.stopPtrAtIndex(index);
        if (stop == nullptr || !stop->isSelected()) {
            continue;
        }

        const bool changes_mode = part == 1 && !stop->isTwoColored();
        if (!changes_mode && stop->color(part) == color) {
            continue;
        }
        if (gradient_.setColorAtIndex(index, part, color)) {
            changed = true;
        }
    }

    return changed ? commitGradientChange() : false;
}

auto GradientControl::setSelectedStepCount(std::int32_t step_count) -> bool {
    const std::int32_t clamped = std::clamp<std::int32_t>(step_count, 0, 32);
    bool needed = false;
    for (std::int32_t index = 0; index < gradient_.stopCount(); ++index) {
        const auto* stop = gradient_.stopPtrAtIndex(index);
        if (stop != nullptr && stop->isSelected() && stop->stepCount() != clamped) {
            needed = true;
            break;
        }
    }

    if (!needed || !gradient_.setStepCountOfSelectedStops(clamped)) {
        return false;
    }
    return commitGradientChange();
}

auto GradientControl::performMenuAction(MenuAction action) -> bool {
    switch (action) {
    case MenuAction::Reset:
        return resetGradient();
    case MenuAction::SelectAll:
        return selectAllStops();
    case MenuAction::RevertSelection:
        return revertStopSelection();
    case MenuAction::SelectEachSecond:
        return selectEachSecondStop();
    case MenuAction::Distribute:
        return distributeSelectedStops();
    case MenuAction::Stretch:
        return stretchStops();
    case MenuAction::Flip:
        return flipStops();
    case MenuAction::DeleteSelected:
        return removeSelectedStops();
    case MenuAction::SingleColor:
        return setSelectedStopsTwoColored(false);
    case MenuAction::TwoColors:
        return setSelectedStopsTwoColored(true);
    }
    return false;
}

auto GradientControl::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::Group;
}

auto GradientControl::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Component::accessibilityInfo();
    if (enabled_ && visible() && !interaction_active_) {
        info.actions = AccessibilityAction::SelectAll | AccessibilityAction::ShowMenu;
    }
    return info;
}

auto GradientControl::performAccessibilityAction(AccessibilityAction action) -> bool {
    if (!enabled_ || !visible() || interaction_active_) {
        return false;
    }

    switch (action) {
    case AccessibilityAction::SelectAll:
        static_cast<void>(selectAllStops());
        return true;
    case AccessibilityAction::ShowMenu:
        return showContextMenu(layout_result_.bounds.center());
    default:
        return false;
    }
}

void GradientControl::onInteractionCancelled() {
    std::exception_ptr error;
    if (context_menu_ != nullptr) {
        try {
            context_menu_->hide();
        } catch (...) {
            recordError(error);
        }
    }
    try {
        clearInteraction();
    } catch (...) {
        recordError(error);
    }
    try {
        Component::onInteractionCancelled();
    } catch (...) {
        recordError(error);
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void GradientControl::clearInteraction(bool emit_change) {
    const bool was_active = interaction_active_;
    ++interaction_serial_;
    interaction_active_ = false;
    drag_started_ = false;
    drag_start_x_ = 0.0;
    if (emit_change && was_active && enabled_) {
        emitAccessibilityChange();
    }
}

} // namespace Grain
