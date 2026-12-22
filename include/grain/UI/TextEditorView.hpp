#pragma once

#include <grain/UI/View.hpp>
#include <grain/UI/ParagraphLayoutView.hpp>
#include <grain/Text/TextDocument.hpp>

namespace Grain {

class TextEditorView : public View {
public:
    explicit TextEditorView(
        double layout_width = 600.0
    );

    void setDocument(Text::TextDocument document);

    void setLayoutWidth(double width);

    [[nodiscard]]
    auto document() const -> const Text::TextDocument& {
        return document_;
    }

    [[nodiscard]]
    auto contentSize() const -> Sized;

private:
    Text::TextDocument document_;

    ParagraphLayoutView* content_view_ = nullptr;
};

} // namespace Grain