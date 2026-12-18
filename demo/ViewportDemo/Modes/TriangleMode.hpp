#pragma once

#include "DemoMode.hpp"

namespace Grain {

class TriangleMode : public DemoMode {
public:
    [[nodiscard]]
    auto contentSize() const -> Sized override;

    void draw(
        GraphicContext& gc,
        const Rectd& dirty_rect,
        const Sized& size
    ) override;
};

} // namespace Grain
