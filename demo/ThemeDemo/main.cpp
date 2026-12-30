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
#include <grain/UI/AngleDial.hpp>
#include <grain/Geometry/BezierValueCurve.hpp>
#include <grain/Math/Mat4.hpp>
#include <grain/Raster/Camera.hpp>
#include <grain/Raster/Mesh.hpp>
#include <grain/Raster/Scene.hpp>
#include <grain/Raster/SceneView.hpp>
#include <grain/UI/BezierCurveControl.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/CheckBox.hpp>
#include <grain/UI/ContainerView.hpp>
#include <grain/UI/ComboBox.hpp>
#include <grain/UI/Knob.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/LevelCurveControl.hpp>
#include <grain/UI/PopUpButton.hpp>
#include <grain/UI/ProgressIndicator.hpp>
#include <grain/UI/RadioButton.hpp>
#include <grain/UI/SearchField.hpp>
#include <grain/UI/SelectionModel.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/TextEditor.hpp>
#include <grain/UI/TextField.hpp>
#include <grain/UI/Theme.hpp>
#include <grain/UI/Toggle.hpp>
#include <grain/UI/View.hpp>

#include <memory>
#include <vector>
#include <cstdint>
#include <array>
#include <optional>
#include <utility>
#include <string>
#include <utility>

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


// A single colored cube rendered by the Metal-backed SceneView.
auto makeCubeScene() -> Raster::Scene {
    std::vector<Vec3f> positions;
    std::vector<Vec3f> normals;
    std::vector<std::uint32_t> indices;

    const auto add_face = [&](const Vec3f& normal, const std::array<Vec3f, 4>& corners) {
        const auto base = static_cast<std::uint32_t>(positions.size());
        for (const Vec3f& corner : corners) {
            positions.push_back(corner);
            normals.push_back(normal);
        }
        indices.insert(indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    };
    add_face({0.0F, 0.0F, -1.0F}, {{{-0.5F, -0.5F, -0.5F}, {-0.5F, 0.5F, -0.5F}, {0.5F, 0.5F, -0.5F}, {0.5F, -0.5F, -0.5F}}});
    add_face({0.0F, 0.0F, 1.0F}, {{{-0.5F, -0.5F, 0.5F}, {0.5F, -0.5F, 0.5F}, {0.5F, 0.5F, 0.5F}, {-0.5F, 0.5F, 0.5F}}});
    add_face({-1.0F, 0.0F, 0.0F}, {{{-0.5F, -0.5F, -0.5F}, {-0.5F, -0.5F, 0.5F}, {-0.5F, 0.5F, 0.5F}, {-0.5F, 0.5F, -0.5F}}});
    add_face({1.0F, 0.0F, 0.0F}, {{{0.5F, -0.5F, -0.5F}, {0.5F, 0.5F, -0.5F}, {0.5F, 0.5F, 0.5F}, {0.5F, -0.5F, 0.5F}}});
    add_face({0.0F, -1.0F, 0.0F}, {{{-0.5F, -0.5F, -0.5F}, {0.5F, -0.5F, -0.5F}, {0.5F, -0.5F, 0.5F}, {-0.5F, -0.5F, 0.5F}}});
    add_face({0.0F, 1.0F, 0.0F}, {{{-0.5F, 0.5F, -0.5F}, {-0.5F, 0.5F, 0.5F}, {0.5F, 0.5F, 0.5F}, {0.5F, 0.5F, -0.5F}}});

    auto cube = std::make_shared<Raster::Mesh>(
        std::move(positions), std::move(indices), std::move(normals));

    Raster::Scene scene;
    Raster::MeshInstance instance;
    instance.mesh = cube;
    instance.model = Mat4f::rotationYDegrees(25.0F) * Mat4f::rotationXDegrees(-10.0F);
    instance.baseColor = {0.95F, 0.35F, 0.12F, 1.0F};
    scene.add(instance);
    return scene;
}

auto makeSceneCamera() -> Raster::Camera {
    Raster::Camera camera;
    camera.eye = {1.4F, 1.0F, -3.0F};
    camera.target = {0.0F, 0.0F, 0.0F};
    camera.up = {0.0F, 1.0F, 0.0F};
    camera.verticalFov = 1.0472F;
    camera.nearPlane = 0.01F;
    camera.farPlane = 100.0F;
    return camera;
}

// A section is a themed View whose content scrolls vertically inside a
// ContainerView: a title label, a text field and all remaining control
// types. The theme override must be set before children are added, because
// component defaults are applied from the effective theme when a child is
// added. Controls therefore show the section's own theme scope.
auto addSection(View& parent, const std::string& title, const std::string& text,
                std::optional<Theme> override_theme = std::nullopt) -> View& {
    auto& section = parent.addChild<View>();
    if (override_theme.has_value()) {
        section.setThemeOverride(std::move(override_theme));
    }

    LayoutViewStyle style;
    style.direction = LayoutDirection::TopToBottom;
    style.element.child_gap = 8.0;
    style.element.padding = {12.0, 12.0, 12.0, 12.0};
    style.element.sizing.width = grow();
    // Background follows the section's effective theme surface color.
    style.background = section.effectiveTheme()->palette.surfaceColor();
    section.setStyle(style);

    auto& label = section.addChild<Label>(title);
    auto label_style = label.style();
    label_style.element.sizing.width = grow();
    label_style.visual.font.size = 13.0F;
    label.setStyle(label_style);

    auto& field = section.addChild<TextField>();
    field.setText(text.c_str());
    auto field_style = field.style();
    field_style.element.sizing.width = grow();
    field_style.element.sizing.height = fixedHeight(30.0);
    field.setStyle(field_style);

    // All remaining control types, so each theme scope shows every
    // component recolored by the palette roles.
    static SelectionModel combo_model;
    static SelectionModel popup_model;

    auto fullWidth = [](auto& element) {
        auto element_style = element.style();
        element_style.element.sizing.width = grow();
        element.setStyle(element_style);
    };

    auto& search = section.addChild<SearchField>();
    search.setText("Search...");
    fullWidth(search);

    auto& button = section.addChild<Button>("Action");
    fullWidth(button);

    auto& popup = section.addChild<PopUpButton>(popup_model, "Choose...");
    fullWidth(popup);

    auto& combo = section.addChild<ComboBox>(combo_model);
    fullWidth(combo);

    auto& check = section.addChild<CheckBox>("CheckBox");
    fullWidth(check);

    auto& radio = section.addChild<RadioButton>("RadioButton");
    fullWidth(radio);

    auto& toggle = section.addChild<Toggle>();
    fullWidth(toggle);

    // Five horizontal sliders stacked vertically. Sliders have no
    // intrinsic height, so give each a fixed height.
    for (int i = 0; i < 5; ++i) {
        auto& slider = section.addChild<Slider>(FixValue(0), FixValue(100), FixValue(10 + i * 20));
        slider.setOrientation(Slider::Orientation::Horizontal);
        auto slider_style = slider.style();
        slider_style.element.sizing.width = grow();
        slider_style.element.sizing.height = fixedHeight(24.0);
        slider.setStyle(slider_style);
    }

    // Three knobs in a horizontal row.
    auto& knob_row = section.addChild<View>();
    LayoutViewStyle knob_row_style;
    knob_row_style.direction = LayoutDirection::LeftToRight;
    knob_row_style.element.child_gap = 8.0;
    knob_row_style.element.sizing.width = grow();
    knob_row_style.background = Color::transparent();
    knob_row.setStyle(knob_row_style);
    for (int i = 0; i < 3; ++i) {
        auto& knob = knob_row.addChild<Knob>(FixValue(0), FixValue(100), FixValue(20 + i * 30));
        auto knob_style = knob.style();
        knob_style.element.sizing.width = grow();
        knob.setStyle(knob_style);
    }

    auto& dial = section.addChild<AngleDial>();
    fullWidth(dial);

    auto& progress = section.addChild<ProgressIndicator>(0.0, 1.0, 0.6);
    fullWidth(progress);

    auto fixedBox = [](auto& element, double height) {
        auto element_style = element.style();
        element_style.element.sizing.width = grow();
        element_style.element.sizing.height = fixedHeight(height);
        element.setStyle(element_style);
    };

    auto& editor = section.addChild<TextEditor>();
    fixedBox(editor, 120.0);

    // Metal-backed raster view rendering a cube; focusable so Tab reaches
    // it and the container scrolls it into view.
    auto& metal = section.addChild<Raster::SceneView>();
    fixedBox(metal, 160.0);
    metal.setClearColor(section.effectiveTheme()->palette.accentColor());
    metal.setScene(makeCubeScene());
    metal.setCamera(makeSceneCamera());
    metal.setCanGetFocus(true);

    auto bezier_curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(bezier_curve->addLinearPoint(0.0, 0.0));
    static_cast<void>(bezier_curve->addLinearPoint(0.5, 0.5));
    static_cast<void>(bezier_curve->addLinearPoint(1.0, 1.0));
    auto& bezier = section.addChild<BezierCurveControl>(bezier_curve);
    fixedBox(bezier, 120.0);

    auto& level = section.addChild<LevelCurveControl>();
    fixedBox(level, 120.0);

    return section;
}

// Root of each window: a vertically scrolling ContainerView whose content
// holds the section views.
auto makeScrollRoot() -> std::pair<std::unique_ptr<View>, View*> {
    auto root = std::make_unique<View>();
    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.sizing.width = grow();
    root_style.element.sizing.height = grow();
    root_style.background = App::backgroundColor();
    root->setStyle(root_style);

    auto& container = root->addChild<ContainerView>();
    LayoutViewStyle container_style;
    container_style.element.sizing.width = grow();
    container_style.element.sizing.height = grow();
    container_style.background = Color::transparent();
    container.setStyle(container_style);
    container.setScrollMode(ContainerScrollMode::Vertical);

    auto& content = container.addContent<View>();
    LayoutViewStyle content_style;
    content_style.direction = LayoutDirection::TopToBottom;
    content_style.element.child_gap = 12.0;
    content_style.element.padding = {16.0, 16.0, 16.0, 16.0};
    content_style.element.sizing.width = grow();
    content_style.background = Color::transparent();
    content.setStyle(content_style);

    return {std::move(root), &content};
}

// The section/window scopes use the built-in full palette presets.
auto darkSectionTheme() -> Theme { return darkTheme(); }
auto sepiaWindowTheme() -> Theme { return sepiaTheme(); }
auto greenSectionTheme() -> Theme { return forestTheme(); }

} // namespace

int main() {
    auto& app = App::instance();

    // Window 1: default App theme, second section overrides to dark.
    auto* window1 = app.addWindow("theme-window-1", "Theme Demo - App theme", {0, 0, 460, 980});
    if (window1 == nullptr) {
        return 1;
    }
    auto [root1, content1] = makeScrollRoot();
    window1->setRootView(std::move(root1));
    addSection(*content1, "Section A - App theme", "default scope");
    addSection(*content1, "Section B - dark view theme", "view override", darkSectionTheme());

    // Window 2: whole window uses the sepia theme, second section overrides
    // again to green.
    auto* window2 = app.addWindow("theme-window-2", "Theme Demo - window theme", {480, 0, 460, 980});
    if (window2 == nullptr) {
        return 1;
    }
    auto [root2, content2] = makeScrollRoot();
    window2->setRootView(std::move(root2));
    window2->setThemeOverride(sepiaWindowTheme());
    {
        auto& root = window2->rootView();
        LayoutViewStyle root_style = root.style();
        root_style.background = root.effectiveTheme()->palette.backgroundColor();
        root.setStyle(root_style);
    }
    addSection(*content2, "Section A - window theme", "window override");
    addSection(*content2, "Section B - green view theme", "view on window", greenSectionTheme());

    window1->updateLayout();
    window2->updateLayout();
    window1->show();
    window2->show();
    app.run();
    return 0;
}
