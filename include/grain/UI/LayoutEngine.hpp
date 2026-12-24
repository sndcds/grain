#pragma once

#include <grain/Geometry/Rect.hpp>

namespace Grain {

class View;

class LayoutEngine {
  public:
    void layout(View& root, const Rectd& bounds);

  private:
    void sizingPass(View& root);
    void allocationPass(View& root);
    void growPass(View& root);
    void positioningPass(View& root, const Rectd& bounds);
    static void roundingPass(View& root);
};

} // namespace Grain