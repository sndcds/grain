#pragma once

#include "DemoMode.hpp"

#include <grain/Text/Font.hpp>

namespace Grain {

// Placeholder for the future OBJ loader and renderer.
// The mode is already selectable and can later own the parsed mesh,
// camera and rendering resources.
class ObjMode : public DemoMode {
public:
    ObjMode();

    [[nodiscard]]
    auto contentSize() const -> Sized override;

    void draw(
        GraphicContext& gc,
        const Rectd& dirty_rect,
        const Sized& size
    ) override;

private:
    Font font_;
};

} // namespace Grain
