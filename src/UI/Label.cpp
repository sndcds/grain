#include <grain/UI/Label.hpp>

#include <grain/Graphics/GraphicContext.hpp>

#include <utility>

namespace Grain {

namespace {

auto labelFont() -> Font* {
    static Font* font = new Font("SFPro-Regular", 15.0f);
    return font;
}

} // namespace

Label::Label(std::string text) : text_(std::move(text)) {
    setCanGetFocus(false);
}

void Label::setText(std::string text) {
    if (text_ == text) {
        return;
    }

    text_ = std::move(text);
    invalidateLayout();
}

const std::string& Label::text() const noexcept {
    return text_;
}

void Label::setTextColor(const Color& color) {
    if (text_color_ == color) {
        return;
    }

    text_color_ = color;
    invalidate();
}

const Color& Label::textColor() const noexcept {
    return text_color_;
}

void Label::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;

    if (!visible_) {
        return;
    }

    gc.drawTextInRect(text_, layout_result_.bounds, Alignment::Center, labelFont(), text_color_);
}

void Label::layoutSizing() {
    layout_result_.intrinsic_size = labelFont()->textDimension(text_.c_str());
}

} // namespace Grain
