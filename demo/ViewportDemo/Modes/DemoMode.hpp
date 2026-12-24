#pragma once

#include <grain/Geometry/Size.hpp>
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Input/Event.hpp>

namespace Grain {

class DemoMode {
  public:
    virtual ~DemoMode() = default;

    [[nodiscard]] virtual auto contentSize() const -> Sized = 0;

    virtual void draw(GraphicContext& gc, const Rectd& dirty_rect, const Sized& size) = 0;

    [[nodiscard]] virtual auto usesTextEditorView() const -> bool {
        return false;
    }

    virtual auto onMouseEvent(const Event& event) -> bool {
        (void)event;
        return false;
    }

    virtual void onInteractionCancelled() {}
};

} // namespace Grain
