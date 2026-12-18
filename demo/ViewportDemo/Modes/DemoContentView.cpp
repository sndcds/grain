
#include "DemoContentView.hpp"

namespace Grain {

void DemoContentView::setMode(std::unique_ptr<DemoMode> mode) {
    mode_ = std::move(mode);
    requestRedraw();
}

auto DemoContentView::contentSize() const -> Sized {
    if (!mode_) {
        return {0.0, 0.0};
    }

    return mode_->contentSize();
}

void DemoContentView::drawContent(
    GraphicContext& gc,
    const Rectd& dirty_rect
) {
    if (!mode_) {
        return;
    }

    const Sized size{
        bounds().width,
        bounds().height
    };

    mode_->draw(gc, dirty_rect, size);
}

void DemoContentView::onMouseEvent(const Event& event) {
    if (mode_) {
        mode_->onMouseEvent(event);
        requestRedraw();
    }
}

} // namespace Grain
