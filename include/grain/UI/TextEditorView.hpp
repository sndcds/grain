#pragma once

#include <grain/UI/Component.hpp>
#include <grain/Text/TextEditor.hpp>
#include <grain/Text/TextLayout.hpp>
#include <grain/UI/Viewport.hpp>

#include <memory>
#include <vector>

namespace Grain {

/**
 * A multiline, grapheme-aware visual editor for a TextEditor model.
 */
class TextEditorView : public Component {
public:
    explicit TextEditorView();
    explicit TextEditorView(TextEditor& editor);
    ~TextEditorView() override = default;

    [[nodiscard]] auto editor() -> TextEditor& { return *editor_; }
    [[nodiscard]] auto editor() const -> const TextEditor& { return *editor_; }
    void setEditor(TextEditor& editor);

    void setClipboard(
        TextEditor::ClipboardRead read,
        TextEditor::ClipboardWrite write
    );

    /** Call after modifying editor().document() directly. */
    void refresh();

    void setViewport(Viewport* viewport) { viewport_ = viewport; updateContentSize(); }
    void setPadding(double left, double top, double right, double bottom);
    void setWrapLines(bool wrap);
    [[nodiscard]] auto wrapLines() const -> bool { return wrap_lines_; }
    void setCaretColor(const Color& color);
    void setSelectionColor(const Color& color);
    void setBackgroundColor(const Color& color);

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void layoutSizing() override;
    void layoutPreferredSizing() override;
    auto layoutPositioning(const Rectd& bounds) -> LayoutResult& override;
    auto handleEvent(const Event& event) -> bool override;
    void onFocusChanged(bool focused) override;

private:
    struct VisualLine {
        std::size_t paragraph = 0;
        std::size_t begin = 0;
        std::size_t end = 0;
        double x = 0.0;
        double top = 0.0;
        double baseline = 0.0;
        double height = 0.0;
        String text;
        // Code-point index for each local grapheme boundary.
        std::vector<int32_t> codepoint_offsets;
        std::unique_ptr<TextLayout> layout;
    };

    void rebuildLayout(GraphicContext& gc);
    void ensureLayout(GraphicContext& gc);
    void updateContentSize();
    void ensureCaretVisible();
    [[nodiscard]] auto lineForPosition(TextPosition position) const -> std::size_t;
    [[nodiscard]] auto positionAt(const Vec2d& point) const -> TextPosition;
    [[nodiscard]] auto xForGrapheme(const VisualLine& line, std::size_t grapheme) const -> double;
    [[nodiscard]] auto selectionRange() const -> std::optional<std::pair<TextPosition, TextPosition>>;
    void moveHorizontal(int direction, bool extend);
    void moveVertical(int direction, bool extend);
    void moveToLineEdge(bool end, bool extend);
    void invalidateLayout();

    auto toLocalPosition(const Vec2d& screen_position) const -> Vec2d;

    TextEditor owned_editor_;
    TextEditor* editor_ = &owned_editor_;
    Viewport* viewport_ = nullptr;
    std::vector<VisualLine> lines_;
    double padding_left_ = 8.0;
    double padding_top_ = 8.0;
    double padding_right_ = 8.0;
    double padding_bottom_ = 8.0;
    double content_width_ = 0.0;
    double content_height_ = 0.0;
    double preferred_width_ = 480.0;
    double preferred_height_ = 320.0;
    bool wrap_lines_ = true;
    bool layout_valid_ = false;
    bool dragging_ = false;
    bool caret_visible_ = true;
    bool caret_scroll_pending_ = false;
    std::optional<double> desired_cursor_x_;
    Color caret_color_{0.08f, 0.08f, 0.08f, 1.0f};
    Color selection_color_{0.25f, 0.48f, 0.85f, 0.35f};
    Color background_color_{1.0f, 1.0f, 1.0f, 1.0f};
};

} // namespace Grain
