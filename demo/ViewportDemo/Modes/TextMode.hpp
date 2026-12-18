#pragma once

#include "DemoMode.hpp"

#include <grain/Text/Font.hpp>

#include <string>
#include <vector>

namespace Grain {

class TextMode : public DemoMode {
public:
    TextMode();

    [[nodiscard]]
    auto contentSize() const -> Sized override;

    void draw(
        GraphicContext& gc,
        const Rectd& dirty_rect,
        const Sized& size
    ) override;

private:
    void createLines();

    Font font_;
    std::vector<std::string> lines_;
    double line_height_ = 0.0;
    double content_width_ = 0.0;
};

} // namespace Grain
