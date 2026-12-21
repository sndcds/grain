#include <grain/UI/TextEditorView.hpp>

#include <grain/Text/Font.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <algorithm>
#include <cctype>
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
    int32_t count = 0;
    for (const unsigned char byte : text) {
        if ((byte & 0xC0u) != 0x80u) ++count;
    }
    return count;
}


auto isBreakSpace(std::string_view grapheme) -> bool {
    return grapheme == " " || grapheme == "\t";
}


auto isWordGrapheme(std::string_view grapheme) -> bool {
    if (grapheme.empty()) return false;
    const auto first = static_cast<unsigned char>(grapheme.front());
    if (first >= 0x80u) return true;
    return std::isalnum(first) != 0 || first == '_';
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
    desired_cursor_x_.reset();
    invalidateLayout();
}


void TextEditorView::setClipboard(
    TextEditor::ClipboardRead read,
    TextEditor::ClipboardWrite write)
{
    editor_->setClipboard(std::move(read), std::move(write));
}


void TextEditorView::refresh() {
    desired_cursor_x_.reset();
    invalidateLayout();
    caret_scroll_pending_ = true;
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

    for (std::size_t paragraph_index = 0;
         paragraph_index < document.paragraphCount();
         ++paragraph_index) {
        const auto& paragraph = document.paragraphs()[paragraph_index];
        const auto& style = document.paragraphStyle(paragraph.style_id);
        const Font font = fontFor(style);
        const std::string_view paragraph_text = paragraph.text.view();
        Text::GraphemeSegmenter segmenter(paragraph_text);
        const std::size_t grapheme_count = segmenter.count();

        // Measure the paragraph once. The old editor also separated line
        // measurement from line drawing; doing this here avoids constructing
        // every possible prefix layout while searching for a wrap point.
        auto paragraph_layout = gc.createTextLayout(paragraph.text, font);

        std::vector<int32_t> codepoint_offsets(grapheme_count + 1, 0);
        for (std::size_t grapheme = 0; grapheme < grapheme_count; ++grapheme) {
            const auto begin = segmenter.byteOffset(grapheme);
            const auto end = segmenter.byteOffset(grapheme + 1);
            codepoint_offsets[grapheme + 1] =
                codepoint_offsets[grapheme] +
                codePointCount(paragraph_text.substr(begin, end - begin));
        }

        const double left = padding_left_ + style.indent_left;
        const double right_limit = std::max(
            left + 1.0,
            bounds().width - padding_right_ - style.indent_right
        );

        std::size_t start = 0;
        bool first_line = true;
        do {
            const double indent = first_line ? style.first_line_indent : 0.0;
            const double line_x = left + indent;
            std::size_t end = grapheme_count;

            if (should_wrap && paragraph_layout && start < grapheme_count) {
                const double available_width = std::max(1.0, right_limit - line_x);
                const double start_offset = paragraph_layout->offsetForIndex(
                    codepoint_offsets[start]
                );

                // Find the last grapheme boundary that fits. Offsets are
                // measured from one paragraph layout, so each candidate is
                // O(1) and no temporary TextLayout objects are needed.
                std::size_t low = start + 1;
                std::size_t high = grapheme_count;
                std::size_t fit = start + 1;
                while (low <= high) {
                    const std::size_t middle = low + (high - low) / 2;
                    const double width = paragraph_layout->offsetForIndex(
                        codepoint_offsets[middle]
                    ) - start_offset;
                    if (width <= available_width) {
                        fit = middle;
                        low = middle + 1;
                    } else {
                        if (middle == 0) break;
                        high = middle - 1;
                    }
                }
                end = fit;

                // Prefer a word boundary when one exists in the fitted range.
                // The whitespace remains in the preceding line, preserving
                // the document text exactly.
                if (end < grapheme_count && end > start + 1) {
                    for (std::size_t candidate = end; candidate > start + 1; --candidate) {
                        const auto byte_begin = segmenter.byteOffset(candidate - 1);
                        const auto byte_end = segmenter.byteOffset(candidate);
                        if (isBreakSpace(paragraph_text.substr(
                                byte_begin, byte_end - byte_begin))) {
                            end = candidate;
                            break;
                        }
                    }
                }
            }

            if (start == grapheme_count) end = start;

            const auto byte_begin = segmenter.byteOffset(start);
            const auto byte_end = segmenter.byteOffset(end);
            String line_text(paragraph_text.substr(byte_begin, byte_end - byte_begin));
            auto line_layout = gc.createTextLayout(line_text, font);

            const double ascent = line_layout ? line_layout->ascent() : style.font_size;
            const double descent = line_layout ? line_layout->descent() : style.font_size * 0.25;
            const double line_height = std::max(
                1.0,
                (ascent + descent) * style.line_spacing
            );

            if (first_line) y += style.space_before;

            VisualLine line;
            line.paragraph = paragraph_index;
            line.begin = start;
            line.end = end;
            line.x = line_x;
            line.top = y;
            line.baseline = y + ascent;
            line.height = line_height;
            line.text = std::move(line_text);
            line.codepoint_offsets.reserve(end - start + 1);
            for (std::size_t boundary = start; boundary <= end; ++boundary) {
                line.codepoint_offsets.push_back(
                    codepoint_offsets[boundary] - codepoint_offsets[start]
                );
            }
            line.layout = std::move(line_layout);

            if (line.layout) {
                widest_line = std::max(
                    widest_line,
                    line.x + line.layout->width()
                );
            }

            lines_.push_back(std::move(line));
            y += line_height;
            start = end;
            first_line = false;
        } while (start < grapheme_count || first_line);

        if (paragraph_index + 1 < document.paragraphCount()) {
            const bool different_style =
                document.paragraphs()[paragraph_index + 1].style_id != paragraph.style_id;
            y += different_style
                ? style.space_after_different_style
                : style.space_after_same_style;
        }
    }

    if (lines_.empty()) {
        VisualLine line;
        line.layout = gc.createTextLayout(String{}, Font(14.0f));
        line.height = 18.0;
        line.baseline = padding_top_ + 14.0;
        line.codepoint_offsets = {0};
        lines_.push_back(std::move(line));
    }

    content_width_ = should_wrap
        ? std::max(0.0, bounds().width)
        : widest_line + padding_right_;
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
    if (caret_scroll_pending_) {
        caret_scroll_pending_ = false;
        ensureCaretVisible();
    }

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
                const auto local_start = line.codepoint_offsets[a - line.begin];
                const auto local_end = line.codepoint_offsets[b - line.begin];
                const auto section_byte_begin = TextDocument::byteAtGrapheme(
                    paragraph.text.view(), a
                );
                const auto section_byte_end = TextDocument::byteAtGrapheme(
                    paragraph.text.view(), b
                );
                const String section_text(paragraph.text.view().substr(
                    section_byte_begin, section_byte_end - section_byte_begin
                ));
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


auto TextEditorView::xForGrapheme(
    const VisualLine& line,
    std::size_t grapheme
) const -> double {
    if (!line.layout || grapheme <= line.begin) return 0.0;

    const auto local_index = std::min(
        grapheme - line.begin,
        line.codepoint_offsets.size() - 1
    );
    return line.layout->offsetForIndex(line.codepoint_offsets[local_index]);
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
    std::size_t best = line.begin;
    double best_distance = std::numeric_limits<double>::max();
    for (std::size_t g = line.begin; g <= line.end; ++g) {
        const double x = line.x + xForGrapheme(line, g);
        const double distance = std::abs(point.x - x);
        if (distance < best_distance) { best_distance = distance; best = g; }
    }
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
    if (!desired_cursor_x_) {
        desired_cursor_x_ = from.x + xForGrapheme(from, editor_->cursor().grapheme);
    }
    editor_->setCursor(positionAt({
        *desired_cursor_x_,
        lines_[target].top + lines_[target].height * 0.5
    }), extend);
    caret_scroll_pending_ = true;
    invalidate();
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

        if (!shift && event.mouse_click_count_ >= 3) {
            const auto& document = editor_->document();
            if (position.paragraph < document.paragraphCount()) {
                editor_->setCursor({position.paragraph, 0});
                editor_->setCursor({
                    position.paragraph,
                    document.graphemeCount(position.paragraph)
                }, true);
            }
        } else if (!shift && event.mouse_click_count_ == 2) {
            const auto& document = editor_->document();
            if (position.paragraph < document.paragraphCount()) {
                const auto& text = document.paragraphs()[position.paragraph].text;
                Text::GraphemeSegmenter segmenter(text.view());
                const auto count = segmenter.count();
                if (count > 0) {
                    const auto selected = std::min(position.grapheme, count - 1);
                    const auto byteAt = [&](std::size_t index) {
                        return segmenter.byteOffset(index);
                    };
                    const auto graphemeText = [&](std::size_t index) {
                        const auto begin = byteAt(index);
                        const auto end = byteAt(index + 1);
                        return text.view().substr(begin, end - begin);
                    };

                    std::size_t begin = selected;
                    std::size_t end = selected + 1;
                    if (isWordGrapheme(graphemeText(selected))) {
                        while (begin > 0 && isWordGrapheme(graphemeText(begin - 1))) --begin;
                        while (end < count && isWordGrapheme(graphemeText(end))) ++end;
                    }
                    editor_->setCursor({position.paragraph, begin});
                    editor_->setCursor({position.paragraph, end}, true);
                }
            }
        }

        desired_cursor_x_.reset();
        caret_scroll_pending_ = true;

        dragging_ = true;
        invalidate();
        return true;
    }

    if (event.type_ == EventType::MouseMove && dragging_) {
        const Vec2d local_pos = toLocalPosition(event.mouse_pos_);

        editor_->setCursor(positionAt(local_pos), true);
        desired_cursor_x_.reset();
        caret_scroll_pending_ = true;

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

        refresh();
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

    case KeyCode::PageUp:
        if (viewport_) viewport_->scrollBy({0.0, -std::max(1.0, bounds().height - 32.0)});
        return true;

    case KeyCode::PageDown:
        if (viewport_) viewport_->scrollBy({0.0, std::max(1.0, bounds().height - 32.0)});
        return true;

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

    const bool changed_text =
        event.key_ == KeyCode::Backspace ||
        event.key_ == KeyCode::Delete ||
        event.key_ == KeyCode::Enter ||
        event.key_ == KeyCode::CarriageReturn ||
        event.key_ == KeyCode::Tab ||
        !event.text_.empty();

    desired_cursor_x_.reset();
    if (changed_text) {
        refresh();
    } else {
        caret_scroll_pending_ = true;
        invalidate();
    }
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
