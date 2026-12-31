#include <grain/UI/LayoutEngine.hpp>
#include <grain/UI/LayoutStyle.hpp>
#include <grain/UI/UIElement.hpp>
#include <grain/UI/UIStyles.hpp>
#include <grain/UI/View.hpp>

#include "LayoutUtils.hpp"

#include <grain/Input/Event.hpp>
#include <grain/Platform/Platform.hpp>

#include <grain/Math/Random.hpp>

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <ranges>

namespace Grain {
class View::Impl {
  public:
    std::unique_ptr<Platform::View> platform_view_;

    Impl();
    ~Impl();
};

View::Impl::Impl() = default;
View::Impl::~Impl() = default;

View::View() : impl_(std::make_unique<Impl>()) {}

View::~View() {
    prepareForDestructionFromDestructor();
}

void View::prepareForDestruction() {
    // Invalidate adapters before detaching the native root. The base check
    // aborts off-main before any native release or derived/member teardown
    // initiated by an owner. Detach even when a public callback throws.
    std::exception_ptr error;
    try {
        UIElement::prepareForDestruction();
    } catch (...) {
        error = std::current_exception();
    }
    if (impl_ != nullptr && impl_->platform_view_ != nullptr) {
        try {
            impl_->platform_view_->detach();
        } catch (...) {
            if (error == nullptr) {
                error = std::current_exception();
            }
        }
    }
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void View::prepareForDestructionFromDestructor() noexcept {
    UIElement::prepareForDestructionFromDestructor();
    if (impl_ != nullptr && impl_->platform_view_ != nullptr) {
        impl_->platform_view_->detach();
    }
}

auto View::rootView() -> View* {

    View* view = this;

    while (auto* parent = view->parentView()) {
        view = parent;
    }

    return view;
}

auto View::rootView() const -> const View* {

    const View* view = this;

    while (const auto* parent = view->parentView()) {
        view = parent;
    }

    return view;
}

//------------------------------------------------------------------------------
//  Focus
//------------------------------------------------------------------------------

void View::setFocused(bool focused) {
    UIElement::setFocused(focused);
}

void View::setCanGetFocus(bool can_get_focus) {
    UIElement::setCanGetFocus(can_get_focus);
}

void View::onCanGetFocusChanged(bool can_get_focus) {
    if (!can_get_focus && focused_) {
        updateFocusedElement(nullptr);
    }
}

void View::setVisible(bool visible) {
    UIElement::setVisible(visible);
}

void View::onVisibleChanged(bool visible) {
    if (!visible) {
        cancelInteraction(this);
    }
}

void View::invalidate() {
    requestRedraw();
}

void View::setStyle(const LayoutViewStyle& style) {
    if (style_ == style) {
        return;
    }

    const bool layout_changed = Detail::layoutViewAffectsLayout(style_, style);
    style_ = style;

    if (layout_changed) {
        requestLayout();
    } else {
        requestRedraw();
    }
}

void View::setBackground() {
    auto style = style_;
    const auto palette = effectivePalette();
    style.background =
        palette.background.value_or(palette.surface.value_or(style.background));
    setStyle(style);
}

void View::setTransparent() {
    auto style = style_;
    style.background = Color::transparent();
    setStyle(style);
}

void View::setPaletteOverride(std::optional<UIPalette> palette) {
    if (palette_override_ == palette) {
        return;
    }
    palette_override_ = std::move(palette);
    notifyPaletteChanged();
}

void View::notifyPaletteChanged() {
    traverse([this](UIElement& element) {
        element.onPaletteChanged(element.effectivePalette());
        return true;
    });
    requestRedraw();
}

void View::notifyThemeChanged() {
    UIElement::notifyThemeChanged();
    for (auto& child : children_) {
        if (child != nullptr) {
            child->notifyThemeChanged();
        }
    }
    requestRedraw();
}

void View::onPaletteChanged(const UIPalette& palette) {
    (void)palette;
    requestRedraw();
    paletteChanged.emit();
}

auto View::canRemoveChild(const UIElement* child) const noexcept -> bool {
    static_cast<void>(child);
    return true;
}

auto View::removeChild(UIElement* child) -> bool {
    if (child == nullptr) {
        return false;
    }
    if (!Platform::isMainThread()) {
        std::abort();
    }
    if (!canRemoveChild(child)) {
        return false;
    }

    const auto it =
        std::find_if(children_.begin(), children_.end(),
                     [child](const auto& candidate) { return candidate.get() == child; });

    if (it == children_.end()) {
        return false;
    }

    auto removed = std::move(*it);
    children_.erase(it);
    markAccessibilityHierarchyDirty();
    requestLayout();

    cancelInteraction(removed.get());
    removed->prepareForDestruction();
    removed.reset();
    return true;
}

void View::removeAllChildren() {
    if (children_.empty()) {
        return;
    }
    if (!Platform::isMainThread()) {
        std::abort();
    }

    std::size_t preserved_count = 0;
    for (const auto& child : children_) {
        if (!canRemoveChild(child.get())) {
            ++preserved_count;
        }
    }
    std::vector<std::unique_ptr<UIElement>> preserved;
    preserved.reserve(preserved_count);

    auto removed = std::move(children_);
    children_.clear();
    for (auto& child : removed) {
        if (!canRemoveChild(child.get())) {
            preserved.push_back(std::move(child));
        }
    }
    children_ = std::move(preserved);
    markAccessibilityHierarchyDirty();
    requestLayout();

    std::exception_ptr error;
    for (auto& child : removed) {
        if (child == nullptr) {
            continue;
        }
        cancelInteraction(child.get());
        try {
            child->prepareForDestruction();
        } catch (...) {
            if (error == nullptr) {
                error = std::current_exception();
            }
        }
    }

    removed.clear();
    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

void View::attach() {
    if (impl_->platform_view_ != nullptr) {
        return;
    }

    impl_->platform_view_ = Platform::createView(this);
}

auto View::platformView() -> Platform::View* {
    if (impl_ == nullptr) {
        return nullptr;
    }

    return impl_->platform_view_.get();
}

void View::focusNextElement(bool reverse) {

    auto* root = rootView();

    if (root != this) {
        root->focusNextElement(reverse);
        return;
    }

    std::vector<UIElement*> candidates;
    bool needs_ordering = false;

    root->traverse([&](UIElement& element) {
        bool is_visible = true;

        // An element is eligible only if all its parent Views
        // are visible as well.
        auto* ancestor = &element;

        while (ancestor != nullptr) {
            if (auto* view = ancestor->asView()) {
                if (!view->visible()) {
                    is_visible = false;
                    break;
                }
            }

            ancestor = ancestor->parent();
        }

        if (is_visible && element.canGetFocus()) {
            candidates.push_back(&element);
            needs_ordering = needs_ordering || element.focusOrder() != 0;
        }

        return true;
    });

    if (candidates.empty()) {
        root->updateFocusedElement(nullptr);
        return;
    }

    if (needs_ordering) {
        // stable_sort preserves depth-first tree order for equal focus orders.
        std::stable_sort(candidates.begin(), candidates.end(),
                         [](const UIElement* lhs, const UIElement* rhs) {
                             return lhs->focusOrder() < rhs->focusOrder();
                         });
    }

    auto it = std::find(candidates.begin(), candidates.end(), root->focused_element_);

    std::size_t next_index = 0;

    if (it == candidates.end()) {
        next_index = reverse ? candidates.size() - 1 : 0;
    } else {
        const auto current_index = static_cast<std::size_t>(std::distance(candidates.begin(), it));

        if (reverse) {
            next_index = current_index == 0 ? candidates.size() - 1 : current_index - 1;
        } else {
            next_index = (current_index + 1) % candidates.size();
        }
    }

    root->updateFocusedElement(candidates[next_index]);
}

void View::updateHoveredComponent(Component* component) {
    if (hovered_component_ == component) {
        return;
    }

    if (hovered_component_ != nullptr) {
        hovered_component_->setHovered(false);
    }

    hovered_component_ = component;

    if (hovered_component_ != nullptr) {
        hovered_component_->setHovered(true);
    }
}

void View::updateFocusedElement(UIElement* element) {

    auto* root = rootView();

    // Only the root View owns focus.
    if (root != this) {
        root->updateFocusedElement(element);
        return;
    }

    if (focused_element_ == element) {
        return;
    }

    if (focused_element_ != nullptr) {
        focused_element_->setFocused(false);
    }

    focused_element_ = element;

    if (focused_element_ != nullptr) {
        focused_element_->setFocused(true);
        for (View* ancestor = focused_element_->parentView(); ancestor != nullptr;
             ancestor = ancestor->parentView()) {
            ancestor->onDescendantFocusChanged(focused_element_);
        }
    }
}

auto View::hitTest(const Vec2d& pos) -> UIElement* {

    // Drawing clips every descendant to this View's bounds. Apply the same
    // boundary before testing direct component children, whose own bounds may
    // extend beyond the ancestor's visible clip.
    if (!visible_ || layout_result_.collapsed || !contains(pos)) {
        return nullptr;
    }

    for (auto& it : std::ranges::reverse_view(children_)) {

        UIElement* child = it.get();

        if (auto* component = child->asComponent()) {
            if (!component->visible() || component->layout_result_.collapsed ||
                !component->enabled()) {
                continue;
            }

            if (component->contains(pos)) {
                return component;
            }
        }

        if (auto* view = child->asView()) {
            const auto mapped = view->mapRectFromParent(Rectd{pos.x, pos.y, 0.0, 0.0});
            const Vec2d child_pos{mapped.x, mapped.y};

            if (!view->visible() || view->layout_result_.collapsed ||
                !view->contains(child_pos)) {
                continue;
            }

            if (auto* target = view->hitTest(child_pos)) {
                return target;
            }

            return view;
        }
    }

    return this;
}

void View::drawChildren(GraphicContext& gc, const Rectd& dirty_rect) {
    gc.clip(dirty_rect);

    // Each child starts with the parent state and cannot leak state to siblings.
    // Native graphics state does not include the current path, so reset it at
    // both sides of every child boundary as well.
    for (auto& child : children_) {

        if (auto* component = child->asComponent()) {

            if (!component->visible() || component->layout_result_.collapsed) {
                continue;
            }

            if (dirty_rect.intersects(component->bounds())) {
                gc.save();
                gc.beginPath();
                component->draw(gc, dirty_rect);
                gc.beginPath();
                gc.restore();

                // Draw the outline in the parent's state, not a state mutated by
                // the component's custom draw implementation.
                if (component->focused()) {
                    component->drawFocusIndicator(gc, component->bounds());
                }
            }
        } else if (auto* view = child->asView()) {

            if (!view->visible() || view->layout_result_.collapsed) {
                continue;
            }

            if (dirty_rect.intersects(view->bounds())) {
                gc.save();
                gc.beginPath();
                view->draw(gc, dirty_rect);
                gc.beginPath();
                gc.restore();

                if (view->focused()) {
                    view->drawFocusIndicator(gc, view->bounds());
                }
            }
        }
    }
}

void View::drawContent(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)gc;
    (void)dirty_rect;
}

void View::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    if (parent_ == nullptr) {
        updateLayoutIfNeeded();
    }

    if (!visible_ || layout_result_.collapsed) {
        return;
    }

    const Rectd view_bounds = bounds();

    // Only draw the part that is both dirty and inside this View.
    const Rectd clipped_dirty = view_bounds.intersection(dirty_rect);

    if (!clipped_dirty.isValid()) {
        return;
    }

    gc.save();

    // This clip remains active for the View and all its descendants.
    gc.clip(view_bounds);
    gc.clip(clipped_dirty);

    // Draw the background in global coordinates.
    gc.setFillColor(style_.background);
    gc.fillRect(view_bounds);

    // Switch to local coordinates for this View's own content.
    gc.save();

    gc.translate(view_bounds.x, view_bounds.y);

    const Rectd local_dirty_rect{clipped_dirty.x - view_bounds.x, clipped_dirty.y - view_bounds.y,
                                 clipped_dirty.width, clipped_dirty.height};

    drawContent(gc, local_dirty_rect);

    gc.restore();

    // Children still use global coordinates.
    // The View's clipping region is still active.
    drawChildren(gc, clipped_dirty);

    // Child Views are decorated by their parent. A root View decorates itself.
    if (parent_ == nullptr && focused()) {
        drawFocusIndicator(gc, view_bounds);
    }

    gc.restore();
}

void View::layoutSizing() {
    const auto& element = style_.element;
    Sized new_size = {0, 0};

    for (const auto& child : children_) {
        if (child->layout_result_.collapsed) {
            continue;
        }
        const auto& child_size = child->layout_result_.preferred_size;

        if (style_.direction == LayoutDirection::TopToBottom) {
            new_size.width = std::max(new_size.width, child_size.width);
            new_size.height += child_size.height;
        } else {
            new_size.width += child_size.width;
            new_size.height = std::max(new_size.height, child_size.height);
        }
    }

    if (children_.size() > 1) {
        const double gaps = static_cast<double>(children_.size() - 1) *
                            Detail::layoutNonNegativeFinite(element.child_gap);

        if (style_.direction == LayoutDirection::TopToBottom) {
            new_size.height += gaps;
        } else {
            new_size.width += gaps;
        }
    }

    layout_result_.intrinsic_size = new_size;
}

void View::layoutPreferredSizing() {
    const auto& element = style_.element;
    const auto& sizing = element.sizing;

    const double width = layout_result_.intrinsic_size.width +
                         Detail::layoutNonNegativeFinite(element.padding.left) +
                         Detail::layoutNonNegativeFinite(element.padding.right);
    const double height = layout_result_.intrinsic_size.height +
                          Detail::layoutNonNegativeFinite(element.padding.top) +
                          Detail::layoutNonNegativeFinite(element.padding.bottom);

    layout_result_.preferred_size.width = Detail::layoutPreferredAxisSize(sizing.width, width);
    layout_result_.preferred_size.height = Detail::layoutPreferredAxisSize(sizing.height, height);
}

void View::applyCollapseRules() {
    if (style_.collapse_rules.empty()) {
        return;
    }

    const auto& element = style_.element;
    const bool vertical = style_.direction == LayoutDirection::TopToBottom;

    double main_size = vertical ? layout_result_.allocated_size.height
                                : layout_result_.allocated_size.width;
    main_size = Detail::layoutNonNegativeFinite(
        main_size - (vertical ? element.padding.top + element.padding.bottom
                              : element.padding.left + element.padding.right));

    const double gap = children_.size() > 1
        ? static_cast<double>(children_.size() - 1) *
              Detail::layoutNonNegativeFinite(element.child_gap)
        : 0.0;

    auto mainFixedSize = [&](UIElement& child) -> double {
        const auto sizing = child.element().sizing;
        const auto& axis = vertical ? sizing.height : sizing.width;
        if (axis.type == LayoutSizingType::Fixed) {
            return Detail::layoutAxisMinimum(axis);
        }
        return vertical ? child.layout_result_.preferred_size.height
                        : child.layout_result_.preferred_size.width;
    };

    auto findChild = [&](const std::string& id) -> UIElement* {
        for (auto& child : children_) {
            if (child->element().id == id) {
                return child.get();
            }
        }
        return nullptr;
    };

    double fixed_visible = gap;
    for (auto& child : children_) {
        if (!child->layout_result_.collapsed) {
            fixed_visible += mainFixedSize(*child);
        }
    }
    double content_size = Detail::layoutNonNegativeFinite(main_size - fixed_visible);

    // Collapse in configured priority order while content is too small.
    for (const auto& rule : style_.collapse_rules) {
        auto* child = findChild(rule.child_id);
        if (child == nullptr || child->layout_result_.collapsed) {
            continue;
        }
        const auto sizing = child->element().sizing;
        const auto& axis = vertical ? sizing.height : sizing.width;
        if (axis.type != LayoutSizingType::Fixed) {
            continue;
        }
        if (content_size < rule.min_content_size) {
            child->layout_result_.collapsed = true;
            fixed_visible -= mainFixedSize(*child);
            content_size = Detail::layoutNonNegativeFinite(main_size - fixed_visible);
        }
    }

    // Re-expand in reverse order when there is enough room again.
    for (auto it = style_.collapse_rules.rbegin(); it != style_.collapse_rules.rend(); ++it) {
        auto* child = findChild(it->child_id);
        if (child == nullptr || !child->layout_result_.collapsed) {
            continue;
        }
        const double candidate = Detail::layoutNonNegativeFinite(
            main_size - (fixed_visible + mainFixedSize(*child)));
        if (candidate >= it->min_content_size) {
            child->layout_result_.collapsed = false;
            fixed_visible += mainFixedSize(*child);
            content_size = candidate;
        }
    }
}

void View::layoutGrow() {
    applyCollapseRules();

    const auto& element = style_.element;
    const bool vertical = style_.direction == LayoutDirection::TopToBottom;

    const double available_space = Detail::layoutNonNegativeFinite(
        vertical
            ? layout_result_.allocated_size.height - element.padding.top - element.padding.bottom
            : layout_result_.allocated_size.width - element.padding.left - element.padding.right);

    const double gap = children_.size() > 1 ? static_cast<double>(children_.size() - 1) *
                                                  Detail::layoutNonNegativeFinite(element.child_gap)
                                            : 0.0;
    double used_space = gap;
    bool has_flexible_children = false;

    struct GrowChild {
        UIElement* element;
        LayoutSizingAxis axis;
        double weight;
        double allocation;
        bool active;
    };

    std::vector<GrowChild> grow_children;

    for (auto& child : children_) {
        auto& result = child->layout_result_;
        if (result.collapsed) {
            result.allocated_size = {0.0, 0.0};
            continue;
        }
        const auto sizing = child->element().sizing;
        const auto& axis = vertical ? sizing.height : sizing.width;
        const double preferred_main =
            vertical ? result.preferred_size.height : result.preferred_size.width;
        const double preferred_cross =
            vertical ? result.preferred_size.width : result.preferred_size.height;

        if (axis.type == LayoutSizingType::Percent) {
            has_flexible_children = true;
            const double allocation = Detail::layoutClampToAxis(
                axis, available_space * Detail::layoutPercentFraction(axis));

            if (vertical) {
                result.allocated_size.height = allocation;
            } else {
                result.allocated_size.width = allocation;
            }
            used_space += allocation;
            continue;
        }

        if (axis.type == LayoutSizingType::Grow) {
            const double weight = Detail::layoutGrowWeight(axis);
            if (weight > 0.0) {
                has_flexible_children = true;
                if (grow_children.capacity() == 0) {
                    grow_children.reserve(children_.size());
                }
                grow_children.push_back(
                    {child.get(), axis, weight, Detail::layoutClampToAxis(axis, 0.0), true});
                continue;
            }
        }

        if (vertical) {
            result.allocated_size.height = preferred_main;
            result.allocated_size.width = preferred_cross;
        } else {
            result.allocated_size.width = preferred_main;
            result.allocated_size.height = preferred_cross;
        }
        used_space += preferred_main;
    }

    double remaining_space = Detail::layoutNonNegativeFinite(available_space - used_space);

    while (!grow_children.empty()) {
        double total_weight = 0.0;
        for (const auto& child : grow_children) {
            if (child.active) {
                total_weight += child.weight;
            }
        }

        if (total_weight <= 0.0) {
            break;
        }

        bool clamped = false;
        double next_remaining = remaining_space;

        for (auto& child : grow_children) {
            if (!child.active) {
                continue;
            }

            const double share = remaining_space * (child.weight / total_weight);
            const double minimum = Detail::layoutAxisMinimum(child.axis);
            const double maximum = Detail::layoutAxisMaximum(child.axis);

            if (share < minimum) {
                child.allocation = minimum;
                child.active = false;
                next_remaining -= minimum;
                clamped = true;
            } else if (share > maximum) {
                child.allocation = maximum;
                child.active = false;
                next_remaining -= maximum;
                clamped = true;
            }
        }

        if (!clamped) {
            for (auto& child : grow_children) {
                if (child.active) {
                    child.allocation = remaining_space * (child.weight / total_weight);
                }
            }
            break;
        }

        remaining_space = Detail::layoutNonNegativeFinite(next_remaining);
    }

    for (const auto& child : grow_children) {
        if (vertical) {
            child.element->layout_result_.allocated_size.height = child.allocation;
        } else {
            child.element->layout_result_.allocated_size.width = child.allocation;
        }
    }

    {
        const double cross_available_space = Detail::layoutNonNegativeFinite(
            vertical
                ? layout_result_.allocated_size.width - element.padding.left - element.padding.right
                : layout_result_.allocated_size.height - element.padding.top -
                      element.padding.bottom);

        for (auto& child : children_) {
            auto& result = child->layout_result_;
            const auto sizing = child->element().sizing;
            const auto& axis = vertical ? sizing.width : sizing.height;

            double allocation = 0.0;
            if (axis.type == LayoutSizingType::Percent) {
                allocation = Detail::layoutClampToAxis(
                    axis, cross_available_space * Detail::layoutPercentFraction(axis));
            } else if (axis.type == LayoutSizingType::Grow &&
                       Detail::layoutGrowWeight(axis) > 0.0) {
                allocation = Detail::layoutClampToAxis(axis, cross_available_space);
            } else {
                continue;
            }

            if (vertical) {
                result.allocated_size.width = allocation;
            } else {
                result.allocated_size.height = allocation;
            }
        }
    }

    for (auto& child : children_) {
        if (auto* view = child->asView()) {
            view->layoutGrow();
        }
    }
}

auto View::layoutPositioning(const Rectd& bounds) -> LayoutResult& {
    layout_result_.bounds = bounds;
    positionChildren({bounds.x, bounds.y});
    return layout_result_;
}

void View::positionChildren(const Vec2d& position) {
    const auto& element = style_.element;
    const bool vertical = style_.direction == LayoutDirection::TopToBottom;

    const double padding_left = Detail::layoutNonNegativeFinite(element.padding.left);
    const double padding_right = Detail::layoutNonNegativeFinite(element.padding.right);
    const double padding_top = Detail::layoutNonNegativeFinite(element.padding.top);
    const double padding_bottom = Detail::layoutNonNegativeFinite(element.padding.bottom);
    const double gap = Detail::layoutNonNegativeFinite(element.child_gap);

    if (style_.child_horizontal_alignment == LayoutAlignment::Start &&
        style_.child_vertical_alignment == LayoutAlignment::Start) {
        Vec2d cursor{position.x + padding_left, position.y + padding_top};

        for (auto& child : children_) {
            const auto& allocated = child->layout_result_.allocated_size;
            const Rectd child_bounds{cursor.x, cursor.y, allocated.width, allocated.height};
            auto& result = child->layoutPositioning(child_bounds);

            if (vertical) {
                cursor.y += result.bounds.height + gap;
            } else {
                cursor.x += result.bounds.width + gap;
            }
        }
        return;
    }

    const double content_width =
        Detail::layoutNonNegativeFinite(bounds().width - padding_left - padding_right);
    const double content_height =
        Detail::layoutNonNegativeFinite(bounds().height - padding_top - padding_bottom);

    double main_used = children_.size() > 1 ? static_cast<double>(children_.size() - 1) * gap : 0.0;
    for (const auto& child : children_) {
        const auto& allocated = child->layout_result_.allocated_size;
        main_used += vertical ? allocated.height : allocated.width;
    }

    const double main_available = vertical ? content_height : content_width;
    const double main_leftover = Detail::layoutNonNegativeFinite(main_available - main_used);
    const auto main_alignment =
        vertical ? style_.child_vertical_alignment : style_.child_horizontal_alignment;
    const auto cross_alignment =
        vertical ? style_.child_horizontal_alignment : style_.child_vertical_alignment;

    const auto alignmentOffset = [](LayoutAlignment alignment, double leftover) {
        switch (alignment) {
        case LayoutAlignment::Center:
            return leftover * 0.5;
        case LayoutAlignment::End:
            return leftover;
        case LayoutAlignment::Start:
        default:
            return 0.0;
        }
    };

    const double main_offset = alignmentOffset(main_alignment, main_leftover);
    Vec2d cursor{
        position.x + padding_left + (vertical ? 0.0 : main_offset),
        position.y + padding_top + (vertical ? main_offset : 0.0),
    };

    for (auto& child : children_) {
        const auto& allocated = child->layout_result_.allocated_size;
        const double cross_available = vertical ? content_width : content_height;
        const double child_cross = vertical ? allocated.width : allocated.height;
        const double cross_leftover =
            Detail::layoutNonNegativeFinite(cross_available - child_cross);
        const double cross_offset = alignmentOffset(cross_alignment, cross_leftover);

        const Rectd child_bounds{
            cursor.x + (vertical ? cross_offset : 0.0),
            cursor.y + (vertical ? 0.0 : cross_offset),
            allocated.width,
            allocated.height,
        };

        auto& result = child->layoutPositioning(child_bounds);
        if (vertical) {
            cursor.y += result.bounds.height + gap;
        } else {
            cursor.x += result.bounds.width + gap;
        }
    }
}

auto View::containsElement(const UIElement* element) const noexcept -> bool {
    if (element == nullptr) {
        return false;
    }
    if (element == this) {
        return true;
    }
    for (const auto& child : children_) {
        if (child.get() == element) {
            return true;
        }
        if (const auto* view = child->asView(); view != nullptr && view->containsElement(element)) {
            return true;
        }
    }
    return false;
}

auto View::dispatchToTarget(UIElement* target, const Event& event, UIElement** handled_target)
    -> bool {
    if (handled_target != nullptr) {
        *handled_target = nullptr;
    }

    const View* hierarchy_root = rootView();
    if (hierarchy_root == nullptr) {
        hierarchy_root = this;
    }
    const auto is_attached = [hierarchy_root](const UIElement* candidate) {
        return candidate != nullptr && hierarchy_root->containsElement(candidate);
    };

    if (!is_attached(target)) {
        return false;
    }

    if (auto* component = target->asComponent()) {
        Event local_event = event;
        if (const auto* parent = component->parentView()) {
            local_event.mouse_pos_ = parent->mapPointFromRoot(event.mouse_pos_);
        }

        const bool handled = component->handleEvent(local_event);
        if (!is_attached(component)) {
            return handled;
        }
        if (handled) {
            if (handled_target != nullptr) {
                *handled_target = component;
            }
            return true;
        }
    }

    if (auto* view = target->asView()) {
        Event local_event = event;
        const auto& bounds = view->bounds();
        const auto content_point = view->mapPointFromRoot(event.mouse_pos_);

        local_event.mouse_pos_ = {content_point.x - bounds.x, content_point.y - bounds.y};

        const bool handled = view->onMouseEvent(local_event);
        if (!is_attached(view)) {
            return handled;
        }
        if (handled) {
            if (handled_target != nullptr) {
                *handled_target = view;
            }
            return true;
        }
    }

    // Unhandled events bubble through ancestor Views. Each ancestor
    // receives coordinates local to itself. User callbacks may remove the
    // target or an ancestor, so revalidate before every subsequent access.
    View* parent = target->parentView();

    while (parent != nullptr) {
        Event local_event = event;
        const auto& bounds = parent->bounds();
        const auto content_point = parent->mapPointFromRoot(event.mouse_pos_);

        local_event.mouse_pos_ = {content_point.x - bounds.x, content_point.y - bounds.y};

        const bool handled = parent->onMouseEvent(local_event);
        if (!is_attached(parent)) {
            return handled;
        }
        if (handled) {
            if (handled_target != nullptr) {
                *handled_target = parent;
            }
            return true;
        }

        parent = parent->parentView();
    }

    return false;
}

void View::clearHoverState() {
    auto* root = rootView();

    if (root != this) {
        root->clearHoverState();
        return;
    }

    updateHoveredComponent(nullptr);
}

void View::cancelInteraction(UIElement* element) {
    if (element == nullptr) {
        return;
    }

    auto* root = rootView();

    if (root != this) {
        root->cancelInteraction(element);
        return;
    }

    const auto is_within = [element](UIElement* candidate) {
        while (candidate != nullptr) {
            if (candidate == element) {
                return true;
            }

            candidate = candidate->parent();
        }

        return false;
    };

    if (is_within(mouse_capture_target_)) {
        mouse_capture_target_ = nullptr;
        mouse_capture_button_ = MouseButton::None;
    }

    if (is_within(focused_element_)) {
        updateFocusedElement(nullptr);
    }

    if (is_within(hovered_component_)) {
        updateHoveredComponent(nullptr);
    }

    const auto cancel_element = [](UIElement& candidate) {
        if (auto* component = candidate.asComponent()) {
            component->onInteractionCancelled();
        } else if (auto* view = candidate.asView()) {
            view->onInteractionCancelled();
        }

        return true;
    };

    if (element->asComponent() != nullptr) {
        cancel_element(*element);
    } else if (auto* view = element->asView()) {
        view->traverse(cancel_element);
    }
}

void View::cancelAllInteractions() {
    auto* root = rootView();

    if (root != this) {
        root->cancelAllInteractions();
        return;
    }

    mouse_capture_target_ = nullptr;
    mouse_capture_button_ = MouseButton::None;

    updateHoveredComponent(nullptr);

    traverse([](UIElement& element) {
        if (auto* component = element.asComponent()) {
            component->onInteractionCancelled();
        } else if (auto* view = element.asView()) {
            view->onInteractionCancelled();
        }

        return true;
    });
}

void View::dispatchMouseEvent(const Event& event) {

    updateLayoutIfNeeded();

    mouse_pos_ = event.mouse_pos_;

    // Update component hover independently of mouse capture. While a mouse
    // button is captured (dragging), suppress hover so moving outside the
    // captured element does not hover other elements.
    auto update_hover = [this](const Vec2d& pos) -> UIElement* {
        UIElement* target = hitTest(pos);

        Component* component = target != nullptr ? target->asComponent() : nullptr;
        if (mouse_capture_target_ != nullptr) {
            // While pressed, only the captured/pressed element may hover, and
            // it is redrawn when the pointer enters or leaves its bounds.
            const bool inside_captured = target == mouse_capture_target_;
            const bool was_hovering_captured =
                hovered_component_ != nullptr && hovered_component_ == mouse_capture_target_;
            component = inside_captured ? target->asComponent() : nullptr;
            if (was_hovering_captured != inside_captured) {
                requestRedraw();
            }
        }

        updateHoveredComponent(component);

        return target;
    };

    switch (event.type_) {

    case EventType::MouseMove: {

        // Hover follows the pointer, except while another element has capture.
        UIElement* hovered_target = update_hover(event.mouse_pos_);

        // Mouse capture controls event delivery, not hover.
        UIElement* dispatch_target =
            mouse_capture_target_ != nullptr ? mouse_capture_target_ : hovered_target;

        dispatchToTarget(dispatch_target, event);

        break;
    }

    case EventType::MouseButtonDown: {

        UIElement* target = update_hover(event.mouse_pos_);
        UIElement* focus_target = target;

        // Find the nearest focusable element, starting at the hit target
        // and walking up through its parent Views.
        while (focus_target != nullptr && !focus_target->canGetFocus()) {
            focus_target = focus_target->parent();
        }

        if (focus_target != nullptr) {
            updateFocusedElement(focus_target);
        } else {
            updateFocusedElement(nullptr);
        }

        if (target == nullptr) {
            break;
        }

        UIElement* handled_target = nullptr;

        if (dispatchToTarget(target, event, &handled_target) && handled_target != nullptr) {
            mouse_capture_target_ = handled_target;
            mouse_capture_button_ = event.mouse_button_;
        }

        break;
    }

    case EventType::MouseButtonUp: {

        if (mouse_capture_target_ != nullptr && mouse_capture_button_ == event.mouse_button_) {

            UIElement* target = mouse_capture_target_;

            // Release capture before dispatching the event.
            mouse_capture_target_ = nullptr;
            mouse_capture_button_ = MouseButton::None;

            dispatchToTarget(target, event);
        } else {

            UIElement* target = hitTest(event.mouse_pos_);

            dispatchToTarget(target, event);
        }

        // Recalculate hover after the button event.
        update_hover(event.mouse_pos_);

        break;
    }

    case EventType::MouseWheel: {

        UIElement* target = update_hover(event.mouse_pos_);

        dispatchToTarget(target, event);

        break;
    }

    default:
        break;
    }
}

auto View::onMouseEvent(const Event& event) -> bool {
    (void)event;
    return false;
}

static auto dispatchToFocusedElement(UIElement* element, const Event& event) -> bool {
    if (element == nullptr) {
        return false;
    }

    if (auto* component = element->asComponent()) {
        if (component->handleEvent(event)) {
            return true;
        }
    }

    if (auto* view = element->asView()) {
        if (view->onKeyEvent(event)) {
            return true;
        }
    }

    View* parent = element->parentView();

    while (parent != nullptr) {
        if (parent->onKeyEvent(event)) {
            return true;
        }

        parent = parent->parentView();
    }

    return false;
}

void View::handleKeyEvent(const Event& event) {

    auto* root = rootView();

    if (root != this) {
        root->handleKeyEvent(event);
        return;
    }

    updateLayoutIfNeeded();

    if (event.type_ == EventType::KeyDown && event.key_ == KeyCode::Tab) {
        if (!event.hasKeyModifier(KeyModifiers::Control) &&
            !event.hasKeyModifier(KeyModifiers::Alt) &&
            !event.hasKeyModifier(KeyModifiers::Super) &&
            !event.hasKeyModifier(KeyModifiers::Command)) {
            focusNextElement(event.hasKeyModifier(KeyModifiers::Shift));

            return;
        }
    }

    auto* element = focused_element_;

    if (element == nullptr) {
        // No focused element: let the root handle the key as a global fallback.
        onKeyEvent(event);
        return;
    }

    if (!element->canGetFocus()) {
        updateFocusedElement(nullptr);
        onKeyEvent(event);
        return;
    }

    dispatchToFocusedElement(element, event);
}

void View::handleEvent(const Event& event) {

    auto* root = rootView();

    if (root != this) {
        root->handleEvent(event);
        return;
    }

    updateLayoutIfNeeded();

    if (event.type_ == EventType::WindowFocusLost) {
        cancelAllInteractions();
        return;
    }

    auto* element = focused_element_;

    if (element == nullptr) {
        return;
    }

    if (!element->canGetFocus()) {
        updateFocusedElement(nullptr);
        return;
    }

    dispatchToFocusedElement(element, event);
}

auto View::onKeyEvent(const Event& event) -> bool {
    (void)event;
    return false;
}

auto View::mousePos() const -> Vec2d {
    const Vec2d content_point = mapPointFromRoot(queryMousePos());
    const auto& view_bounds = bounds();
    return {content_point.x - view_bounds.x, content_point.y - view_bounds.y};
}

void View::markAccessibilityHierarchyDirty() {
    auto* root = rootView();
    root->accessibility_hierarchy_dirty_ = true;
}

void View::flushAccessibilityHierarchyChange(bool emit_accessibility_change) {
    if (auto* root = rootView(); root != this) {
        root->flushAccessibilityHierarchyChange(emit_accessibility_change);
        return;
    }

    if (!accessibility_hierarchy_dirty_) {
        return;
    }

    accessibility_hierarchy_dirty_ = false;
    accessibilityHierarchyChanged.emit();
    if (emit_accessibility_change) {
        emitAccessibilityChange();
    }
}

void View::requestLayout() {
    markLayoutDirty();

    if (auto* parent = parentView()) {
        parent->requestLayout();
        return;
    }

    requestRedraw();
}

void View::updateLayoutIfNeeded() {
    auto* root = rootView();

    if (root != this) {
        root->updateLayoutIfNeeded();
        return;
    }

    if (layout_dirty_) {
        performLayout(bounds());
    }
}

void View::performLayout(const Rectd& bounds) {
    try {
        LayoutEngine engine;
        engine.layoutDirty(*this, bounds);
    } catch (...) {
        markLayoutDirty();
        throw;
    }

    // Dirty flags are cleared immediately before each sizing call. Any
    // invalidation during the remaining passes therefore stays pending.
    layoutChanged.emit();
    flushAccessibilityHierarchyChange();
}

auto View::mapRectToParent(const Rectd& rect) const -> Rectd {
    return rect;
}

auto View::mapRectFromParent(const Rectd& rect) const -> Rectd {
    return rect;
}

void View::requestRedraw() {

    auto* root_view = rootView();
    if (root_view == nullptr) {
        return;
    }

    auto* platform_view = root_view->platformView();
    if (platform_view == nullptr) {
        return;
    }

    platform_view->requestRedraw();
}

void View::requestRedraw(const Rectd& dirty_rect) {

    auto* root_view = rootView();
    if (root_view == nullptr) {
        return;
    }

    auto* platform_view = root_view->platformView();
    if (platform_view == nullptr) {
        return;
    }

    platform_view->requestRedraw(mapRectToRoot(dirty_rect));
}

auto View::queryMousePos() const -> Vec2d {

    auto* root = rootView();

    if (root == nullptr || root->impl_ == nullptr || root->impl_->platform_view_ == nullptr) {
        return {};
    }

    return root->impl_->platform_view_->mousePos();
}

} // namespace Grain