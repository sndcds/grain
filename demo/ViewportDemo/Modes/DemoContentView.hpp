#pragma once

#include <grain/UI/View.hpp>
#include <grain/UI/TextEditorView.hpp>
#include <grain/UI/Viewport.hpp>

#include "DemoMode.hpp"

#include <memory>

namespace Grain {

class DemoContentView : public View {
public:
    DemoContentView();

    void setViewport(Viewport* viewport);
    void setMode(std::unique_ptr<DemoMode> mode);

    [[nodiscard]]
    auto contentSize() const -> Sized;

    void drawContent(
        GraphicContext& gc,
        const Rectd& dirty_rect
    ) override;

    void onMouseEvent(const Event& event) override;

private:
    std::unique_ptr<DemoMode> mode_;
    TextEditorView* text_editor_view_ = nullptr;
    Viewport* viewport_ = nullptr;
};

} // namespace Grain
