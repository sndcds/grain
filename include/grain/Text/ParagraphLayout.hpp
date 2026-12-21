#pragma once

#include "ParagraphLayoutResult.hpp"

namespace Grain::Text {

class ParagraphLayout {
public:
    virtual ~ParagraphLayout() = default;

    [[nodiscard]]
    virtual auto layout(
        const ShapedParagraph& paragraph,
        const ParagraphStyle& style,
        double available_width
    ) const -> ParagraphLayoutResult = 0;
};

} // namespace Grain::Text