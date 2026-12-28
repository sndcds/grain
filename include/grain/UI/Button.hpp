#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Geometry/Rect.hpp>
#include <grain/UI/Component.hpp>

#include <cstdint>
#include <functional>
#include <string>

namespace Grain {

class Button : public Component {
  public:
    explicit Button(std::string title = {}, bool selected = false);

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const override;

    virtual void setTitle(std::string title);
    [[nodiscard]] auto title() const noexcept -> const std::string&;

    virtual void click();

    virtual void setSelected(bool selected);
    [[nodiscard]] auto selected() const noexcept -> bool {
        return selected_;
    }

    void setPrimary(bool primary);
    [[nodiscard]] auto primary() const noexcept -> bool {
        return primary_;
    }

    // Compatibility aliases for the original default-button terminology.
    void setDefault(bool default_state) {
        setPrimary(default_state);
    }
    [[nodiscard]] auto isDefault() const noexcept -> bool {
        return primary();
    }

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    [[nodiscard]] auto performAccessibilityAction(AccessibilityAction action) -> bool override;

    auto handleEvent(const Event& event) -> bool override;
    void onFocusChanged(bool focused) override;

    void layoutSizing() override;

    // Defer owner teardown from activation callbacks; see docs/UIConventions.md.
    Grain::Events::Emitter<> clicked;
    Grain::Events::Emitter<> titleChanged;

  protected:
    // Shared by drawing and derived controls that reserve accessory geometry.
    [[nodiscard]] virtual auto titleContentRect(const Rectd& bounds) const -> Rectd;

    [[nodiscard]] auto currentColors() const -> const ControlStateStyle&;
    [[nodiscard]] auto focusIndicatorCornerRadius(const Rectd& bounds) const -> double override;

    // Called after the enabled check and before clicked observers. Derived
    // controls commit their activation state here.
    virtual void onClick();
    void onInteractionCancelled() override;

    // Model-control batches hold title/accessibility delivery until every
    // attached control has committed its new snapshot.
    void beginControlNotificationBatch() noexcept;
    auto endNotificationBatch() -> bool;
    void emitAccessibilityNotification();

  private:
    void deliverNotifications(bool title_changed, bool accessibility_changed);
    [[nodiscard]] auto cornerRadius(const Rectd& bounds) const -> double;
    // Resolves the current state through effectivePalette(); explicit style
    // colors that differ from the default button style remain local overrides.
    [[nodiscard]] auto paletteColorsForCurrentState() const -> ControlStateStyle;

    std::string title_;
    bool selected_ = false;
    bool primary_ = false;
    bool keyboard_pressed_ = false;
    std::uint32_t notification_batch_depth_ = 0;
    bool pending_title_notification_ = false;
    bool pending_accessibility_notification_ = false;
};

} // namespace Grain