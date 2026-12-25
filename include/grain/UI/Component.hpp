#pragma once

#include <grain/UI/UIElement.hpp>

#include <grain/Geometry/Rect.hpp>
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Input/Event.hpp>

#include "LayoutStyle.hpp"

#include <cstdint>
#include <memory>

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
        return can_get_focus_ && enabled_ && visible_;
    }
    void setCanGetFocus(bool can_get_focus);

    virtual void onFocusChanged(bool focused) {
        (void)focused;
    }

    [[nodiscard]] auto focused() const -> bool override {
        return focused_;
    }

    void setFocused(bool focused) override;

    [[nodiscard]] auto pressed() const -> bool {
        return pressed_;
    }

    void setPressed(bool pressed);

    [[nodiscard]] auto visible() const -> bool override {
        return visible_;
    }

    // Visibility affects drawing and interaction, not layout space.
    virtual void setVisible(bool visible);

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
    virtual void markMutationCommitted() noexcept {}
    [[nodiscard]] virtual auto mutationGeneration() const noexcept -> std::uint64_t {
        return 0;
    }

    void invalidate();
    void invalidateLayout();
    void cancelInteraction();
    virtual void onInteractionCancelled();

    [[nodiscard]] virtual auto visualStyleAffectsLayout(const LayoutComponentStyle& previous,
                                                        const LayoutComponentStyle& next) const
        -> bool;
    virtual void onStyleChanged(const LayoutComponentStyle& previous);

    friend class View;

    LayoutComponentStyle style_{};

    // Interactive components join the Tab chain unless they explicitly opt out.
    bool can_get_focus_ = true;
    bool enabled_ = true;
    bool hovered_ = false;
    bool focused_ = false;
    bool pressed_ = false;
    bool visible_ = true;
    bool editable_ = false;
    bool number_mode_ = false;

  private:
    mutable std::shared_ptr<const Font> font_;
};

} // namespace Grain
