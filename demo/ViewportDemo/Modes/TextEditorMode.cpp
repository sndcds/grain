#include "TextEditorMode.hpp"

namespace Grain {

void TextEditorMode::draw(
    GraphicContext& gc,
    const Rectd& dirty_rect,
    const Sized& size
) {
    (void)dirty_rect;
    gc.setFillColor({0.96f, 0.97f, 0.98f, 1.0f});
    gc.fillRect({0.0, 0.0, size.width, size.height});
}

} // namespace Grain
