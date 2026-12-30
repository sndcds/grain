#pragma once

#include <grain/UI/ToggleComponent.hpp>

#include <memory>

namespace Grain {

// Radio buttons in the same parent View form one group. Selecting one clears
// its checked siblings after all group states are committed. Nested selections
// are deferred until the current notification batch completes.
class RadioButton : public ToggleComponent {
  public:
    static constexpr const char* kStyleKey = "RadioButton";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }
    explicit RadioButton(std::string title = {});

    void setChecked(bool checked_value) override;
    void click() override;
    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    void drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const override;

  protected:
    void onClick() override;
    void drawIndicator(GraphicContext& gc, const Rectd& rect,
                       const ControlStateStyle& colors) override;

  private:
    struct GroupOperation;
    static void enqueueChecked(RadioButton& button, bool checked);
    static void enqueueClick(RadioButton& button);

    std::shared_ptr<const void> lifetime_token_ = std::make_shared<int>(0);
};

} // namespace Grain
