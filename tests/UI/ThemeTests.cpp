#include <grain/Platform/App.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/TextField.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/Knob.hpp>
#include <grain/UI/AngleDial.hpp>
#include <grain/UI/ProgressIndicator.hpp>
#include <grain/UI/GradientControl.hpp>
#include <grain/UI/BezierCurveControl.hpp>
#include <grain/UI/LevelCurveControl.hpp>
#include <grain/UI/ComboBox.hpp>
#include <grain/UI/PopUpButton.hpp>
#include <grain/UI/SearchField.hpp>
#include <grain/UI/SelectionModel.hpp>
#include <grain/UI/Theme.hpp>
#include <grain/UI/View.hpp>

#include <catch2/catch_test_macros.hpp>

using namespace Grain;

TEST_CASE("defaultTheme uses default palette", "[Theme]") {
    const auto theme = defaultTheme();
    CHECK(theme.palette == defaultUIPalette());
    CHECK(theme.component_defaults.empty());
}

TEST_CASE("mergeTheme merges palette and component defaults", "[Theme]") {
    auto base = defaultTheme();
    LayoutComponentStyle label_style;
    label_style.visual.font.size = 11.0F;
    base.component_defaults["Label"] = label_style;

    Theme override_theme;
    override_theme.palette.focus = Color{0.0F, 1.0F, 0.0F, 1.0F};
    LayoutComponentStyle button_style;
    button_style.visual.corner_radius = 9.0;
    override_theme.component_defaults["Button"] = button_style;

    const auto merged = mergeTheme(base, override_theme);
    CHECK(merged.palette.focus == Color{0.0F, 1.0F, 0.0F, 1.0F});
    CHECK(merged.palette.background == base.palette.background);
    CHECK(merged.component_defaults.at("Label").visual.font.size == 11.0F);
    CHECK(merged.component_defaults.at("Button").visual.corner_radius == 9.0);
}

TEST_CASE("App theme is shared and setTheme emits", "[Theme][App]") {
    auto& app = App::instance();
    const auto before = app.theme();
    CHECK(before != nullptr);
    CHECK(before->palette == defaultUIPalette());

    bool emitted = false;
    Events::Emitter<>::ScopedConnection connection =
        app.themeChanged.connect([&] { emitted = true; });

    auto next = *before;
    next.palette.focus = Color{1.0F, 0.0F, 0.0F, 1.0F};
    app.setTheme(makeSharedTheme(std::move(next)));

    CHECK(app.theme()->palette.focus == Color{1.0F, 0.0F, 0.0F, 1.0F});
    CHECK(app.palette().focus == Color{1.0F, 0.0F, 0.0F, 1.0F});
    CHECK(emitted);

    app.setTheme(before);
}

TEST_CASE("effectiveTheme resolves hierarchically and caches per element", "[Theme]") {
    View root;
    auto& view = root.addChild<View>();

    Theme override_theme;
    override_theme.palette.focus = Color{0.0F, 1.0F, 0.0F, 1.0F};
    view.setThemeOverride(override_theme);

    auto& button = view.addChild<Button>("OK");
    const auto effective = button.effectiveTheme();
    CHECK(effective->palette.focus == Color{0.0F, 1.0F, 0.0F, 1.0F});
    CHECK(effective->palette.background == App::instance().palette().background);
    CHECK(button.effectiveTheme() == effective); // cached, no recompute

    view.notifyThemeChanged();
    const auto after_notify = button.effectiveTheme();
    CHECK(after_notify->palette.focus == Color{0.0F, 1.0F, 0.0F, 1.0F});
}

TEST_CASE("component defaults are applied when added under a themed view", "[Theme]") {
    auto theme = defaultTheme();
    LayoutComponentStyle label_style;
    label_style.visual.font.size = 11.0F;
    label_style.visual.normal.foreground = Color::fromHex("#6B7280");
    theme.component_defaults["Label"] = label_style;

    View root;
    root.setThemeOverride(theme);
    auto& label = root.addChild<Label>("Name");
    CHECK(label.style().visual.font.size == 11.0F);
    CHECK(label.style().visual.normal.foreground == Color::fromHex("#6B7280"));
}

TEST_CASE("typed theme defaults and App::configure are concise", "[Theme][App]") {
    auto& app = App::instance();
    const auto before = app.theme();

    app.configure([](Theme& theme) {
        theme.palette.focus = Color{1.0F, 0.0F, 1.0F, 1.0F};
        theme.defaults<Label>().visual.font.size = 11.0F;
        theme.defaults<TextField>().visual.normal.border = theme.palette.borderColor();
    });

    CHECK(app.theme()->palette.focus == Color{1.0F, 0.0F, 1.0F, 1.0F});
    CHECK(app.theme()->defaults<Label>().visual.font.size == 11.0F);
    CHECK(app.theme()->defaults<TextField>().visual.normal.border ==
          app.theme()->palette.borderColor());

    app.setTheme(before);
}

TEST_CASE("view theme override isolates its subtree and App changes invalidate caches", "[Theme]") {
    auto& app = App::instance();
    const auto before = app.theme();
    const auto app_focus = before->palette.focus;
    const Color override_focus{0.0F, 1.0F, 0.0F, 1.0F};
    const Color next_focus{0.0F, 0.0F, 1.0F, 1.0F};

    View root;
    auto& themed = root.addChild<View>();
    auto& plain = root.addChild<View>();

    Theme override_theme;
    override_theme.palette.focus = override_focus;
    themed.setThemeOverride(override_theme);

    auto& themed_label = themed.addChild<Label>("A");
    auto& plain_label = plain.addChild<Label>("B");

    const auto themed_eff = themed_label.effectiveTheme();
    const auto plain_eff = plain_label.effectiveTheme();
    CHECK(themed_eff->palette.focus == override_focus);
    CHECK(plain_eff->palette.focus == app_focus);
    CHECK(themed_eff != plain_eff); // sibling subtree is isolated

    // App theme change: cached themes stay until notified (no work in draw),
    // then resolve to the new App theme while the view override still wins.
    auto next = *before;
    next.palette.focus = next_focus;
    app.setTheme(makeSharedTheme(std::move(next)));
    CHECK(plain_label.effectiveTheme() == plain_eff); // still cached

    root.notifyThemeChanged(); // what Window::notifyThemeChanged triggers
    CHECK(plain_label.effectiveTheme()->palette.focus == next_focus);
    CHECK(themed_label.effectiveTheme()->palette.focus == override_focus);

    app.setTheme(before);
}

TEST_CASE("all control components expose a typed style key", "[Theme]") {
    auto theme = defaultTheme();
    theme.defaults<Slider>().visual.font.size = 9.0F;
    theme.defaults<Knob>().visual.corner_radius = 4.0;
    theme.defaults<AngleDial>().visual.corner_radius = 6.0;
    theme.defaults<ProgressIndicator>().visual.font.size = 8.0F;
    theme.defaults<GradientControl>().visual.corner_radius = 3.0;
    theme.defaults<BezierCurveControl>().visual.corner_radius = 5.0;
    theme.defaults<LevelCurveControl>().visual.corner_radius = 7.0;
    theme.defaults<ComboBox>().visual.font.size = 10.0F;
    theme.defaults<PopUpButton>().visual.corner_radius = 8.0;
    theme.defaults<SearchField>().visual.font.size = 12.0F;

    CHECK(theme.component_defaults.size() == 10);
    CHECK(theme.defaults<Slider>().visual.font.size == 9.0F);
    CHECK(theme.defaults<SearchField>().visual.font.size == 12.0F);

    View root;
    root.setThemeOverride(theme);
    auto& slider = root.addChild<Slider>();
    CHECK(slider.style().visual.font.size == 9.0F);
    SelectionModel model;
    auto& combo = root.addChild<ComboBox>(model);
    CHECK(combo.style().visual.font.size == 10.0F); // ComboBox key, not TextField key
}

TEST_CASE("palette roles recolor components without per-component defaults", "[Theme]") {
    Theme dark;
    dark.palette.surface = Color::fromHex("#1E1E2E");
    dark.palette.foreground = Color::fromHex("#E6E6F0");
    dark.palette.fill = Color::fromHex("#2A2A40");
    dark.palette.focus = Color::fromHex("#FF6B9D");

    View root;
    root.setThemeOverride(dark);
    auto& label = root.addChild<Label>("Title");
    auto& button = root.addChild<Button>("OK");

    // No component_defaults entries: colors come from palette roles.
    CHECK(label.style().visual.normal.foreground == Color::fromHex("#E6E6F0"));
    CHECK(button.style().visual.normal.background == Color::fromHex("#2A2A40"));
    CHECK(button.style().visual.normal.foreground == Color::fromHex("#E6E6F0"));
    CHECK(button.style().element.focus.color == Color::fromHex("#FF6B9D"));
}

TEST_CASE("explicit component defaults win over palette roles", "[Theme]") {
    Theme theme;
    theme.palette.foreground = Color::fromHex("#E6E6F0");
    LayoutComponentStyle label_style;
    label_style.visual.normal.foreground = Color::fromHex("#6B7280");
    theme.component_defaults["Label"] = label_style;

    View root;
    root.setThemeOverride(theme);
    auto& label = root.addChild<Label>("Name");
    CHECK(label.style().visual.normal.foreground == Color::fromHex("#6B7280"));
}

TEST_CASE("built-in theme presets define full palettes", "[Theme]") {
    const Theme dark = darkTheme();
    const Theme sepia = sepiaTheme();
    const Theme forest = forestTheme();
    for (const Theme* t : {&dark, &sepia, &forest}) {
        CHECK(t->palette.background.has_value());
        CHECK(t->palette.surface.has_value());
        CHECK(t->palette.foreground.has_value());
        CHECK(t->palette.foreground_selected.has_value());
        CHECK(t->palette.muted.has_value());
        CHECK(t->palette.border.has_value());
        CHECK(t->palette.focus.has_value());
        CHECK(t->palette.accent.has_value());
        CHECK(t->palette.track.has_value());
        CHECK(t->palette.fill.has_value());
        CHECK(t->palette.fill_hover.has_value());
        CHECK(t->palette.fill_pressed.has_value());
        CHECK(t->palette.fill_selected.has_value());
        CHECK(t->palette.fill_disabled.has_value());
        CHECK(t->palette.danger.has_value());
        CHECK(t->palette.label_font.has_value());
        CHECK(t->component_defaults.empty());
    }
    CHECK(dark.palette.surface != sepia.palette.surface);
    CHECK(sepia.palette.surface != forest.palette.surface);
}
