#include "SVGView.hpp"

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Input/Event.hpp>
#include <grain/Text/Font.hpp>

#include <algorithm>
#include <filesystem>

namespace Grain {

SVGView::SVGView() = default;

auto SVGView::loadXML(std::string_view xml) -> bool {
    loaded_ = false;
    error_message_.clear();

    if (svg_.loadString(xml) != SVGError::None) {
        error_message_ = svg_.errorMessage();
        requestRedraw();
        return false;
    }

    loaded_ = true;
    requestRedraw();
    return true;
}

auto SVGView::loadFile(const std::filesystem::path& file_path) -> bool {
    loaded_ = false;
    error_message_.clear();

    if (svg_.loadFile(file_path) != SVGError::None) {
        error_message_ = svg_.errorMessage();
        requestRedraw();
        return false;
    }

    loaded_ = true;
    requestRedraw();
    return true;
}

auto SVGView::contentSize() const -> Sized {
    if (!loaded_) {
        return {0.0, 0.0};
    }
    return {svg_.width(), svg_.height()};
}

void SVGView::drawContent(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;

    const Rectd view_bounds = bounds();

    gc.setFillColor({0.94f, 0.95f, 0.97f, 1.0f});
    gc.fillRect({0.0, 0.0, view_bounds.width, view_bounds.height});

    if (!loaded_) {
        if (!error_message_.empty()) {
            const Font font("Helvetica", 13.0);
            gc.drawText(error_message_, {16.0, 24.0}, &font, {0.75f, 0.2f, 0.2f, 1.0f});
        }
        return;
    }

    // Draw the document at its natural size; the Viewport handles
    // scrolling and zooming.
    const double svg_width = svg_.width() > 0.0 ? svg_.width() : 1.0;
    const double svg_height = svg_.height() > 0.0 ? svg_.height() : 1.0;

    gc.save();
    gc.setFillColor({1.0f, 1.0f, 1.0f, 1.0f});
    gc.fillRect({0.0, 0.0, svg_width, svg_height});
    svg_.draw(gc);
    gc.setStrokeColor({0.75f, 0.77f, 0.8f, 1.0f});
    gc.setStrokeWidth(1.0);
    gc.strokeRect({0.0, 0.0, svg_width, svg_height});
    gc.restore();
}

auto SVGView::onKeyEvent(const Event& event) -> bool {
    if (event.type_ != EventType::KeyDown) {
        return false;
    }

    switch (event.key_) {
        case KeyCode::PageUp:
            zoom_in_requested.emit();
            return true;
        case KeyCode::PageDown:
            zoom_out_requested.emit();
            return true;
        case KeyCode::Home:
            zoom_reset_requested.emit();
            return true;
        default:
            return View::onKeyEvent(event);
    }
}

} // namespace Grain
