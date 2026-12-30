#pragma once

#include <grain/Events/Emitter.hpp>
#include <grain/Graphics/Gradient.hpp>
#include <grain/UI/Component.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace Grain {

class MenuPopup;

// An interactive gradient bar with selectable and draggable color stops.
// Click the stop strip to insert a stop, Shift-click to toggle selection, and
// drag selected stops horizontally. Right-click opens the editing menu.
class GradientControl : public Component {
  public:
    static constexpr const char* kStyleKey = "GradientControl";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }
    enum class MenuAction : std::uint64_t {
        Reset = 1,
        SelectAll,
        RevertSelection,
        SelectEachSecond,
        Distribute,
        Stretch,
        Flip,
        DeleteSelected,
        SingleColor,
        TwoColors,
    };

    GradientControl();
    ~GradientControl() override;

    GradientControl(const GradientControl&) = delete;
    auto operator=(const GradientControl&) -> GradientControl& = delete;

    void prepareForDestruction() override;
    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void layoutSizing() override;
    auto handleEvent(const Event& event) -> bool override;

    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    [[nodiscard]] auto performAccessibilityAction(AccessibilityAction action) -> bool override;

    // The mutable accessor retains the old model-level escape hatch. Direct
    // model edits do not emit control notifications; use the editing methods
    // below when observers must be notified.
    [[nodiscard]] auto gradient() noexcept -> Gradient* {
        return &gradient_;
    }
    [[nodiscard]] auto gradient() const noexcept -> const Gradient* {
        return &gradient_;
    }

    // Returns true only when renderable content or selection changes.
    // Equivalent replacements return false without copying or notifying.
    auto setGradient(const Gradient& gradient) -> bool;
    auto resetGradient() -> bool;

    auto selectAllStops() -> bool;
    auto revertStopSelection() -> bool;
    auto selectEachSecondStop() -> bool;
    auto distributeSelectedStops() -> bool;
    auto stretchStops() -> bool;
    auto flipStops() -> bool;
    auto removeSelectedStops() -> bool;
    auto setSelectedStopsTwoColored(bool two_colored) -> bool;
    auto setSelectedColor(const Color& color, std::int32_t part = 0) -> bool;
    auto setSelectedStepCount(std::int32_t step_count) -> bool;
    auto performMenuAction(MenuAction action) -> bool;

    // Geometry is expressed in the component's parent coordinate space.
    [[nodiscard]] auto gradientRect() const -> Rectd;
    [[nodiscard]] auto spotsRect() const -> Rectd;
    [[nodiscard]] auto stopRect(std::int32_t index) const -> Rectd;
    [[nodiscard]] auto stopIndexAtPos(const Vec2d& pos) const -> std::int32_t;
    [[nodiscard]] auto viewPosToX(float pos) const -> double;
    [[nodiscard]] auto viewXToPos(double x) const -> double;

    [[nodiscard]] auto spotIconWidth() const -> double {
        return kSpotIconWidth;
    }
    [[nodiscard]] auto spotIconHeight() const -> double {
        return kSpotIconHeight;
    }
    [[nodiscard]] auto activeStopIndex() const -> std::int32_t {
        return gradient_.firstSelectedStopIndex();
    }

    auto showContextMenu(const Vec2d& pos) -> bool;

    Grain::Events::Emitter<> gradientChanged;
    Grain::Events::Emitter<> selectionChanged;

  private:
    static constexpr double kSpotIconWidth = 14.0;
    static constexpr double kSpotIconHeight = 20.0;
    static constexpr double kSideInset = kSpotIconWidth * 0.5 + 1.0;
    static constexpr double kStopStripHeight = kSpotIconHeight + 1.0;

    [[nodiscard]] auto contentBounds() const -> Rectd;
    [[nodiscard]] auto sortedStops(const Gradient& gradient) const
        -> std::vector<const GradientStop*>;
    [[nodiscard]] auto gradientContentEquals(const Gradient& other) const -> bool;
    [[nodiscard]] auto selectionEquals(const Gradient& other) const -> bool;
    [[nodiscard]] auto selectionState() const -> std::vector<bool>;
    auto commitSelectionChange(const std::vector<bool>& previous) -> bool;
    auto commitGradientChange() -> bool;

    void drawStop(GraphicContext& gc, std::int32_t index);
    void drawGradientBar(GraphicContext& gc, const Rectd& rect);

    void onInteractionCancelled() override;
    void clearInteraction(bool emit_change = true);

    Gradient gradient_;
    std::unique_ptr<MenuPopup> context_menu_;

    bool interaction_active_ = false;
    bool drag_started_ = false;
    double drag_start_x_ = 0.0;
    std::uint64_t interaction_serial_ = 0;
};

} // namespace Grain
