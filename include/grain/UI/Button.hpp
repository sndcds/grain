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
    explicit Button(std::string title = {});

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;

    virtual void setTitle(std::string title);
    [[nodiscard]] auto title() const noexcept -> const std::string&;

    virtual void click();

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

    std::string title_;
    bool keyboard_pressed_ = false;
    std::uint32_t notification_batch_depth_ = 0;
    bool pending_title_notification_ = false;
    bool pending_accessibility_notification_ = false;
};

} // namespace Grain