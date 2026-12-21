#pragma once

#include "Paragraph.hpp"
#include "ShapedParagraph.hpp"

namespace Grain::Text {

class TextShaper {
public:
    virtual ~TextShaper() = default;

    [[nodiscard]]
    virtual auto shape(const Paragraph& paragraph) const
        -> ShapedParagraph = 0;
};

} // namespace Grain::Text