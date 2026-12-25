#pragma once

#include <grain/UI/ToggleComponent.hpp>

namespace Grain {

class CheckBox : public ToggleComponent {
  public:
    explicit CheckBox(std::string title = {});

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;

  protected:
    void onClick() override;
    void drawIndicator(GraphicContext& gc, const Rectd& rect,
                       const ControlStateStyle& colors) override;
};

} // namespace Grain
