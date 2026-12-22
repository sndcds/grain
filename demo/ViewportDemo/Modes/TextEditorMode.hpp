#pragma once

#include "DemoMode.hpp"

namespace Grain {

/** Selects the interactive TextEditorView hosted by DemoContentView. */
class TextEditorMode : public DemoMode {
public:
    [[nodiscard]]
    auto contentSize() const -> Sized override {
        return {1440.0, 650.0};
    }

    void draw(
        GraphicContext& gc,
        const Rectd& dirty_rect,
        const Sized& size
    ) override;

    [[nodiscard]]
    auto usesTextEditorView() const -> bool override {
        return true;
    }
};

} // namespace Grain
