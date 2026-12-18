#include "ObjMode.hpp"

namespace Grain {

ObjMode::ObjMode()
    : font_("SFPro-Regular", 18.0f) {
}

auto ObjMode::contentSize() const -> Sized {
    return {1000.0, 800.0};
}

void ObjMode::draw(
    GraphicContext& gc,
    const Rectd& dirty_rect,
    const Sized& size
) {
    (void)dirty_rect;

    gc.setFillColor({0.97f, 0.97f, 0.98f, 1.0f});
    gc.fillRect({0.0, 0.0, size.width, size.height});

    gc.drawText(
        "OBJ mode - model loading and rendering will be added here.",
        {32.0, 48.0},
        &font_,
        {0.2f, 0.2f, 0.23f, 1.0f}
    );
}

} // namespace Grain
