#include <grain/UI/TextEditorView.hpp>

#include <grain/Text/Font.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

namespace Grain {
namespace {

auto before(const TextPosition& a, const TextPosition& b) -> bool {
    return a.paragraph < b.paragraph ||
        (a.paragraph == b.paragraph && a.grapheme < b.grapheme);
}


auto codePointCount(std::string_view text) -> int32_t {
    return static_cast<int32_t>(String(text).length());
}


auto fontFor(const TextParagraphStyle& style) -> Font {
    return Font(style.font_name, std::max(1.0f, style.font_size));
}

} // namespace


TextEditorView::TextEditorView()
    : TextEditorView(owned_editor_)
{
}


TextEditorView::TextEditorView(TextEditor& editor)
    : Component(), editor_(&editor)
{
    static const LayoutComponentStyle default_style{};
    setStyle(default_style);
    can_get_focus_ = true;
    editable_ = true;
}


void TextEditorView::setEditor(TextEditor& editor) {
    editor_ = &editor;
    invalidateLayout();
}


void TextEditorView::setPadding(
    double left,
    double top,
    double right,
    double bottom)
{
    padding_left_ = std::max(0.0, left);
    padding_top_ = std::max(0.0, top);
    padding_right_ = std::max(0.0, right);
    padding_bottom_ = std::max(0.0, bottom);
    invalidateLayout();
}

void TextEditorView::setWrapLines(bool wrap) {
    if (wrap_lines_ == wrap) return;
    wrap_lines_ = wrap;
    invalidateLayout();
}


void TextEditorView::setCaretColor(const Color& color) {
    caret_color_ = color; invalidate();
}


void TextEditorView::setSelectionColor(const Color& color) {
    selection_color_ = color; invalidate();
}


void TextEditorView::setBackgroundColor(const Color& color) {
    background_color_ = color; invalidate();
}


void TextEditorView::invalidateLayout() {
    layout_valid_ = false;
    invalidate();
}


void TextEditorView::layoutSizing() {
    layout_result_.intrinsic_size = {
        preferred_width_,
        preferred_height_,
        0.0,
        0.0
    };
}


void TextEditorView::layoutPreferredSizing() {
    layout_result_.preferred_size.width =
        preferred_width_ + padding_left_ + padding_right_;
    layout_result_.preferred_size.height =
        preferred_height_ + padding_top_ + padding_bottom_;
}


auto TextEditorView::layoutPositioning(const Rectd& bounds) -> LayoutResult& {
    Component::layoutPositioning(bounds);
    invalidateLayout();
    return layout_result_;
}


void TextEditorView::rebuildLayout(GraphicContext& gc) {
    lines_.clear();

    const auto& document = editor_->document();
    double y = padding_top_;
    double widest_line = 0.0;
    const bool should_wrap =
        wrap_lines_ &&
        editor_->lineBreakMode() == TextLineBreakMode::Automatic;

    for (std::size_t p = 0; p < document.paragraphCount(); ++p) {
        const auto& paragraph = document.paragraphs()[p];
        const auto& style = document.paragraphStyle(paragraph.style_id);
        Font font = fontFor(style);
        Text::GraphemeSegmenter segmenter(paragraph.text.view());
        const auto count = segmenter.count();
        const double left = padding_left_ + style.indent_left;
        const double right_limit = std::max(left + 1.0, bounds().width - padding_right_ - style.indent_right);
        std::size_t start = 0;
        bool first_line = true;
        do {
            const double indent = first_line ? style.first_line_indent : 0.0;
            const double line_x = left + indent;
            std::size_t end = start;
            std::unique_ptr<TextLayout> chosen;
            String chosen_text;
            while (end <= count) {
                const auto byte_start = segmenter.byteOffset(start);
                const auto byte_end = segmenter.byteOffset(end);
                String candidate(paragraph.text.view().substr(byte_start, byte_end - byte_start));
                auto candidate_layout = gc.createTextLayout(candidate, font);
                if (!candidate_layout) break;
                if (should_wrap && end > start + 1 && line_x + candidate_layout->width() > right_limit) break;
                chosen_text = std::move(candidate);
                chosen = std::move(candidate_layout);
                if (!should_wrap || end == count) { ++end; break; }
                ++end;
            }
            if (end > start) --end;
            if (!chosen) {
                chosen_text = String{};
                chosen = gc.createTextLayout(chosen_text, font);
            }
            const double ascent = chosen ? chosen->ascent() : style.font_size;
            const double descent = chosen ? chosen->descent() : style.font_size * 0.25;
            const double line_height = std::max(1.0, (ascent + descent) * style.line_spacing);
            if (first_line) y += style.space_before;
            VisualLine line;
            line.paragraph = p;
            line.begin = start;
            line.end = end;
            line.x = line_x;
            line.top = y;
            line.baseline = y + ascent;
            line.height = line_height;
            line.text = std::move(chosen_text);
            line.layout = std::move(chosen);
            if (line.layout) widest_line = std::max(widest_line, line.x + line.layout->width());
            lines_.push_back(std::move(line));
            y += line_height;
            start = end;
            first_line = false;
        } while (start < count || (count == 0 && first_line));
        if (p + 1 < document.paragraphCount() &&
            document.paragraphs()[p + 1].style_id != paragraph.style_id) {
            y += style.space_after_different_style;
        } else {
            y += style.space_after_same_style;
        }
    }

    if (lines_.empty()) {
        VisualLine line;
        line.layout = gc.createTextLayout(String{}, Font(14.0f));
        line.height = 18.0;
        line.baseline = padding_top_ + 14.0;
        lines_.push_back(std::move(line));
    }
    content_width_ = should_wrap ? bounds().width : widest_line + padding_right_;
    content_height_ = y + padding_bottom_;
    layout_valid_ = true;
    updateContentSize();
}


void TextEditorView::ensureLayout(GraphicContext& gc) {
    if (!layout_valid_) rebuildLayout(gc);
}


void TextEditorView::updateContentSize() {
    if (viewport_) viewport_->setContentSize({std::max(bounds().width, content_width_), content_height_});
}


void TextEditorView::draw(GraphicContext& gc, const Rectd& dirty_rect) {

    ensureLayout(gc);

    gc.save();
    gc.translate(bounds().x, bounds().y);

    gc.setFillColor(background_color_);
    gc.fillRect({
        0.0,
        0.0,
        bounds().width,
        bounds().height
    });

    (void)dirty_rect;
    const auto& document = editor_->document();
    const auto range = selectionRange();

    for (const auto& line : lines_) {
        const auto& paragraph = document.paragraphs()[line.paragraph];
        const auto& style = document.paragraphStyle(paragraph.style_id);
        Font font = fontFor(style);
        if (range && !line.text.empty()) {
            std::size_t begin = line.begin;
            std::size_t end = line.end;
            if (range->second.paragraph < line.paragraph || range->first.paragraph > line.paragraph) {
                begin = end;
            } else {
                if (range->first.paragraph == line.paragraph) begin = std::max(begin, range->first.grapheme);
                if (range->second.paragraph == line.paragraph) end = std::min(end, range->second.grapheme);
            }
            if (end > begin) {
                const double x1 = xForGrapheme(line, begin);
                const double x2 = xForGrapheme(line, end);
                gc.setFillColor(selection_color_);
                gc.fillRect({line.x + x1, line.top, std::max(1.0, x2 - x1), line.height});
            }
        }
        if (line.layout) {
            gc.drawTextLayout(*line.layout, {line.x, line.baseline}, style.foreground);
        }
        if (line.paragraph < document.paragraphCount()) {
            for (const auto& section : paragraph.sections) {
                const auto a = std::max(section.start, line.begin);
                const auto b = std::min(section.start + section.length, line.end);
                if (b <= a) continue;
                const auto x1 = line.x + xForGrapheme(line, a);
                const auto x2 = line.x + xForGrapheme(line, b);
                const auto line_byte_begin = TextDocument::byteAtGrapheme(paragraph.text.view(), line.begin);
                const auto section_byte_begin = TextDocument::byteAtGrapheme(paragraph.text.view(), a);
                const auto section_byte_end = TextDocument::byteAtGrapheme(paragraph.text.view(), b);
                const auto section_text = paragraph.text.view().substr(
                    section_byte_begin, section_byte_end - section_byte_begin);
                const auto local_start = codePointCount(paragraph.text.view().substr(
                    line_byte_begin, section_byte_begin - line_byte_begin));
                const auto local_end = local_start + codePointCount(section_text);
                if (section.style.foreground && line.layout) {
                    gc.drawTextLayoutRange(*line.layout, {line.x, line.baseline},
                        local_start, local_end, *section.style.foreground);
                }
                if (section.style.font_size || section.style.bold || section.style.italic) {
                    std::string face = style.font_name.c_str();
                    if (section.style.bold) face += "-Bold";
                    else if (section.style.italic) face += "-Oblique";
                    Font section_font(face.c_str(), section.style.font_size.value_or(style.font_size));
                    auto section_layout = gc.createTextLayout(String(section_text), section_font);
                    if (section_layout) {
                        gc.drawTextLayout(*section_layout, {x1, line.baseline},
                            section.style.foreground.value_or(style.foreground));
                    }
                }
                if (section.style.underline) {
                    gc.setStrokeColor(section.style.foreground.value_or(style.foreground));
                    gc.setStrokeWidth(1.0);
                    gc.beginPath(); gc.moveTo({x1, line.baseline + 2.0}); gc.lineTo({x2, line.baseline + 2.0}); gc.strokePath();
                }
                if (section.style.strikethrough) {
                    gc.setStrokeColor(section.style.foreground.value_or(style.foreground));
                    gc.setStrokeWidth(1.0);
                    const double mid = line.top + line.height * 0.52;
                    gc.beginPath(); gc.moveTo({x1, mid}); gc.lineTo({x2, mid}); gc.strokePath();
                }
            }
        }
    }

    if (focused_ && caret_visible_) {
        const auto position = editor_->cursor();
        const auto index = lineForPosition(position);
        if (index < lines_.size()) {
            const auto& line = lines_[index];
            const double x = line.x + xForGrapheme(line, position.grapheme);
            gc.setFillColor(caret_color_);
            gc.fillRect({x, line.top + 1.0, 1.5, std::max(1.0, line.height - 2.0)});
        }
    }

    gc.restore();
}


auto TextEditorView::xForGrapheme(const VisualLine& line, std::size_t grapheme) const -> double {
    if (!line.layout || grapheme <= line.begin) return 0.0;
    const auto& paragraph = editor_->document().paragraphs()[line.paragraph];
    Text::GraphemeSegmenter segmenter(paragraph.text.view());
    const auto byte_a = segmenter.byteOffset(line.begin);
    const auto byte_b = segmenter.byteOffset(std::min(grapheme, line.end));
    const auto text = paragraph.text.view().substr(byte_a, byte_b - byte_a);
    return line.layout->offsetForIndex(codePointCount(text));
}


auto TextEditorView::lineForPosition(TextPosition position) const -> std::size_t {
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        const auto& line = lines_[i];
        if (line.paragraph == position.paragraph && position.grapheme >= line.begin && position.grapheme <= line.end) {
            if (position.grapheme == line.end && i + 1 < lines_.size() && lines_[i + 1].paragraph == line.paragraph && lines_[i + 1].begin == line.end) continue;
            return i;
        }
    }
    return lines_.empty() ? 0 : lines_.size() - 1;
}


auto TextEditorView::positionAt(const Vec2d& point) const -> TextPosition {
    if (lines_.empty()) return {};
    auto it = std::min_element(lines_.begin(), lines_.end(), [&](const auto& a, const auto& b) {
        return std::abs((a.top + a.height * 0.5) - point.y) < std::abs((b.top + b.height * 0.5) - point.y);
    });
    const auto& line = *it;
    const auto& paragraph = editor_->document().paragraphs()[line.paragraph];
    Text::GraphemeSegmenter segmenter(paragraph.text.view());
    std::size_t best = line.begin;
    double best_distance = std::numeric_limits<double>::max();
    for (std::size_t g = line.begin; g <= line.end; ++g) {
        const double x = line.x + xForGrapheme(line, g);
        const double distance = std::abs(point.x - x);
        if (distance < best_distance) { best_distance = distance; best = g; }
    }
    (void)segmenter;
    return {line.paragraph, best};
}


auto TextEditorView::selectionRange() const -> std::optional<std::pair<TextPosition, TextPosition>> {
    if (!editor_->selection() || editor_->selection()->empty()) return std::nullopt;
    auto a = editor_->selection()->anchor;
    auto b = editor_->selection()->focus;
    if (before(b, a)) std::swap(a, b);
    return std::pair{a, b};
}


void TextEditorView::moveHorizontal(int direction, bool extend) {
    auto position = editor_->cursor();
    const auto& doc = editor_->document();
    if (!extend && editor_->selection() && !editor_->selection()->empty()) {
        const auto r = selectionRange();
        position = direction < 0 ? r->first : r->second;
    } else if (direction < 0) {
        if (position.grapheme > 0) --position.grapheme;
        else if (position.paragraph > 0) { --position.paragraph; position.grapheme = doc.graphemeCount(position.paragraph); }
    } else {
        if (position.grapheme < doc.graphemeCount(position.paragraph)) ++position.grapheme;
        else if (position.paragraph + 1 < doc.paragraphCount()) { ++position.paragraph; position.grapheme = 0; }
    }
    editor_->setCursor(position, extend);
}


void TextEditorView::moveVertical(int direction, bool extend) {
    if (lines_.empty()) return;
    const auto current = lineForPosition(editor_->cursor());
    const auto target = static_cast<std::size_t>(std::clamp<long long>(static_cast<long long>(current) + direction, 0, static_cast<long long>(lines_.size() - 1)));
    const auto& from = lines_[current];
    const double x = from.x + xForGrapheme(from, editor_->cursor().grapheme);
    editor_->setCursor(positionAt({x, lines_[target].top + lines_[target].height * 0.5}), extend);
}


void TextEditorView::moveToLineEdge(bool end, bool extend) {
    if (lines_.empty()) return;
    const auto& line = lines_[lineForPosition(editor_->cursor())];
    editor_->setCursor({line.paragraph, end ? line.end : line.begin}, extend);
}


void TextEditorView::ensureCaretVisible() {
    if (!viewport_ || lines_.empty()) return;
    const auto position = editor_->cursor();
    const auto& line = lines_[lineForPosition(position)];
    const double x = line.x + xForGrapheme(line, position.grapheme);
    const auto scroll = viewport_->scrollPosition();
    const auto maximum = viewport_->maximumScrollPosition();
    Vec2d next = scroll;
    if (line.top < scroll.y) next.y = line.top;
    else if (line.top + line.height > scroll.y + bounds().height) next.y = line.top + line.height - bounds().height;
    if (x < scroll.x) next.x = x;
    else if (x > scroll.x + bounds().width) next.x = x - bounds().width + 2.0;
    next.x = std::clamp(next.x, 0.0, maximum.x);
    next.y = std::clamp(next.y, 0.0, maximum.y);
    viewport_->setScrollPosition(next);
}


void TextEditorView::onFocusChanged(bool focused) {
    caret_visible_ = focused; invalidate();
}


auto TextEditorView::handleEvent(const Event& event) -> bool {
    if (!enabled_ || !editable_) {
        return false;
    }

    const bool shift = event.hasKeyModifier(KeyModifiers::Shift);
    const bool command =
        event.hasKeyModifier(KeyModifiers::Command) ||
        event.hasKeyModifier(KeyModifiers::Super) ||
        event.hasKeyModifier(KeyModifiers::Control);

    // Handle mouse interaction.
    if (event.type_ == EventType::MouseButtonDown &&
        event.mouse_button_ == MouseButton::Left) {

        const Vec2d local_pos = toLocalPosition(event.mouse_pos_);
        const auto position = positionAt(local_pos);

        editor_->setCursor(position, shift);

        dragging_ = true;
        invalidate();
        return true;
    }

    if (event.type_ == EventType::MouseMove && dragging_) {
        const Vec2d local_pos = toLocalPosition(event.mouse_pos_);

        editor_->setCursor(positionAt(local_pos), true);

        invalidate();
        return true;
    }

    if (event.type_ == EventType::MouseButtonUp && dragging_) {
        dragging_ = false;
        return true;
    }

    if (event.type_ != EventType::KeyDown) {
        return false;
    }

    // Handle keyboard shortcuts first.
    if (command) {
        switch (event.key_) {
        case KeyCode::A:
            editor_->selectAll();
            break;

        case KeyCode::C:
            editor_->copy();
            break;

        case KeyCode::X:
            editor_->cut();
            break;

        case KeyCode::V:
            editor_->paste();
            break;

        case KeyCode::Z:
            if (shift) {
                editor_->redo();
            } else {
                editor_->undo();
            }
            break;

        case KeyCode::Y:
            editor_->redo();
            break;

        default:
            return false;
        }

        invalidateLayout();
        ensureCaretVisible();
        return true;
    }

    // Handle navigation and editing keys.
    switch (event.key_) {
    case KeyCode::Left:
        moveHorizontal(-1, shift);
        break;

    case KeyCode::Right:
        moveHorizontal(1, shift);
        break;

    case KeyCode::Up:
        moveVertical(-1, shift);
        break;

    case KeyCode::Down:
        moveVertical(1, shift);
        break;

    case KeyCode::Home:
        moveToLineEdge(false, shift);
        break;

    case KeyCode::End:
        moveToLineEdge(true, shift);
        break;

    case KeyCode::Backspace:
        editor_->backspace();
        break;

    case KeyCode::Delete:
        editor_->deleteForward();
        break;

    case KeyCode::Enter:
    case KeyCode::CarriageReturn:
        editor_->insertText("\n");
        break;

    case KeyCode::Tab:
        editor_->insertText("\t");
        break;

    default:
        // Insert actual text supplied by the platform.
        if (event.text_.empty()) {
            return false;
        }

        editor_->insertText(event.text_.view());
        break;
    }

    invalidateLayout();
    ensureCaretVisible();
    return true;
}


auto TextEditorView::toLocalPosition(
    const Vec2d& screen_position
) const -> Vec2d {

    Vec2d content_position = screen_position;

    if (viewport_ != nullptr) {
        content_position =
            viewport_->screenToContentPosition(screen_position);
    }

    return {
        content_position.x - bounds().x,
        content_position.y - bounds().y
    };
}


} // namespace Grain
