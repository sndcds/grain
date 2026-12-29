#include <grain/UI/Label.hpp>

#include "LabelTextLayout.hpp"
#include "ControlLayout.hpp"

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace Grain {

namespace {

[[nodiscard]] auto horizontalAlignment(Alignment alignment) noexcept -> Alignment {
    switch (alignment) {
    case Alignment::TopLeft:
    case Alignment::Left:
    case Alignment::BottomLeft:
        return Alignment::Left;
    case Alignment::TopRight:
    case Alignment::Right:
    case Alignment::BottomRight:
        return Alignment::Right;
    default:
        return Alignment::Center;
    }
}

[[nodiscard]] auto verticalOffset(Alignment alignment, const Rectd& bounds,
                                  double text_height) noexcept -> double {
    switch (alignment) {
    case Alignment::TopLeft:
    case Alignment::Top:
    case Alignment::TopRight:
        return bounds.y;
    case Alignment::BottomLeft:
    case Alignment::Bottom:
    case Alignment::BottomRight:
        return bounds.y + bounds.height - text_height;
    default:
        return bounds.y + (bounds.height - text_height) * 0.5;
    }
}

} // namespace

Label::Label(std::string text) : text_(std::move(text)) {
    setCanGetFocus(false);
    style_.visual = defaultLabelVisualStyle();
    static_cast<void>(Text::GraphemeSegmenter{text_});
    rebuildLines(0.0);
}

void Label::setText(std::string text) {
    if (text_ == text) {
        return;
    }

    static_cast<void>(Text::GraphemeSegmenter{text});
    text_ = std::move(text);
    lines_dirty_ = true;
    rebuildLines(lines_width_);
    invalidateLayout();
    textChanged.emit();
    accessibilityChanged.emit();
}

const std::string& Label::text() const noexcept {
    return text_;
}

auto Label::accessibilityRole() const -> AccessibilityRole {
    return AccessibilityRole::StaticText;
}

auto Label::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Component::accessibilityInfo();
    info.value = std::make_shared<std::string>(text_);
    return info;
}

void Label::setTextColor(const Color& color) {
    auto updated = style_;
    updated.visual.normal.foreground = color;
    updated.visual.disabled.foreground = color;
    setStyle(updated);
}

const Color& Label::textColor() const noexcept {
    return style_.visual.normal.foreground;
}

void Label::setAlignment(Alignment alignment) {
    auto updated = style_;
    updated.visual.text_alignment = alignment;
    setStyle(updated);
}

void Label::setWrappingMode(TextWrappingMode mode) {
    auto updated = style_;
    updated.visual.wrapping = mode;
    setStyle(updated);
}

void Label::setTruncationMode(TextTruncationMode mode) {
    auto updated = style_;
    updated.visual.truncation = mode;
    setStyle(updated);
}

void Label::setMaximumLines(std::size_t maximum_lines) {
    auto updated = style_;
    updated.visual.maximum_lines = maximum_lines;
    setStyle(updated);
}

auto Label::visualStyleAffectsLayout(const LayoutComponentStyle& previous,
                                     const LayoutComponentStyle& next) const -> bool {
    return Component::visualStyleAffectsLayout(previous, next) ||
           previous.visual.wrapping != next.visual.wrapping ||
           previous.visual.truncation != next.visual.truncation ||
           previous.visual.maximum_lines != next.visual.maximum_lines;
}

void Label::onStyleChanged(const LayoutComponentStyle& previous) {
    if (previous.visual.font != style_.visual.font ||
        previous.visual.wrapping != style_.visual.wrapping ||
        previous.visual.truncation != style_.visual.truncation ||
        previous.visual.maximum_lines != style_.visual.maximum_lines) {
        lines_dirty_ = true;
        rebuildLines(lines_width_);
    }
}

void Label::rebuildLines(double width) {
    if (!lines_dirty_ && lines_width_ == width) {
        return;
    }

    auto layout = layoutLabelLines(text_, font().get(), width, style_.visual.wrapping,
                                   style_.visual.truncation, style_.visual.maximum_lines);
    lines_ = std::move(layout.lines);
    line_height_ = layout.line_height;
    layout_result_.intrinsic_size = {layout.width, layout.height};
    lines_width_ = width;
    lines_dirty_ = false;
}

void Label::layoutSizing() {
    const Rectd content = Detail::controlContentRect(layout_result_.bounds, style_.element.padding);
    rebuildLines(content.width);
}

auto Label::layoutPositioning(const Rectd& bounds) -> LayoutResult& {
    auto& result = Component::layoutPositioning(bounds);
    const auto previous_preferred = result.preferred_size;

    const Rectd content = Detail::controlContentRect(bounds, style_.element.padding);
    rebuildLines(content.width);
    layoutPreferredSizing();

    if (result.preferred_size != previous_preferred) {
        invalidateLayout();
    }
    return result;
}

void Label::draw(GraphicContext& gc, const Rectd& dirty_rect) {
    (void)dirty_rect;
    if (!visible_) {
        return;
    }

    const auto bounds = layout_result_.bounds;
    const Rectd content = Detail::controlContentRect(bounds, style_.element.padding);
    rebuildLines(content.width);

    const auto& colors = enabled_ ? style_.visual.normal : style_.visual.disabled;
    const auto& font = this->font();
    if (font == nullptr || !font->isValid()) {
        return;
    }

    gc.save();
    gc.clip(bounds);

    const auto add_background_path = [&] {
        gc.beginPath();
        if (std::isfinite(style_.visual.corner_radius) && style_.visual.corner_radius > 0.0) {
            gc.addRoundRectPath(bounds, style_.visual.corner_radius);
        } else {
            gc.addRectPath(bounds);
        }
    };

    if (colors.background.alpha > 0.0F) {
        gc.setFillColor(colors.background);
        add_background_path();
        gc.fillPath();
    }

    if (std::isfinite(style_.visual.border_width) && style_.visual.border_width > 0.0) {
        gc.setStrokeColor(colors.border);
        gc.setStrokeWidth(style_.visual.border_width);
        add_background_path();
        gc.strokePath();
    }

    const double text_height = line_height_ * static_cast<double>(lines_.size());
    double y = verticalOffset(style_.visual.text_alignment, content, text_height);
    const auto horizontal = horizontalAlignment(style_.visual.text_alignment);

    for (const auto& line : lines_) {
        const Rectd line_bounds{content.x, y, content.width, line_height_};
        gc.drawTextInRect(String(line), line_bounds, horizontal, font.get(), colors.foreground);
        y += line_height_;
    }

    gc.restore();
}

} // namespace Grain
