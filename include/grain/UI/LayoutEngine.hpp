#pragma once

#include <grain/Geometry/Rect.hpp>

namespace Grain {

class UIElement;
class View;

class LayoutEngine {
  public:
    // Direct layout always recomputes every sizing pass.
    void layout(View& root, const Rectd& bounds);

    // Invalidated layout prunes clean sizing subtrees. Allocation, grow,
    // positioning, and rounding remain full passes for correctness.
    void layoutDirty(View& root, const Rectd& bounds);

  private:
    void sizingPass(View& root);
    void sizingPassDirty(View& root);
    void sizingTreeElement(UIElement& element, bool dirty_only);
    void sizingElement(UIElement& element);
    void layoutPasses(View& root, const Rectd& bounds);
    void allocationPass(View& root);
    void growPass(View& root);
    void positioningPass(View& root, const Rectd& bounds);
    static void roundingPass(View& root);
};

} // namespace Grain