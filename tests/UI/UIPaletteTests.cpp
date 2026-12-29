#include <grain/Platform/App.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/UIPalette.hpp>
#include <grain/UI/View.hpp>

#include <catch2/catch_test_macros.hpp>

#include <optional>

using namespace Grain;

namespace {
class PaletteProbe final : public Component {
  public:
    int palette_calls = 0;
    UIPalette last_palette{};
    void onPaletteChanged(const UIPalette& palette) override {
        ++palette_calls;
        last_palette = palette;
        Component::onPaletteChanged(palette);
    }
};
} // namespace

TEST_CASE("UIPalette default defines all roles and hex parsing works", "[UIPalette]") {
    const auto palette = defaultUIPalette();
    CHECK(palette.background.has_value());
    CHECK(palette.surface.has_value());
    CHECK(palette.foreground.has_value());
    CHECK(palette.foreground_selected.has_value());
    CHECK(palette.muted.has_value());
    CHECK(palette.border.has_value());
    CHECK(palette.focus.has_value());
    CHECK(palette.accent.has_value());
    CHECK(palette.track.has_value());
    CHECK(palette.fill.has_value());
    CHECK(palette.fill_hover.has_value());
    CHECK(palette.fill_pressed.has_value());
    CHECK(palette.fill_selected.has_value());
    CHECK(palette.fill_disabled.has_value());
    CHECK(palette.danger.has_value());
    CHECK(palette.label_font.has_value());
    CHECK(palette.button_font.has_value());
    CHECK(Color::fromHex("#FFF") == Color::white());
    CHECK(Color::fromHex("#FF000080").alpha == 128.0F / 255.0F);
}

TEST_CASE("UIPalette merges partial overrides with nearest value winning", "[UIPalette]") {
    auto base = defaultUIPalette();
    UIPalette override_palette;
    override_palette.focus = Color{0.0F, 1.0F, 0.0F, 1.0F};
    override_palette.button_font = FontStyle{"TestButton", 22.0F, true, false};

    const auto merged = mergeUIPalette(base, override_palette);
    CHECK(merged.focus == Color{0.0F, 1.0F, 0.0F, 1.0F});
    CHECK(merged.button_font == FontStyle{"TestButton", 22.0F, true, false});
    CHECK(merged.surface == base.surface);
    CHECK(merged.label_font == base.label_font);

    UIPalette second;
    second.focus = Color{0.0F, 0.0F, 1.0F, 1.0F};
    const auto remerged = mergeUIPalette(merged, second);
    CHECK(remerged.focus == Color{0.0F, 0.0F, 1.0F, 1.0F});
    CHECK(remerged.button_font == merged.button_font);
}

TEST_CASE("UIPalette App palette is authoritative and lower overrides are ignored", "[UIPalette][View]") {
    const auto saved_app_palette = App::instance().palette();
    auto app_palette = defaultUIPalette();
    app_palette.accent = Color{0.1F, 0.9F, 0.2F, 1.0F};
    app_palette.label_font = FontStyle{"AppLabel", 30.0F, false, true};
    App::instance().setPalette(app_palette);

    View root;
    auto& child = root.addChild<View>();
    auto& probe = child.addChild<PaletteProbe>();

    UIPalette view_override;
    view_override.accent = Color{0.9F, 0.1F, 0.8F, 1.0F};
    view_override.label_font = FontStyle{"ViewLabel", 22.0F, true, false};
    root.setPaletteOverride(view_override);

    UIPalette component_override;
    component_override.accent = Color{1.0F, 0.0F, 0.0F, 1.0F};
    component_override.label_font = FontStyle{"ComponentLabel", 12.0F, false, false};
    probe.setPaletteOverride(component_override);

    const auto effective = probe.effectivePalette();
    CHECK(effective.accent == app_palette.accent);
    CHECK(effective.label_font == app_palette.label_font);
    CHECK(effective.focus == app_palette.focus);
    CHECK(child.effectivePalette().accent == app_palette.accent);
    CHECK(root.effectivePalette().label_font == app_palette.label_font);

    App::instance().setPalette(saved_app_palette);
}

TEST_CASE("UIPalette semantic accessors resolve override, default, and hard fallback", "[UIPalette]") {
    const auto defaults = defaultUIPalette();

    UIPalette empty;
    CHECK(empty.backgroundColor() == defaults.backgroundColor());
    CHECK(empty.surfaceColor() == defaults.surfaceColor());
    CHECK(empty.foregroundColor() == defaults.foregroundColor());
    CHECK(empty.foregroundSelectedColor() == defaults.foregroundSelectedColor());
    CHECK(empty.mutedColor() == defaults.mutedColor());
    CHECK(empty.borderColor() == defaults.borderColor());
    CHECK(empty.focusColor() == defaults.focusColor());
    CHECK(empty.accentColor() == defaults.accentColor());
    CHECK(empty.trackColor() == defaults.trackColor());
    CHECK(empty.fillColor() == defaults.fillColor());
    CHECK(empty.fillHoverColor() == defaults.fillHoverColor());
    CHECK(empty.fillPressedColor() == defaults.fillPressedColor());
    CHECK(empty.fillSelectedColor() == defaults.fillSelectedColor());
    CHECK(empty.fillDisabledColor() == defaults.fillDisabledColor());
    CHECK(empty.dangerColor() == defaults.dangerColor());

    UIPalette override_palette;
    override_palette.focus = Color{0.0F, 1.0F, 0.0F, 1.0F};
    override_palette.border = Color{0.1F, 0.2F, 0.3F, 1.0F};
    CHECK(override_palette.focusColor() == Color{0.0F, 1.0F, 0.0F, 1.0F});
    CHECK(override_palette.borderColor() == Color{0.1F, 0.2F, 0.3F, 1.0F});
    CHECK(override_palette.backgroundColor() == defaults.backgroundColor());

    CHECK(UIPalette::colorOr(std::nullopt, Color{1.0F, 0.0F, 0.0F, 1.0F}) == Color{1.0F, 0.0F, 0.0F, 1.0F});
    CHECK(UIPalette::colorOr(Color{0.0F, 0.0F, 1.0F, 1.0F}, Color{1.0F, 0.0F, 0.0F, 1.0F}) ==
          Color{0.0F, 0.0F, 1.0F, 1.0F});
    CHECK(UIPalette::fontOr(std::nullopt, FontStyle{"F", 9.0F, false, false}) ==
          FontStyle{"F", 9.0F, false, false});
}
