#pragma once

#include <grain/UI/Theme.hpp>
#include <grain/UI/UIElement.hpp>

#include <grain/Geometry/Rect.hpp>
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Input/Event.hpp>

#include "LayoutStyle.hpp"

#include <cstdint>
#include <memory>
#include <optional>

namespace Grain {

class View;
struct LayoutComponentStyle;

class Component : public UIElement {
  public:
    explicit Component(View* view = nullptr);

    ~Component() override = default;

    Component(const Component&) = delete;
    auto operator=(const Component&) -> Component& = delete;
    Component(Component&&) = delete;
    auto operator=(Component&&) -> Component& = delete;

    [[nodiscard]] auto asComponent() noexcept -> Component* override {
        return this;
    }

    [[nodiscard]] auto asComponent() const noexcept -> const Component* override {
        return this;
    }

    [[nodiscard]] auto bounds() const -> const Rectd& override {
        return layout_result_.bounds;
    }

    [[nodiscard]] auto preferredSize() const -> const Sized& {
        return layout_result_.preferred_size;
    }

    [[nodiscard]] virtual auto contains(const Vec2d& pos) const -> bool;

    [[nodiscard]] auto enabled() const -> bool;
    virtual void setEnabled(bool enabled);

    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;

    [[nodiscard]] auto hovered() const -> bool {
        return hovered_;
    }
    void setHovered(bool hovered);

    [[nodiscard]] auto canGetFocus() const -> bool override {
        return UIElement::canGetFocus() && enabled_;
    }
    void setCanGetFocus(bool can_get_focus) override;

    void onFocusChanged(bool focused) override {
        (void)focused;
    }

    void setFocused(bool focused) override;

    [[nodiscard]] auto pressed() const -> bool {
        return pressed_;
    }

    void setPressed(bool pressed);

    // Visibility affects drawing and interaction, not layout space.
    void setVisible(bool visible) override;

    [[nodiscard]] auto editable() const -> bool {
        return editable_;
    }

    virtual void setEditable(bool editable);

    [[nodiscard]] auto numberMode() const -> bool {
        return number_mode_;
    }

    virtual void setNumberMode(bool number_mode);

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;

    void layoutSizing() override;
    void layoutPreferredSizing() override;
    void layoutGrow() override;
    auto layoutPositioning(const Rectd& bounds) -> LayoutResult& override;

    // Layout-affecting changes invalidate layout. Visual-only and focus changes
    // request redraw without a layout pass. Fonts are shared through FontCache.
    void setStyle(const LayoutComponentStyle& style);
    void setFontStyle(const FontStyle& font_style);

    // Key used to look up this component's default style in Theme::component_defaults.
    [[nodiscard]] virtual auto styleKey() const -> std::string {
        return "Component";
    }
    // Applies matching component defaults from a theme scope. Called when the
    // component is added under a View/Window; local style overrides still win.
    void applyThemeDefaults(const Theme& theme);

    // Optional component-local palette override. Ignored while the App
    // palette is authoritative: effectivePalette() returns the App palette.
    [[nodiscard]] auto paletteOverride() const -> std::optional<UIPalette> override {
        return palette_override_;
    }
    void setPaletteOverride(std::optional<UIPalette> palette);
    void onPaletteChanged(const UIPalette& palette) override;

    [[nodiscard]] auto style() const -> const LayoutComponentStyle& {
        return style_;
    }

    [[nodiscard]] auto fontStyle() const noexcept -> const FontStyle& {
        return style_.visual.font;
    }

    [[nodiscard]] auto font() const -> const std::shared_ptr<const Font>&;

    auto element() const -> LayoutElementStyle override {
        return style_.element;
    }

    virtual auto handleEvent(const Event& event) -> bool {
        (void)event;
        return false;
    }

    Grain::Events::Emitter<bool> enabledChanged;
    Grain::Events::Emitter<bool> editableChanged;
    Grain::Events::Emitter<bool> numberModeChanged;

  protected:
    void onCanGetFocusChanged(bool can_get_focus) override;
    void onVisibleChanged(bool visible) override;
    void markMutationCommitted() noexcept override {}
    [[nodiscard]] virtual auto mutationGeneration() const noexcept -> std::uint64_t {
        return 0;
    }

    void invalidate() override;
    void invalidateLayout();
    void cancelInteraction();
    virtual void onInteractionCancelled();

    [[nodiscard]] virtual auto visualStyleAffectsLayout(const LayoutComponentStyle& previous,
                                                        const LayoutComponentStyle& next) const
        -> bool;
    virtual void onStyleChanged(const LayoutComponentStyle& previous);

    friend class View;

    LayoutComponentStyle style_{};
    std::optional<UIPalette> palette_override_;

    bool enabled_ = true;
    bool hovered_ = false;
    bool pressed_ = false;
    bool editable_ = false;
    bool number_mode_ = false;

  private:
    mutable std::shared_ptr<const Font> font_;
};

} // namespace Grain
