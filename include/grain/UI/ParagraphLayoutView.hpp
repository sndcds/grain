
#pragma once

#include <grain/UI/View.hpp>
#include <grain/Text/TextDocument.hpp>
#include <grain/Text/TextDocumentLayout.hpp>

#include <memory>
#include <vector>

namespace Grain {

class ParagraphLayoutView : public View {
public:
    explicit ParagraphLayoutView(
        double layout_width = 600.0
    );

    void setDocument(const Text::TextDocument& document);

    void setLayoutWidth(double width);

    [[nodiscard]]
    auto contentSize() const -> Sized;

    void drawContent(
        GraphicContext& gc,
        const Rectd& dirty_rect
    ) override;

private:
    const Text::TextDocument* document_ = nullptr;

    double layout_width_ = 600.0;

    std::unique_ptr<Text::TextDocumentLayout> layout_;

    std::vector<Text::LaidOutParagraph> visible_paragraphs_;

    void rebuildLayout();
};

} // namespace Grain
