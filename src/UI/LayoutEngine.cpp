#include <grain/UI/LayoutEngine.hpp>

#include <grain/UI/View.hpp>

namespace Grain {

void LayoutEngine::layout(View& root, const Rectd& bounds) {
    sizingPass(root);
    layoutPasses(root, bounds);
}

void LayoutEngine::layoutDirty(View& root, const Rectd& bounds) {
    sizingPassDirty(root);
    layoutPasses(root, bounds);
}

void LayoutEngine::layoutPasses(View& root, const Rectd& bounds) {
    allocationPass(root);

    root.setLayoutBounds(bounds);

    growPass(root);
    positioningPass(root, bounds);
    roundingPass(root);
}

void LayoutEngine::sizingPass(View& root) {
    // Compute intrinsic and preferred sizes bottom-up so parents never read
    // stale child values during the current layout pass.
    sizingTreeElement(root, false);
}

void LayoutEngine::sizingPassDirty(View& root) {
    sizingTreeElement(root, true);
}

void LayoutEngine::sizingTreeElement(UIElement& element, bool dirty_only) {
    // Invalidations mark every ancestor, so a clean View also has a clean
    // subtree and can be skipped without visiting its descendants.
    if (dirty_only && !element.layout_dirty_) {
        return;
    }

    // Clear before descending. A child can invalidate itself and its ancestors
    // during sizing; clearing the parent afterwards would strand that request.
    element.layout_dirty_ = false;

    try {
        if (auto* view = element.asView()) {
            for (auto& child : view->children_) {
                sizingTreeElement(*child, dirty_only);
            }
        }

        sizingElement(element);
    } catch (...) {
        // Keep the complete active path dirty so the next flush retries the
        // failed element instead of skipping it as clean.
        element.layout_dirty_ = true;
        throw;
    }
}

void LayoutEngine::sizingElement(UIElement& element) {
    element.layoutSizing();
    element.layoutPreferredSizing();
}

void LayoutEngine::allocationPass(View& root) {

    root.traverse([](UIElement& element) -> bool {
        element.layout_result_.allocated_size = {element.layout_result_.preferred_size.width,
                                                 element.layout_result_.preferred_size.height};

        return true;
    });
}

void LayoutEngine::growPass(View& root) {

    root.layoutGrow();
}

void LayoutEngine::positioningPass(View& root, const Rectd& bounds) {

    root.layoutPositioning(bounds);
}

void LayoutEngine::roundingPass(View& root) {

    root.traverse([](UIElement& element) -> bool {
        auto& bounds = element.layout_result_.bounds;

        // Round edges, not position and size independently.
        const double left = std::round(bounds.x);
        const double top = std::round(bounds.y);
        const double right = std::round(bounds.x + bounds.width);
        const double bottom = std::round(bounds.y + bounds.height);

        bounds.x = left;
        bounds.y = top;
        bounds.width = right - left;
        bounds.height = bottom - top;

        return true;
    });
}

} // namespace Grain