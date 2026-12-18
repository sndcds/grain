#pragma once

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Geometry/Size.hpp>
#include <grain/Input/Event.hpp>

namespace Grain {

class DemoMode {
public:
    virtual ~DemoMode() = default;

    [[nodiscard]]
    virtual auto contentSize() const -> Sized = 0;

    virtual void draw(
        GraphicContext& gc,
        const Rectd& dirty_rect,
        const Sized& size
    ) = 0;

    virtual void onMouseEvent(const Event& event) {
        (void)event;
    }
};

} // namespace Grain
