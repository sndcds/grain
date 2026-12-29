#pragma once

#include <grain/UI/Button.hpp>

namespace Grain {

// Shared indicator geometry, drawing, and checked state for checkable Buttons.
// Derived classes define the indicator appearance, role, and onClick policy.
class ToggleComponent : public Button {
  public:
    explicit ToggleComponent(std::string title = {});

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;

    auto drawState(bool selected) const -> DrawState override;

    void layoutSizing() override;

    virtual void setChecked(bool checked);
    [[nodiscard]] auto checked() const noexcept -> bool {
        return checked_;
    }

    void setIndicatorSize(double size);
    [[nodiscard]] auto indicatorSize() const noexcept -> double {
        return indicator_size_;
    }
    void setIndicatorGap(double gap);
    [[nodiscard]] auto indicatorGap() const noexcept -> double {
        return indicator_gap_;
    }

    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;

    // Defer owner teardown from callbacks; see docs/UIConventions.md.
    Grain::Events::Emitter<bool> checkedChanged;

  protected:
    void onClick() override = 0;
    virtual void drawIndicator(GraphicContext& gc, const Rectd& rect,
                               const ControlStateStyle& colors) = 0;

    [[nodiscard]] auto indicatorRect() const -> Rectd;
    [[nodiscard]] auto textRect() const -> Rectd;

    // Group implementations can commit several states before emitting any
    // notifications. Both methods require the main-thread UI contract.
    auto updateCheckedState(bool checked) -> bool;
    void emitCheckedChanged(bool checked);

  private:
    bool checked_ = false;
    double indicator_size_ = 16.0;
    double indicator_gap_ = 8.0;
};

} // namespace Grain
