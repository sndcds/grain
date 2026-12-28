#pragma once

#include <grain/Geometry/Rect.hpp>
#include <grain/Geometry/Size.hpp>

namespace Grain {

struct LayoutResult {
    Rectd bounds;         // Final rectangle, including position
    Sized intrinsic_size; // Natural content size
    Sized preferred_size; // Size requested by the element's sizing rules
    Sized allocated_size; // Size assigned by the parent during layout
    bool collapsed = false; // Engine-owned flag set by collapse rules
};

} // namespace Grain
