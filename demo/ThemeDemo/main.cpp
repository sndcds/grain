// Window- and view-level theming demo.
//
// Two windows are created. The second window gets its own theme via
// Window::setThemeOverride. Inside each window, the root view holds two
// section views; the second section overrides the theme again via
// View::setThemeOverride, so four different theme scopes are visible:
//
//   window 1, section A: App theme
//   window 1, section B: dark view override
//   window 2, section A: window override (sepia)
//   window 2, section B: green view override on top of the window theme

#include <grain/Platform/App.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/TextField.hpp>
#include <grain/UI/Theme.hpp>
#include <grain/UI/View.hpp>

#include <string>

using namespace Grain;

namespace {

auto grow() -> LayoutSizingAxis {
    LayoutSizingAxis axis;
    axis.type = LayoutSizingType::Grow;
    axis.value = 1.0;
    return axis;
}

auto fixedHeight(double height) -> LayoutSizingAxis {
    LayoutSizingAxis axis;
    axis.type = LayoutSizingType::Fixed;
    axis.value = height;
    axis.min_value = height;
    axis.max_value = height;
    return axis;
}

// A section is a vertical stack filling the width: title label, a text
// field and a button. Label colors come from the effective theme's Label
// defaults, so each section shows its own theme scope.
auto addSection(View& parent, const std::string& title, const std::string& text) -> View& {
    auto& section = parent.addChild<View>();

    LayoutViewStyle style;
    style.direction = LayoutDirection::TopToBottom;
    style.element.child_gap = 8.0;
    style.element.padding = {12.0, 12.0, 12.0, 12.0};
    style.element.sizing.width = grow();
    style.element.sizing.height = grow();
    // Background follows the section's effective theme surface color.
    style.background = section.effectiveTheme()->palette.surfaceColor();
    section.setStyle(style);

    auto& label = section.addChild<Label>(title);
    auto label_style = label.style();
    label_style.element.sizing.width = grow();
    label.setStyle(label_style);

    auto& field = section.addChild<TextField>();
    field.setText(text.c_str());
    auto field_style = field.style();
    field_style.element.sizing.width = grow();
    field_style.element.sizing.height = fixedHeight(30.0);
    field.setStyle(field_style);

    auto& button = section.addChild<Button>("Action");
    auto button_style = button.style();
    button_style.element.sizing.width = grow();
    button.setStyle(button_style);

    return section;
}

auto makeRootView() -> std::unique_ptr<View> {
    auto root = std::make_unique<View>();
    LayoutViewStyle style;
    style.direction = LayoutDirection::TopToBottom;
    style.element.child_gap = 12.0;
    style.element.padding = {16.0, 16.0, 16.0, 16.0};
    style.element.sizing.width = grow();
    style.element.sizing.height = grow();
    style.background = App::backgroundColor();
    root->setStyle(style);
    return root;
}

// Dark scope used for the second section of the first window.
auto darkSectionTheme() -> Theme {
    Theme theme;
    theme.palette.surface = Color::fromHex("#1E1E2E");
    theme.palette.foreground = Color::fromHex("#E6E6F0");
    theme.palette.focus = Color::fromHex("#FF6B9D");
    theme.defaults<Label>().visual.normal.foreground = Color::fromHex("#E6E6F0");
    theme.defaults<Label>().visual.font.size = 13.0F;
    return theme;
}

// Sepia scope applied to the whole second window.
auto sepiaWindowTheme() -> Theme {
    Theme theme;
    theme.palette.background = Color::fromHex("#F5EBDD");
    theme.palette.surface = Color::fromHex("#FFF8EF");
    theme.palette.foreground = Color::fromHex("#4A3728");
    theme.palette.focus = Color::fromHex("#C2571B");
    theme.defaults<Label>().visual.normal.foreground = Color::fromHex("#4A3728");
    theme.defaults<Label>().visual.font.size = 14.0F;
    return theme;
}

// Green scope for the second section of the second window, merged on top
// of the window theme.
auto greenSectionTheme() -> Theme {
    Theme theme;
    theme.palette.surface = Color::fromHex("#E3F2E5");
    theme.palette.foreground = Color::fromHex("#1B5E20");
    theme.palette.focus = Color::fromHex("#2E7D32");
    theme.defaults<Label>().visual.normal.foreground = Color::fromHex("#1B5E20");
    theme.defaults<Label>().visual.font.size = 15.0F;
    return theme;
}

} // namespace

int main() {
    auto& app = App::instance();

    // App-wide theme: slightly larger label font as the global default.
    app.configure([](Theme& theme) {
        theme.defaults<Label>().visual.font.size = 13.0F;
    });

    // Window 1: default App theme, second section overrides to dark.
    auto* window1 = app.addWindow("theme-window-1", "Theme Demo - App theme", {0, 0, 420, 560});
    if (window1 == nullptr) {
        return 1;
    }
    window1->setRootView(makeRootView());
    {
        auto& root = window1->rootView();
        addSection(root, "Section A - App theme", "default scope");
        auto& section_b = addSection(root, "Section B - dark view theme", "view override");
        section_b.setThemeOverride(darkSectionTheme());
    }

    // Window 2: whole window uses the sepia theme, second section overrides
    // again to green.
    auto* window2 = app.addWindow("theme-window-2", "Theme Demo - window theme", {440, 0, 420, 560});
    if (window2 == nullptr) {
        return 1;
    }
    window2->setRootView(makeRootView());
    window2->setThemeOverride(sepiaWindowTheme());
    {
        auto& root = window2->rootView();
        LayoutViewStyle root_style = root.style();
        root_style.background = window2->rootView().effectiveTheme()->palette.backgroundColor();
        root.setStyle(root_style);
        addSection(root, "Section A - window theme", "window override");
        auto& section_b = addSection(root, "Section B - green view theme", "view on window");
        section_b.setThemeOverride(greenSectionTheme());
    }

    window1->updateLayout();
    window2->updateLayout();
    window1->show();
    window2->show();
    app.run();
    return 0;
}
