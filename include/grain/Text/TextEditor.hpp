
#pragma once

#include <grain/String/String.hpp>
#include <grain/Color/Color.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>
#include <grain/Text/Font.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Grain {

using TextStyleId = std::uint32_t;

struct TextSectionStyle {
    bool bold = false;
    bool italic = false;
    bool underline = false;
    bool strikethrough = false;
    std::optional<Color> foreground;
    std::optional<float> font_size;
};

struct TextParagraphStyle {
    TextStyleId id = 0;
    String name = "Normal";
    String font_name = "Helvetica";
    float font_size = 14.0f;
    Color foreground = Color::black();

    double line_spacing = 1.2;
    double space_before = 0.0;
    double space_after_same_style = 4.0;
    double space_after_different_style = 12.0;

    double indent_left = 0.0;
    double indent_right = 0.0;
    double first_line_indent = 0.0;
};

enum class TextLineBreakMode {
    Manual,
    Automatic
};

struct TextSection {
    std::size_t start = 0; // Grapheme index, inclusive.
    std::size_t length = 0;
    TextSectionStyle style;
};

struct TextParagraph {
    String text;
    TextStyleId style_id = 0;
    std::vector<TextSection> sections;
};

struct TextPosition {
    std::size_t paragraph = 0;
    std::size_t grapheme = 0;

    friend auto operator==(
        const TextPosition&,
        const TextPosition&
    ) -> bool = default;
};

struct TextSelection {
    TextPosition anchor;
    TextPosition focus;

    [[nodiscard]]
    auto empty() const -> bool {
        return anchor == focus;
    }

    friend auto operator==(
        const TextSelection&,
        const TextSelection&
    ) -> bool = default;
};

class TextDocument {
public:
    TextDocument();

    [[nodiscard]]
    auto paragraphs() const -> const std::vector<TextParagraph>& {
        return paragraphs_;
    }

    [[nodiscard]]
    auto paragraphStyles() const
        -> const std::map<TextStyleId, TextParagraphStyle>& {
        return styles_;
    }

    [[nodiscard]]
    auto paragraphStyle(TextStyleId id) const
        -> const TextParagraphStyle&;

    [[nodiscard]]
    auto paragraphCount() const -> std::size_t {
        return paragraphs_.size();
    }

    [[nodiscard]]
    auto plainText() const -> String;

    // Paragraph styles

    auto addParagraphStyle(
        TextParagraphStyle style
    ) -> TextStyleId;

    auto updateParagraphStyle(
        TextStyleId id,
        TextParagraphStyle style
    ) -> bool;

    auto setParagraphStyle(
        std::size_t paragraph,
        TextStyleId style_id
    ) -> bool;

    // Font handling

    [[nodiscard]]
    auto font(TextStyleId id) const -> const Font*;

    // Text editing

    auto insert(
        TextPosition position,
        std::string_view utf8
    ) -> TextPosition;

    auto erase(
        TextPosition first,
        TextPosition last
    ) -> TextPosition;

    auto applySectionStyle(
        TextPosition first,
        TextPosition last,
        const TextSectionStyle& style
    ) -> bool;

    // Grapheme utilities

    [[nodiscard]]
    auto graphemeCount(std::size_t paragraph) const -> std::size_t;

    [[nodiscard]]
    auto clamp(TextPosition position) const -> TextPosition;

    static auto byteAtGrapheme(
        std::string_view utf8,
        std::size_t index
    ) -> std::size_t;

private:
    std::vector<TextParagraph> paragraphs_;

    std::map<TextStyleId, TextParagraphStyle> styles_;

    // Lazily created fonts, indexed by paragraph style ID.
    // Mutable because font() is a const lookup with lazy initialization.
    mutable std::map<TextStyleId, std::shared_ptr<Font>> fonts_;

    TextStyleId next_style_id_ = 1;

    static auto splitLines(
        std::string_view utf8
    ) -> std::vector<std::string>;

    void normalizeSections(TextParagraph& paragraph);
};

class TextEditor {
public:
    using ClipboardWrite = std::function<void(std::string_view)>;
    using ClipboardRead = std::function<std::string()>;

    TextEditor();

    [[nodiscard]]
    auto document() const -> const TextDocument& {
        return document_;
    }

    [[nodiscard]]
    auto document() -> TextDocument& {
        return document_;
    }

    [[nodiscard]]
    auto cursor() const -> TextPosition {
        return cursor_;
    }

    [[nodiscard]]
    auto selection() const -> const std::optional<TextSelection>& {
        return selection_;
    }

    void setClipboard(
        ClipboardRead read,
        ClipboardWrite write
    );

    // Undo/redo history.

    void undo();
    void redo();

    [[nodiscard]]
    auto canUndo() const -> bool {
        return !undo_stack_.empty();
    }

    [[nodiscard]]
    auto canRedo() const -> bool {
        return !redo_stack_.empty();
    }

    void clearHistory();
    void setHistoryLimit(std::size_t limit);

    void setLineBreakMode(TextLineBreakMode mode) {
        line_break_mode_ = mode;
    }

    [[nodiscard]]
    auto lineBreakMode() const -> TextLineBreakMode {
        return line_break_mode_;
    }

    // Cursor and selection.

    void setCursor(
        TextPosition position,
        bool extend_selection = false
    );

    void selectAll();
    void clearSelection();

    // Editing.

    void insertText(std::string_view utf8);
    void backspace();
    void deleteForward();
    void deleteSelection();

    // Clipboard.

    void copy();
    void cut();
    void paste();

    // Formatting.

    auto setParagraphStyle(TextStyleId style_id) -> bool;

    auto applySectionStyle(
        const TextSectionStyle& style
    ) -> bool;

private:
    enum class HistoryKind {
        Other,
        Insert,
        Backspace,
        DeleteForward
    };

    struct EditorState {
        TextDocument document;
        TextPosition cursor;
        std::optional<TextSelection> selection;
    };

    struct HistoryEntry {
        EditorState before;
        EditorState after;
        HistoryKind kind = HistoryKind::Other;
    };

    TextDocument document_;

    TextPosition cursor_{};
    std::optional<TextSelection> selection_;

    TextLineBreakMode line_break_mode_ = TextLineBreakMode::Automatic;

    ClipboardRead clipboard_read_;
    ClipboardWrite clipboard_write_;

    std::vector<HistoryEntry> undo_stack_;
    std::vector<HistoryEntry> redo_stack_;

    std::size_t history_limit_ = 100;

    [[nodiscard]]
    auto captureState() const -> EditorState;

    void restoreState(const EditorState& state);

    void pushHistory(
        EditorState before,
        HistoryKind kind,
        bool allow_merge = false
    );

    [[nodiscard]]
    auto orderedSelection() const
        -> std::optional<std::pair<TextPosition, TextPosition>>;

    void replaceSelection(std::string_view utf8);
};

} // namespace Grain
