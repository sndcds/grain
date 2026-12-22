#pragma once

#include <grain/UI/View.hpp>
#include <grain/Text/TextDocument.hpp>
#include <grain/Text/TextDocumentLayout.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <memory>
#include <vector>

namespace Grain {

class ParagraphLayoutView : public View {
public:
    explicit ParagraphLayoutView(
        double layout_width = 600.0
    );

    void setDocument(Text::TextDocument document);

    void setLayoutWidth(double width);

    [[nodiscard]]
    auto contentSize() const -> Sized;

    void drawContent(
        GraphicContext& gc,
        const Rectd& dirty_rect
    ) override;

private:
    Text::TextDocument document_;

    double layout_width_ = 600.0;

    std::unique_ptr<Text::TextDocumentLayout> layout_;

    std::vector<Text::LaidOutParagraph> visible_paragraphs_;

    void rebuildLayout();
};

} // namespace Grain