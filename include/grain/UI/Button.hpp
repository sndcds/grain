#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Geometry/Rect.hpp>
#include <grain/UI/Component.hpp>
#include <grain/UI/IconRenderer.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace Grain {

class Button : public Component {
  public:
    static constexpr const char* kStyleKey = "Button";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }
    explicit Button(std::string title = {}, bool selected = false);

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    void drawFocusIndicator(GraphicContext& gc, const Rectd& bounds) const override;

    virtual void setTitle(std::string title);
    [[nodiscard]] auto title() const noexcept -> const std::string&;

    //--------------------------------------------------------------------------
    //  Icon
    //--------------------------------------------------------------------------

    // Loads an SVG icon from a file and shows it to the left of the title.
    [[nodiscard]] auto setIconFile(const std::filesystem::path& file_path) -> bool;
    // Loads an SVG icon from an XML string.
    [[nodiscard]] auto setIconString(std::string_view xml_text) -> bool;
    // Clears the icon.
    void clearIcon();
    [[nodiscard]] auto hasIcon() const noexcept -> bool { return icon_.isValid(); }

    // Icon size as a fraction of the button height (0.0–1.0), default 0.6.
    void setIconScale(double scale) noexcept;
    [[nodiscard]] auto iconScale() const noexcept -> double { return icon_scale_; }

    // Explicit icon size in points. When > 0, overrides iconScale.
    void setIconSize(double size) noexcept;
    [[nodiscard]] auto iconSize() const noexcept -> double { return icon_size_; }

    // Gap between the icon and the title in points. When set to -1 (default),
    // the gap is derived automatically from the icon height and font size.
    void setIconGap(double gap) noexcept;
    [[nodiscard]] auto iconGap() const noexcept -> double { return icon_gap_; }
    // Effective gap: the explicit value, or derived from icon height + font size.
    [[nodiscard]] auto effectiveIconGap() const noexcept -> double;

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
    Grain::Events::Emitter<> iconChanged;

  protected:
    // Shared by drawing and derived controls that reserve accessory geometry.
    // When an icon is set, the icon occupies the left portion and the title
    // gets the remaining space.
    [[nodiscard]] virtual auto titleContentRect(const Rectd& bounds) const -> Rectd;
    // Rectangle for the icon within the button bounds, or empty if no icon.
    [[nodiscard]] auto iconContentRect(const Rectd& bounds) const -> Rectd;
    // Computes {icon_rect, title_rect} with icon left + text right as a group,
    // positioned within the padded content area per the text alignment.
    [[nodiscard]] auto groupContentRects(const Rectd& bounds) const
        -> std::pair<Rectd, Rectd>;

    [[nodiscard]] auto currentColors() const -> const ControlStateStyle&;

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
    // Resolves the current state through effectivePalette(); explicit style
    // colors that differ from the default button style remain local overrides.
    [[nodiscard]] auto paletteColorsForCurrentState() const -> ControlStateStyle;

    std::string title_;
    IconRenderer icon_;
    double icon_scale_ = 0.6;
    double icon_size_ = 0.0;  // > 0 = explicit size in points, overrides icon_scale_
    double icon_gap_ = -1.0;  // -1 = auto-derive from icon height + font size
    bool selected_ = false;
    bool primary_ = false;
    bool keyboard_pressed_ = false;
    std::uint32_t notification_batch_depth_ = 0;
    bool pending_title_notification_ = false;
    bool pending_accessibility_notification_ = false;
};

} // namespace Grain