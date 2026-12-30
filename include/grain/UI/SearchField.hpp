#pragma once

#include <grain/UI/TextField.hpp>

#include <cstdint>

namespace Grain {

class SearchField : public TextField {
  public:
    static constexpr const char* kStyleKey = "SearchField";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }
    SearchField();

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void layoutSizing() override;
    auto handleEvent(const Event& event) -> bool override;
    void setNumberMode(bool mode) override;
    void setPasswordMode(bool mode) override;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    [[nodiscard]] auto performAccessibilityAction(AccessibilityAction action) -> bool override;

    // Clear is an undoable edit and emits searchCleared after actual removal.
    // Cancel preserves text and emits searchCancelled only outside composition.
    // Nested search actions are rejected while another action is active.
    auto clear() -> bool;
    auto submit() -> bool;
    auto cancel() -> bool;

    // Defer owner teardown from callbacks; see docs/UIConventions.md.
    Grain::Events::Emitter<> searchSubmitted;
    Grain::Events::Emitter<> searchCleared;
    Grain::Events::Emitter<> searchCancelled;

  protected:
    [[nodiscard]] auto textContentRect(const Rectd& bounds) const -> Rectd override;
    void onFocusChanged(bool focused) override;
    void onInteractionCancelled() override;

    [[nodiscard]] auto searchButtonRect() const -> Rectd;
    [[nodiscard]] auto clearButtonRect() const -> Rectd;

  private:
    enum class Action : std::uint8_t { None, Submit, Clear, Cancel };

    class ActionGuard {
      public:
        ActionGuard(SearchField& field, Action action);
        ~ActionGuard();
        ActionGuard(const ActionGuard&) = delete;
        auto operator=(const ActionGuard&) -> ActionGuard& = delete;

      private:
        SearchField& field_;
        Action previous_;
    };

    [[nodiscard]] auto usesSearchBehavior() const -> bool;
    [[nodiscard]] auto clearButtonVisible() const -> bool;
    void resetAccessoryInteraction();

    Action active_action_ = Action::None;
    bool search_pressed_ = false;
    bool clear_pressed_ = false;
    bool clear_hovered_ = false;
};

} // namespace Grain
