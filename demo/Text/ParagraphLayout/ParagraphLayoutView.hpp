
#pragma once

#include <grain/UI/View.hpp>
#include <grain/Text/TextDocument.hpp>
#include <grain/Text/ParagraphLayout.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <string>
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
    struct ParagraphData {
        double y = 0.0;
        double line_height = 0.0;
        const Text::Paragraph* paragraph = nullptr;
        const Font* font = nullptr;
        std::vector<double> advances;
        std::vector<Text::ParagraphLine> lines;
    };

    Text::TextDocument document_;

    double layout_width_ = 600.0;
    double content_height_ = 0.0;

    std::vector<ParagraphData> paragraphs_;

    void rebuildLayout();
};

} // namespace Grain
