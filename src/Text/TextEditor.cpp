
#include <grain/Text/TextEditor.hpp>

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace Grain {

namespace {

auto lessPosition(const TextPosition& a, const TextPosition& b) -> bool {
    return a.paragraph < b.paragraph ||
        (a.paragraph == b.paragraph && a.grapheme < b.grapheme);
}

} // namespace

// MARK: - TextDocument

TextDocument::TextDocument() {
    TextParagraphStyle default_style;
    default_style.id = 0;

    styles_.emplace(0, std::move(default_style));
    paragraphs_.emplace_back();
}

auto TextDocument::paragraphStyle(TextStyleId id) const -> const TextParagraphStyle& {
    const auto it = styles_.find(id);

    if (it == styles_.end()) {
        throw std::out_of_range("Unknown paragraph style");
    }

    return it->second;
}

auto TextDocument::plainText() const -> String {
    String result;

    for (std::size_t i = 0; i < paragraphs_.size(); ++i) {
        if (i != 0) {
            result.append("\n");
        }

        result.append(paragraphs_[i].text);
    }

    return result;
}

auto TextDocument::addParagraphStyle(TextParagraphStyle style) -> TextStyleId {
    if (next_style_id_ == std::numeric_limits<TextStyleId>::max()) {
        throw std::length_error("Too many paragraph styles");
    }

    const auto style_id = next_style_id_++;

    style.id = style_id;
    styles_.emplace(style_id, std::move(style));

    return style_id;
}

auto TextDocument::updateParagraphStyle(
    TextStyleId id,
    TextParagraphStyle style
) -> bool {
    const auto it = styles_.find(id);

    if (it == styles_.end()) {
        return false;
    }

    style.id = id;
    it->second = std::move(style);

    // Invalidate the cached font. It will be recreated on next access.
    fonts_.erase(id);

    return true;
}

auto TextDocument::setParagraphStyle(
    std::size_t paragraph,
    TextStyleId style_id
) -> bool {
    if (paragraph >= paragraphs_.size()) {
        return false;
    }

    if (!styles_.contains(style_id)) {
        return false;
    }

    paragraphs_[paragraph].style_id = style_id;
    return true;
}

auto TextDocument::font(TextStyleId id) const -> const Font* {
    const auto style_it = styles_.find(id);

    if (style_it == styles_.end()) {
        return nullptr;
    }

    // Return the cached font if it already exists.
    if (const auto font_it = fonts_.find(id); font_it != fonts_.end()) {
        return font_it->second.get();
    }

    const auto& style = style_it->second;

    auto new_font = std::make_shared<Font>(
        style.font_name,
        style.font_size
    );

    if (!new_font->isValid()) {
        return nullptr;
    }

    const auto* result = new_font.get();
    fonts_.emplace(id, std::move(new_font));

    return result;
}

auto TextDocument::byteAtGrapheme(
    std::string_view utf8,
    std::size_t index
) -> std::size_t {
    Text::GraphemeSegmenter segmenter(utf8);

    return segmenter.byteOffset(
        std::min(index, segmenter.count())
    );
}

auto TextDocument::splitLines(std::string_view utf8) -> std::vector<std::string> {
    std::vector<std::string> result;

    std::size_t begin = 0;

    while (true) {
        const auto end = utf8.find('\n', begin);

        result.emplace_back(
            utf8.substr(
                begin,
                end == std::string_view::npos ? end : end - begin
            )
        );

        if (end == std::string_view::npos) {
            break;
        }

        begin = end + 1;
    }

    return result;
}

auto TextDocument::clamp(TextPosition position) const -> TextPosition {
    if (paragraphs_.empty()) {
        return {};
    }

    position.paragraph = std::min(
        position.paragraph,
        paragraphs_.size() - 1
    );

    position.grapheme = std::min(
        position.grapheme,
        graphemeCount(position.paragraph)
    );

    return position;
}

auto TextDocument::graphemeCount(std::size_t paragraph) const -> std::size_t {
    if (paragraph >= paragraphs_.size()) {
        return 0;
    }

    return Text::GraphemeSegmenter(
        paragraphs_[paragraph].text.view()
    ).count();
}

void TextDocument::normalizeSections(TextParagraph& paragraph) {
    const auto count = Text::GraphemeSegmenter(
        paragraph.text.view()
    ).count();

    for (auto& section : paragraph.sections) {
        section.start = std::min(section.start, count);
        section.length = std::min(
            section.length,
            count - section.start
        );
    }

    std::erase_if(
        paragraph.sections,
        [](const TextSection& section) {
            return section.length == 0;
        }
    );
}

auto TextDocument::insert(
    TextPosition position,
    std::string_view utf8
) -> TextPosition {
    position = clamp(position);

    if (!String(utf8).isValidUtf8()) {
        return position;
    }

    const auto lines = splitLines(utf8);

    auto& paragraph = paragraphs_[position.paragraph];

    const auto byte = byteAtGrapheme(
        paragraph.text.view(),
        position.grapheme
    );

    // Single paragraph insertion.
    if (lines.size() == 1) {
        std::string updated(paragraph.text.view());

        updated.insert(byte, lines.front());

        paragraph.text.assign(std::string_view(updated));

        const auto added = Text::GraphemeSegmenter(
            lines.front()
        ).count();

        for (auto& section : paragraph.sections) {
            if (section.start >= position.grapheme) {
                section.start += added;
            } else if (section.start + section.length > position.grapheme) {
                section.length += added;
            }
        }

        return {
            position.paragraph,
            position.grapheme + added
        };
    }

    // Multi-paragraph insertion.
    const TextStyleId style_id = paragraph.style_id;

    const std::string prefix(
        paragraph.text.view().substr(0, byte)
    );

    const std::string suffix(
        paragraph.text.view().substr(byte)
    );

    paragraph.text.assign(
        std::string_view(prefix + lines.front())
    );

    paragraph.sections.clear();

    std::size_t insert_at = position.paragraph + 1;

    for (std::size_t i = 1; i < lines.size(); ++i) {
        TextParagraph next;

        next.style_id = style_id;

        if (i + 1 == lines.size()) {
            next.text.assign(
                std::string_view(lines[i] + suffix)
            );
        } else {
            next.text.assign(
                std::string_view(lines[i])
            );
        }

        paragraphs_.insert(
            paragraphs_.begin() + static_cast<std::ptrdiff_t>(insert_at),
            std::move(next)
        );

        ++insert_at;
    }

    const auto last_index =
        position.paragraph + lines.size() - 1;

    const auto cursor_index = Text::GraphemeSegmenter(
        lines.back()
    ).count();

    return {
        last_index,
        cursor_index
    };
}

auto TextDocument::erase(
    TextPosition first,
    TextPosition last
) -> TextPosition {
    first = clamp(first);
    last = clamp(last);

    if (lessPosition(last, first)) {
        std::swap(first, last);
    }

    if (first == last) {
        return first;
    }

    auto& start = paragraphs_[first.paragraph];

    const auto start_byte = byteAtGrapheme(
        start.text.view(),
        first.grapheme
    );

    const auto end_byte = byteAtGrapheme(
        paragraphs_[last.paragraph].text.view(),
        last.grapheme
    );

    std::string merged(
        start.text.view().substr(0, start_byte)
    );

    merged.append(
        paragraphs_[last.paragraph].text.view().substr(end_byte)
    );

    start.text.assign(std::string_view(merged));
    start.sections.clear();

    paragraphs_.erase(
        paragraphs_.begin() + static_cast<std::ptrdiff_t>(first.paragraph + 1),
        paragraphs_.begin() + static_cast<std::ptrdiff_t>(last.paragraph + 1)
    );

    return {
        first.paragraph,
        Text::GraphemeSegmenter(
            start.text.view().substr(0, start_byte)
        ).count()
    };
}

auto TextDocument::applySectionStyle(
    TextPosition first,
    TextPosition last,
    const TextSectionStyle& style
) -> bool {
    first = clamp(first);
    last = clamp(last);

    if (lessPosition(last, first)) {
        std::swap(first, last);
    }

    if (first == last) {
        return false;
    }

    if (first.paragraph != last.paragraph) {
        for (std::size_t p = first.paragraph; p <= last.paragraph; ++p) {
            const auto begin =
                p == first.paragraph ? first.grapheme : 0;

            const auto end =
                p == last.paragraph ? last.grapheme : graphemeCount(p);

            if (end > begin) {
                paragraphs_[p].sections.push_back({
                    begin,
                    end - begin,
                    style
                });
            }

            normalizeSections(paragraphs_[p]);
        }

        return true;
    }

    paragraphs_[first.paragraph].sections.push_back({
        first.grapheme,
        last.grapheme - first.grapheme,
        style
    });

    normalizeSections(paragraphs_[first.paragraph]);

    return true;
}

// MARK: - TextEditor

TextEditor::TextEditor() = default;

void TextEditor::setClipboard(
    ClipboardRead read,
    ClipboardWrite write
) {
    clipboard_read_ = std::move(read);
    clipboard_write_ = std::move(write);
}

auto TextEditor::captureState() const -> EditorState {
    return {
        document_,
        cursor_,
        selection_
    };
}

void TextEditor::restoreState(const EditorState& state) {
    document_ = state.document;
    cursor_ = state.cursor;
    selection_ = state.selection;
}

void TextEditor::pushHistory(
    EditorState before,
    HistoryKind kind,
    bool allow_merge
) {
    if (history_limit_ == 0) {
        return;
    }

    auto after = captureState();

    const bool same_selection =
        before.selection == after.selection;

    const bool merge =
        allow_merge &&
        !undo_stack_.empty() &&
        undo_stack_.back().kind == kind &&
        undo_stack_.back().after.cursor == before.cursor &&
        undo_stack_.back().after.selection == before.selection &&
        !before.selection &&
        same_selection;

    if (merge) {
        undo_stack_.back().after = std::move(after);
    } else {
        undo_stack_.push_back({
            std::move(before),
            std::move(after),
            kind
        });

        if (undo_stack_.size() > history_limit_) {
            undo_stack_.erase(undo_stack_.begin());
        }
    }

    redo_stack_.clear();
}

void TextEditor::undo() {
    if (undo_stack_.empty()) {
        return;
    }

    auto entry = std::move(undo_stack_.back());
    undo_stack_.pop_back();

    restoreState(entry.before);

    redo_stack_.push_back(std::move(entry));
}

void TextEditor::redo() {
    if (redo_stack_.empty()) {
        return;
    }

    auto entry = std::move(redo_stack_.back());
    redo_stack_.pop_back();

    restoreState(entry.after);

    undo_stack_.push_back(std::move(entry));
}

void TextEditor::clearHistory() {
    undo_stack_.clear();
    redo_stack_.clear();
}

void TextEditor::setHistoryLimit(std::size_t limit) {
    history_limit_ = limit;

    if (undo_stack_.size() > history_limit_) {
        undo_stack_.erase(
            undo_stack_.begin(),
            undo_stack_.begin() + static_cast<std::ptrdiff_t>(
                undo_stack_.size() - history_limit_
            )
        );
    }

    if (history_limit_ == 0) {
        clearHistory();
    }
}

void TextEditor::setCursor(
    TextPosition position,
    bool extend_selection
) {
    position = document_.clamp(position);

    if (extend_selection) {
        if (!selection_) {
            selection_ = TextSelection{
                cursor_,
                position
            };
        } else {
            selection_->focus = position;
        }
    } else {
        selection_.reset();
    }

    cursor_ = position;
}

void TextEditor::selectAll() {
    const auto& paragraphs = document_.paragraphs();

    if (paragraphs.empty()) {
        return;
    }

    selection_ = TextSelection{
        {0, 0},
        {
            paragraphs.size() - 1,
            document_.graphemeCount(paragraphs.size() - 1)
        }
    };

    cursor_ = selection_->focus;
}

void TextEditor::clearSelection() {
    selection_.reset();
}

auto TextEditor::orderedSelection() const
    -> std::optional<std::pair<TextPosition, TextPosition>> {
    if (!selection_ || selection_->empty()) {
        return std::nullopt;
    }

    auto a = selection_->anchor;
    auto b = selection_->focus;

    if (lessPosition(b, a)) {
        std::swap(a, b);
    }

    return std::pair{a, b};
}

void TextEditor::replaceSelection(std::string_view utf8) {
    if (const auto range = orderedSelection()) {
        cursor_ = document_.erase(
            range->first,
            range->second
        );
    }

    cursor_ = document_.insert(cursor_, utf8);

    selection_.reset();
}

void TextEditor::insertText(std::string_view utf8) {
    if (utf8.empty() || !String(utf8).isValidUtf8()) {
        return;
    }

    auto before = captureState();

    const bool merge =
        !selection_ &&
        utf8.find('\n') == std::string_view::npos;

    replaceSelection(utf8);

    pushHistory(
        std::move(before),
        HistoryKind::Insert,
        merge
    );
}

void TextEditor::backspace() {
    if (orderedSelection()) {
        deleteSelection();
        return;
    }

    auto before = captureState();

    bool changed = false;

    if (cursor_.grapheme > 0) {
        auto previous = cursor_;
        --previous.grapheme;

        cursor_ = document_.erase(
            previous,
            cursor_
        );

        changed = true;
    } else if (cursor_.paragraph > 0) {
        auto previous = TextPosition{
            cursor_.paragraph - 1,
            document_.graphemeCount(cursor_.paragraph - 1)
        };

        cursor_ = document_.erase(
            previous,
            cursor_
        );

        changed = true;
    }

    if (changed) {
        pushHistory(
            std::move(before),
            HistoryKind::Backspace,
            true
        );
    }
}

void TextEditor::deleteForward() {
    if (orderedSelection()) {
        deleteSelection();
        return;
    }

    auto before = captureState();

    bool changed = false;

    const auto count = document_.graphemeCount(
        cursor_.paragraph
    );

    if (cursor_.grapheme < count) {
        auto next = cursor_;
        ++next.grapheme;

        cursor_ = document_.erase(
            cursor_,
            next
        );

        changed = true;
    } else if (cursor_.paragraph + 1 < document_.paragraphCount()) {
        cursor_ = document_.erase(
            cursor_,
            {cursor_.paragraph + 1, 0}
        );

        changed = true;
    }

    if (changed) {
        pushHistory(
            std::move(before),
            HistoryKind::DeleteForward,
            true
        );
    }
}

void TextEditor::deleteSelection() {
    const auto range = orderedSelection();

    if (!range) {
        return;
    }

    auto before = captureState();

    cursor_ = document_.erase(
        range->first,
        range->second
    );

    selection_.reset();

    pushHistory(
        std::move(before),
        HistoryKind::Other
    );
}

void TextEditor::copy() {
    const auto range = orderedSelection();

    if (!range || !clipboard_write_) {
        return;
    }

    const auto& paragraphs = document_.paragraphs();

    std::string text;

    for (
        std::size_t p = range->first.paragraph;
        p <= range->second.paragraph;
        ++p
    ) {
        if (p != range->first.paragraph) {
            text.push_back('\n');
        }

        const auto begin =
            p == range->first.paragraph ? range->first.grapheme : 0;

        const auto end =
            p == range->second.paragraph
                ? range->second.grapheme
                : document_.graphemeCount(p);

        const auto view = paragraphs[p].text.view();

        const auto begin_byte = TextDocument::byteAtGrapheme(
            view,
            begin
        );

        const auto end_byte = TextDocument::byteAtGrapheme(
            view,
            end
        );

        text.append(
            view.substr(
                begin_byte,
                end_byte - begin_byte
            )
        );
    }

    clipboard_write_(text);
}

void TextEditor::cut() {
    copy();
    deleteSelection();
}

void TextEditor::paste() {
    if (!clipboard_read_) {
        return;
    }

    const auto text = clipboard_read_();
    insertText(text);
}

auto TextEditor::setParagraphStyle(TextStyleId style_id) -> bool {
    const auto paragraph = cursor_.paragraph;

    if (
        paragraph >= document_.paragraphCount() ||
        document_.paragraphs()[paragraph].style_id == style_id
    ) {
        return false;
    }

    auto before = captureState();

    if (!document_.setParagraphStyle(paragraph, style_id)) {
        return false;
    }

    pushHistory(
        std::move(before),
        HistoryKind::Other
    );

    return true;
}

auto TextEditor::applySectionStyle(
    const TextSectionStyle& style
) -> bool {
    const auto range = orderedSelection();

    if (!range) {
        return false;
    }

    auto before = captureState();

    if (!document_.applySectionStyle(
        range->first,
        range->second,
        style
    )) {
        return false;
    }

    pushHistory(
        std::move(before),
        HistoryKind::Other
    );

    return true;
}

} // namespace Grain
