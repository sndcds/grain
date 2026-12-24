#pragma once

#include <grain/UI/TextEditorView.hpp>
#include <grain/UI/View.hpp>

#include "DemoMode.hpp"

#include <memory>

namespace Grain {

class DemoContentView : public View {
  public:
    DemoContentView();

    void setMode(std::unique_ptr<DemoMode> mode);

    [[nodiscard]] auto contentSize() const -> Sized;

    void drawContent(GraphicContext& gc, const Rectd& dirty_rect) override;

    auto onMouseEvent(const Event& event) -> bool override;

  protected:
    void onInteractionCancelled() override;

  private:
    std::unique_ptr<DemoMode> mode_;
    TextEditorView* text_editor_view_ = nullptr;
};

} // namespace Grain