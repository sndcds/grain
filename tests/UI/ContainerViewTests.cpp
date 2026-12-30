#include <grain/Raster/SceneView.hpp>
#include <grain/UI/BezierCurveControl.hpp>
#include <grain/UI/LevelCurveControl.hpp>
#include <grain/Geometry/BezierValueCurve.hpp>
#include <memory>
#include <grain/UI/AngleDial.hpp>
#include <grain/UI/CheckBox.hpp>
#include <grain/UI/ComboBox.hpp>
#include <grain/UI/Knob.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/PopUpButton.hpp>
#include <grain/UI/ProgressIndicator.hpp>
#include <grain/UI/RadioButton.hpp>
#include <grain/UI/SearchField.hpp>
#include <grain/UI/SelectionModel.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/Toggle.hpp>
#include <grain/UI/Theme.hpp>
#include <grain/Platform/App.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/TextEditor.hpp>
#include <grain/UI/TextField.hpp>
#include <grain/UI/ContainerView.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace Grain;

namespace {

auto fixedContentSize(View& content, double width, double height) -> void {
    LayoutViewStyle style;
    style.element.sizing.width = {LayoutSizingType::Fixed, width, width, width};
    style.element.sizing.height = {LayoutSizingType::Fixed, height, height, height};
    content.setStyle(style);
    content.layoutSizing();
    content.layoutPreferredSizing();
}

auto growAxis() -> LayoutSizingAxis {
    LayoutSizingAxis axis;
    axis.type = LayoutSizingType::Grow;
    axis.value = 1.0;
    return axis;
}

auto fixedAxis(double value) -> LayoutSizingAxis {
    LayoutSizingAxis axis;
    axis.type = LayoutSizingType::Fixed;
    axis.value = value;
    axis.min_value = value;
    axis.max_value = value;
    return axis;
}

auto layoutContainer(ContainerView& container, const Rectd& bounds) -> void {
    container.setAllocatedSize({bounds.width, bounds.height});
    container.layoutSizing();
    container.layoutPreferredSizing();
    container.layoutGrow();
    container.layoutPositioning(bounds);
}

} // namespace

TEST_CASE("ContainerView None mode fills the container with content", "[ContainerView]") {
    ContainerView container;
    container.setScrollMode(ContainerScrollMode::None);
    auto& content = container.addContent<View>();
    fixedContentSize(content, 300.0, 500.0);

    layoutContainer(container, {0.0, 0.0, 200.0, 100.0});

    CHECK(content.bounds().width == 200.0);
    CHECK(content.bounds().height == 100.0);
    CHECK(container.scrollPosition() == Vec2d{0.0, 0.0});
}

TEST_CASE("ContainerView Horizontal mode scrolls width only", "[ContainerView]") {
    ContainerView container;
    container.setScrollMode(ContainerScrollMode::Horizontal);
    auto& content = container.addContent<View>();
    fixedContentSize(content, 300.0, 500.0);

    layoutContainer(container, {0.0, 0.0, 200.0, 100.0});
    CHECK(content.bounds() == Rectd{0.0, 0.0, 300.0, 90.0});

    container.setScrollPosition({50.0, 999.0});
    container.layoutPositioning({0.0, 0.0, 200.0, 100.0});

    CHECK(container.scrollPosition() == Vec2d{50.0, 0.0});
    CHECK(content.bounds() == Rectd{-50.0, 0.0, 300.0, 90.0});
}

TEST_CASE("ContainerView Vertical mode scrolls height only", "[ContainerView]") {
    ContainerView container;
    container.setScrollMode(ContainerScrollMode::Vertical);
    auto& content = container.addContent<View>();
    fixedContentSize(content, 300.0, 500.0);

    layoutContainer(container, {0.0, 0.0, 200.0, 100.0});
    CHECK(content.bounds() == Rectd{0.0, 0.0, 190.0, 500.0});

    container.setScrollPosition({999.0, 120.0});
    container.layoutPositioning({0.0, 0.0, 200.0, 100.0});

    CHECK(container.scrollPosition() == Vec2d{0.0, 120.0});
    CHECK(content.bounds() == Rectd{0.0, -120.0, 190.0, 500.0});
}

TEST_CASE("ContainerView Both mode scrolls both axes and clamps", "[ContainerView]") {
    ContainerView container;
    container.setScrollMode(ContainerScrollMode::Both);
    auto& content = container.addContent<View>();
    fixedContentSize(content, 300.0, 500.0);

    layoutContainer(container, {0.0, 0.0, 200.0, 100.0});
    CHECK(content.bounds() == Rectd{0.0, 0.0, 300.0, 500.0});

    container.setScrollPosition({120.0, 450.0});
    container.layoutPositioning({0.0, 0.0, 200.0, 100.0});

    CHECK(container.scrollPosition() == Vec2d{110.0, 410.0});
    CHECK(content.bounds() == Rectd{-110.0, -410.0, 300.0, 500.0});
}

TEST_CASE("ContainerView wheel events update only enabled scroll axes", "[ContainerView]") {
    ContainerView container;
    container.setScrollMode(ContainerScrollMode::Vertical);
    auto& content = container.addContent<View>();
    fixedContentSize(content, 300.0, 500.0);
    layoutContainer(container, {0.0, 0.0, 200.0, 100.0});

    Event wheel;
    wheel.type_ = EventType::MouseWheel;
    wheel.mouse_wheel_ = {25.0, 30.0};
    container.onMouseEvent(wheel);

    CHECK(container.scrollPosition() == Vec2d{0.0, 30.0});
}

TEST_CASE("ContainerView vertical scrollbar drag updates scroll position", "[ContainerView]") {
    ContainerView container;
    container.setScrollMode(ContainerScrollMode::Vertical);
    auto& content = container.addContent<View>();
    fixedContentSize(content, 300.0, 500.0);
    layoutContainer(container, {0.0, 0.0, 200.0, 100.0});
    CHECK(container.hitTest({195.0, 12.0}) == &container);

    Event down;
    down.type_ = EventType::MouseButtonDown;
    down.mouse_button_ = MouseButton::Left;
    down.mouse_pos_ = {195.0, 12.0};
    CHECK(container.onMouseEvent(down));

    Event move;
    move.type_ = EventType::MouseMove;
    move.mouse_pos_ = {195.0, 62.0};
    CHECK(container.onMouseEvent(move));

    // Track height 100, thumb 24, travel 76. Drag offset 12 -> thumb at 50.
    CHECK(container.scrollPosition().y == Catch::Approx((50.0 / 76.0) * 400.0));

    Event up;
    up.type_ = EventType::MouseButtonUp;
    up.mouse_button_ = MouseButton::Left;
    up.mouse_pos_ = {195.0, 62.0};
    CHECK(container.onMouseEvent(up));

    Event move_after_up;
    move_after_up.type_ = EventType::MouseMove;
    move_after_up.mouse_pos_ = {195.0, 90.0};
    CHECK_FALSE(container.onMouseEvent(move_after_up));
}

TEST_CASE("ContainerView scrolls to keep the focused element visible", "[ContainerView]") {
    auto& app = App::instance();
    Window* window = app.addWindow("container-focus-scroll", "Focus Scroll", {0, 0, 200, 100});
    REQUIRE(window != nullptr);
    auto& root = window->rootView();
    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.sizing.width = growAxis();
    root_style.element.sizing.height = growAxis();
    root.setStyle(root_style);

    auto& container = root.addChild<ContainerView>();
    LayoutViewStyle container_style;
    container_style.element.sizing.width = growAxis();
    container_style.element.sizing.height = growAxis();
    container.setStyle(container_style);
    container.setScrollMode(ContainerScrollMode::Vertical);

    auto& content = container.addContent<View>();
    LayoutViewStyle content_style;
    content_style.direction = LayoutDirection::TopToBottom;
    content_style.element.sizing.width = fixedAxis(190.0);
    content_style.element.sizing.height = fixedAxis(500.0);
    content.setStyle(content_style);

    auto& spacer = content.addChild<View>();
    LayoutViewStyle spacer_style;
    spacer_style.element.sizing.width = fixedAxis(190.0);
    spacer_style.element.sizing.height = fixedAxis(460.0);
    spacer.setStyle(spacer_style);

    auto& button = content.addChild<Button>("B");
    auto button_style = button.style();
    button_style.element.sizing.width = fixedAxis(190.0);
    button_style.element.sizing.height = fixedAxis(20.0);
    button.setStyle(button_style);

    window->updateLayout();
    CHECK(container.scrollPosition().y == 0.0);

    Event tab;
    tab.type_ = EventType::KeyDown;
    tab.key_ = KeyCode::Tab;
    root.handleKeyEvent(tab);
    CHECK(button.focused());
    CHECK(container.scrollPosition().y > 0.0);
}

TEST_CASE("ContainerView focus scroll works through nested views", "[ContainerView]") {
    auto& app = App::instance();
    Window* window = app.addWindow("container-focus-nested", "Focus Nested", {0, 0, 200, 100});
    REQUIRE(window != nullptr);
    auto& root = window->rootView();
    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.sizing.width = growAxis();
    root_style.element.sizing.height = growAxis();
    root.setStyle(root_style);

    auto& container = root.addChild<ContainerView>();
    LayoutViewStyle container_style;
    container_style.element.sizing.width = growAxis();
    container_style.element.sizing.height = growAxis();
    container.setStyle(container_style);
    container.setScrollMode(ContainerScrollMode::Vertical);

    auto& content = container.addContent<View>();
    LayoutViewStyle content_style;
    content_style.direction = LayoutDirection::TopToBottom;
    content_style.element.child_gap = 12.0;
    content_style.element.padding = {16.0, 16.0, 16.0, 16.0};
    content_style.element.sizing.width = growAxis();
    content_style.element.sizing.height = fixedAxis(600.0);
    content.setStyle(content_style);

    // Section view with padding, like the demo sections.
    auto& section = content.addChild<View>();
    LayoutViewStyle section_style;
    section_style.direction = LayoutDirection::TopToBottom;
    section_style.element.child_gap = 8.0;
    section_style.element.padding = {12.0, 12.0, 12.0, 12.0};
    section_style.element.sizing.width = growAxis();
    section_style.element.sizing.height = fixedAxis(560.0);
    section.setStyle(section_style);

    auto& field = section.addChild<TextField>();
    auto field_style = field.style();
    field_style.element.sizing.width = growAxis();
    field_style.element.sizing.height = fixedAxis(30.0);
    field.setStyle(field_style);

    // Nested row view with a button at the very bottom.
    auto& row = section.addChild<View>();
    LayoutViewStyle row_style;
    row_style.direction = LayoutDirection::TopToBottom;
    row_style.element.sizing.width = growAxis();
    row_style.element.sizing.height = fixedAxis(500.0);
    row.setStyle(row_style);

    auto& row_spacer = row.addChild<View>();
    LayoutViewStyle row_spacer_style;
    row_spacer_style.element.sizing.width = fixedAxis(20.0);
    row_spacer_style.element.sizing.height = fixedAxis(480.0);
    row_spacer.setStyle(row_spacer_style);

    auto& button = row.addChild<Button>("Deep");
    auto button_style = button.style();
    button_style.element.sizing.width = fixedAxis(100.0);
    button_style.element.sizing.height = fixedAxis(20.0);
    button.setStyle(button_style);

    window->updateLayout();
    CHECK(container.scrollPosition().y == 0.0);
    // At scroll 0, viewport coordinates equal content coordinates.
    const double button_bottom_0 = button.bounds().bottom();

    Event tab1;
    tab1.type_ = EventType::KeyDown;
    tab1.key_ = KeyCode::Tab;
    root.handleKeyEvent(tab1);
    CHECK(field.focused());

    root.handleKeyEvent(tab1);
    CHECK(button.focused());
    const double scroll_y = container.scrollPosition().y;
    CHECK(scroll_y > 0.0);
    // The button's bottom edge (content coords) must be inside the visible
    // area (container height minus the vertical scrollbar).
    CHECK(button_bottom_0 <= scroll_y + container.bounds().height + 1e-6);
}

TEST_CASE("ContainerView focus scroll reaches a TextEditor (Viewport) at the bottom", "[ContainerView]") {
    auto& app = App::instance();
    Window* window = app.addWindow("container-focus-editor", "Focus Editor", {0, 0, 200, 100});
    REQUIRE(window != nullptr);
    auto& root = window->rootView();
    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.sizing.width = growAxis();
    root_style.element.sizing.height = growAxis();
    root.setStyle(root_style);

    auto& container = root.addChild<ContainerView>();
    LayoutViewStyle container_style;
    container_style.element.sizing.width = growAxis();
    container_style.element.sizing.height = growAxis();
    container.setStyle(container_style);
    container.setScrollMode(ContainerScrollMode::Vertical);

    auto& content = container.addContent<View>();
    LayoutViewStyle content_style;
    content_style.direction = LayoutDirection::TopToBottom;
    content_style.element.sizing.width = growAxis();
    content_style.element.sizing.height = fixedAxis(600.0);
    content.setStyle(content_style);

    auto& spacer = content.addChild<View>();
    LayoutViewStyle spacer_style;
    spacer_style.element.sizing.width = growAxis();
    spacer_style.element.sizing.height = fixedAxis(540.0);
    spacer.setStyle(spacer_style);

    auto& editor = content.addChild<TextEditor>();
    auto editor_style = editor.style();
    editor_style.element.sizing.width = growAxis();
    editor_style.element.sizing.height = fixedAxis(40.0);
    editor.setStyle(editor_style);

    window->updateLayout();
    CHECK(container.scrollPosition().y == 0.0);

    Event tab;
    tab.type_ = EventType::KeyDown;
    tab.key_ = KeyCode::Tab;
    root.handleKeyEvent(tab);
    CHECK(editor.focused());
    INFO("scroll=" + std::to_string(container.scrollPosition().y));
    INFO("editor bounds=" + std::to_string(editor.bounds().x) + "," + std::to_string(editor.bounds().y)
        + "," + std::to_string(editor.bounds().width) + "," + std::to_string(editor.bounds().height));
    CHECK(container.scrollPosition().y > 0.0);
}

TEST_CASE("ContainerView focus scroll reaches the Metal SceneView at the bottom", "[ContainerView]") {
    auto& app = App::instance();
    Window* window = app.addWindow("container-focus-metal", "Focus Metal", {0, 0, 300, 200});
    REQUIRE(window != nullptr);
    auto& root = window->rootView();
    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.sizing.width = growAxis();
    root_style.element.sizing.height = growAxis();
    root.setStyle(root_style);

    auto& container = root.addChild<ContainerView>();
    LayoutViewStyle container_style;
    container_style.element.sizing.width = growAxis();
    container_style.element.sizing.height = growAxis();
    container.setStyle(container_style);
    container.setScrollMode(ContainerScrollMode::Vertical);

    auto& content = container.addContent<View>();
    LayoutViewStyle content_style;
    content_style.direction = LayoutDirection::TopToBottom;
    content_style.element.child_gap = 12.0;
    content_style.element.padding = {16.0, 16.0, 16.0, 16.0};
    content_style.element.sizing.width = growAxis();
    content.setStyle(content_style);

    auto& section = content.addChild<View>();
    LayoutViewStyle section_style;
    section_style.direction = LayoutDirection::TopToBottom;
    section_style.element.child_gap = 8.0;
    section_style.element.padding = {12.0, 12.0, 12.0, 12.0};
    section_style.element.sizing.width = growAxis();
    section.setStyle(section_style);

    auto& field = section.addChild<TextField>();
    auto fs = field.style();
    fs.element.sizing.width = growAxis();
    fs.element.sizing.height = fixedAxis(30.0);
    field.setStyle(fs);

    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(curve->addLinearPoint(0.0, 0.0));
    static_cast<void>(curve->addLinearPoint(1.0, 1.0));
    auto& bezier = section.addChild<BezierCurveControl>(curve);
    auto bs = bezier.style();
    bs.element.sizing.width = growAxis();
    bs.element.sizing.height = fixedAxis(120.0);
    bezier.setStyle(bs);

    auto& level = section.addChild<LevelCurveControl>();
    auto ls = level.style();
    ls.element.sizing.width = growAxis();
    ls.element.sizing.height = fixedAxis(120.0);
    level.setStyle(ls);

    auto& metal = section.addChild<Raster::SceneView>();
    auto ms = metal.style();
    ms.element.sizing.width = growAxis();
    ms.element.sizing.height = fixedAxis(160.0);
    metal.setStyle(ms);
    metal.setCanGetFocus(true);

    window->updateLayout();
    const double metal_bottom_0 = metal.bounds().bottom();

    // Tab through field, bezier, level until metal is focused.
    Event tab;
    tab.type_ = EventType::KeyDown;
    tab.key_ = KeyCode::Tab;
    for (int i = 0; i < 5 && !metal.focused(); ++i) {
        root.handleKeyEvent(tab);
    }
    CHECK(metal.focused());
    const double scroll_y = container.scrollPosition().y;
    CHECK(scroll_y > 0.0);
    CHECK(metal_bottom_0 <= scroll_y + container.bounds().height + 1e-6);
}

TEST_CASE("ContainerView focus scroll is stable across two sections", "[ContainerView]") {
    auto& app = App::instance();
    Window* window = app.addWindow("container-focus-two-sections", "Two Sections", {0, 0, 300, 200});
    REQUIRE(window != nullptr);
    auto& root = window->rootView();
    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.sizing.width = growAxis();
    root_style.element.sizing.height = growAxis();
    root.setStyle(root_style);

    auto& container = root.addChild<ContainerView>();
    LayoutViewStyle container_style;
    container_style.element.sizing.width = growAxis();
    container_style.element.sizing.height = growAxis();
    container.setStyle(container_style);
    container.setScrollMode(ContainerScrollMode::Vertical);

    auto& content = container.addContent<View>();
    LayoutViewStyle content_style;
    content_style.direction = LayoutDirection::TopToBottom;
    content_style.element.child_gap = 12.0;
    content_style.element.padding = {16.0, 16.0, 16.0, 16.0};
    content_style.element.sizing.width = growAxis();
    content.setStyle(content_style);

    auto add_section = [&](const char* name, Button*& last_button) -> View& {
        auto& section = content.addChild<View>();
        LayoutViewStyle ss;
        ss.direction = LayoutDirection::TopToBottom;
        ss.element.child_gap = 8.0;
        ss.element.padding = {12.0, 12.0, 12.0, 12.0};
        ss.element.sizing.width = growAxis();
        section.setStyle(ss);
        auto& b1 = section.addChild<Button>(name);
        auto s1 = b1.style();
        s1.element.sizing.width = growAxis();
        s1.element.sizing.height = fixedAxis(30.0);
        b1.setStyle(s1);
        auto& spacer = section.addChild<View>();
        LayoutViewStyle sp;
        sp.element.sizing.width = growAxis();
        sp.element.sizing.height = fixedAxis(400.0);
        spacer.setStyle(sp);
        auto& b2 = section.addChild<Button>(name);
        auto s2 = b2.style();
        s2.element.sizing.width = growAxis();
        s2.element.sizing.height = fixedAxis(30.0);
        b2.setStyle(s2);
        last_button = &b2;
        return section;
    };
    Button* sec1_b2 = nullptr;
    Button* sec2_b2 = nullptr;
    add_section("S1a", sec1_b2);
    add_section("S2a", sec2_b2);

    window->updateLayout();

    Event tab;
    tab.type_ = EventType::KeyDown;
    tab.key_ = KeyCode::Tab;
    std::vector<double> scrolls;
    for (int i = 0; i < 4; ++i) {
        root.handleKeyEvent(tab);
        scrolls.push_back(container.scrollPosition().y);
    }
    INFO("scrolls: " + std::to_string(scrolls[0]) + "," + std::to_string(scrolls[1]) + ","
        + std::to_string(scrolls[2]) + "," + std::to_string(scrolls[3]));
    // Forward tabbing into lower content must not scroll back up.
    CHECK(scrolls[3] >= scrolls[2]);
    CHECK(scrolls[2] >= scrolls[1] - 1e-6);
    CHECK(sec1_b2 != nullptr);
    CHECK(sec2_b2 != nullptr);
    CHECK(sec2_b2->focused());
}

TEST_CASE("ContainerView focus scroll sequence across two rich sections", "[ContainerView]") {
    auto& app = App::instance();
    Window* window = app.addWindow("container-focus-rich", "Rich Sections", {0, 0, 300, 200});
    REQUIRE(window != nullptr);
    auto& root = window->rootView();
    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.sizing.width = growAxis();
    root_style.element.sizing.height = growAxis();
    root.setStyle(root_style);

    auto& container = root.addChild<ContainerView>();
    LayoutViewStyle container_style;
    container_style.element.sizing.width = growAxis();
    container_style.element.sizing.height = growAxis();
    container.setStyle(container_style);
    container.setScrollMode(ContainerScrollMode::Vertical);

    auto& content = container.addContent<View>();
    LayoutViewStyle content_style;
    content_style.direction = LayoutDirection::TopToBottom;
    content_style.element.child_gap = 12.0;
    content_style.element.padding = {16.0, 16.0, 16.0, 16.0};
    content_style.element.sizing.width = growAxis();
    content.setStyle(content_style);

    auto add_section = [&](const char* name) -> void {
        auto& section = content.addChild<View>();
        LayoutViewStyle ss;
        ss.direction = LayoutDirection::TopToBottom;
        ss.element.child_gap = 8.0;
        ss.element.padding = {12.0, 12.0, 12.0, 12.0};
        ss.element.sizing.width = growAxis();
        section.setStyle(ss);
        for (int i = 0; i < 6; ++i) {
            auto& b = section.addChild<Button>(name);
            auto s = b.style();
            s.element.sizing.width = growAxis();
            s.element.sizing.height = fixedAxis(30.0);
            b.setStyle(s);
        }
    };
    add_section("S1");
    add_section("S2");

    window->updateLayout();

    Event tab;
    tab.type_ = EventType::KeyDown;
    tab.key_ = KeyCode::Tab;
    std::vector<double> scrolls;
    for (int i = 0; i < 12; ++i) {
        root.handleKeyEvent(tab);
        scrolls.push_back(container.scrollPosition().y);
    }
    std::string seq;
    for (double v : scrolls) {
        seq += std::to_string(v) + " ";
    }
    INFO("scroll sequence: " + seq);
    for (size_t i = 1; i < scrolls.size(); ++i) {
        CHECK(scrolls[i] >= scrolls[i - 1] - 1e-6);
    }
}

TEST_CASE("ContainerView focus scroll through every UI element type", "[ContainerView]") {
    auto& app = App::instance();
    Window* window = app.addWindow("container-focus-all-types", "All Types", {0, 0, 320, 200});
    REQUIRE(window != nullptr);
    auto& root = window->rootView();
    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.sizing.width = growAxis();
    root_style.element.sizing.height = growAxis();
    root.setStyle(root_style);

    auto& container = root.addChild<ContainerView>();
    LayoutViewStyle container_style;
    container_style.element.sizing.width = growAxis();
    container_style.element.sizing.height = growAxis();
    container.setStyle(container_style);
    container.setScrollMode(ContainerScrollMode::Vertical);

    auto& content = container.addContent<View>();
    LayoutViewStyle content_style;
    content_style.direction = LayoutDirection::TopToBottom;
    content_style.element.child_gap = 12.0;
    content_style.element.padding = {16.0, 16.0, 16.0, 16.0};
    content_style.element.sizing.width = growAxis();
    content.setStyle(content_style);

    SelectionModel combo_model;
    SelectionModel popup_model;
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(curve->addLinearPoint(0.0, 0.0));
    static_cast<void>(curve->addLinearPoint(1.0, 1.0));

    std::vector<UIElement*> focusables;
    auto add_section = [&](const char* name) -> void {
        auto& section = content.addChild<View>();
        LayoutViewStyle ss;
        ss.direction = LayoutDirection::TopToBottom;
        ss.element.child_gap = 8.0;
        ss.element.padding = {12.0, 12.0, 12.0, 12.0};
        ss.element.sizing.width = growAxis();
        section.setStyle(ss);

        auto add_ctrl = [&](auto& ctrl, double height) {
            auto s = ctrl.style();
            s.element.sizing.width = growAxis();
            s.element.sizing.height = fixedAxis(height);
            ctrl.setStyle(s);
            if (ctrl.canGetFocus()) {
                focusables.push_back(&ctrl);
            }
        };

        auto& label = section.addChild<Label>(name);
        auto ls = label.style();
        ls.element.sizing.width = growAxis();
        label.setStyle(ls);

        auto& field = section.addChild<TextField>();
        add_ctrl(field, 30.0);
        auto& search = section.addChild<SearchField>();
        add_ctrl(search, 30.0);
        auto& button = section.addChild<Button>(name);
        add_ctrl(button, 30.0);
        auto& popup = section.addChild<PopUpButton>(popup_model, name);
        add_ctrl(popup, 30.0);
        auto& combo = section.addChild<ComboBox>(combo_model);
        add_ctrl(combo, 30.0);
        auto& check = section.addChild<CheckBox>(name);
        add_ctrl(check, 24.0);
        auto& radio = section.addChild<RadioButton>(name);
        add_ctrl(radio, 24.0);
        auto& toggle = section.addChild<Toggle>();
        add_ctrl(toggle, 24.0);
        auto& slider = section.addChild<Slider>();
        add_ctrl(slider, 24.0);
        auto& knob = section.addChild<Knob>();
        add_ctrl(knob, 60.0);
        auto& dial = section.addChild<AngleDial>();
        add_ctrl(dial, 60.0);
        auto& progress = section.addChild<ProgressIndicator>(0.0, 1.0, 0.5);
        add_ctrl(progress, 12.0);
        auto& editor = section.addChild<TextEditor>();
        add_ctrl(editor, 80.0);
        auto& bezier = section.addChild<BezierCurveControl>(curve);
        add_ctrl(bezier, 100.0);
        auto& level = section.addChild<LevelCurveControl>();
        add_ctrl(level, 100.0);
        auto& metal = section.addChild<Raster::SceneView>();
        add_ctrl(metal, 140.0);
        metal.setCanGetFocus(true);
        focusables.push_back(&metal);
    };
    add_section("Section1");
    add_section("Section2");

    // Mirror the demo: second section has a theme override and a nested row.
    auto& section2 = static_cast<View&>(*focusables.back()->parentView());
    Theme dark;
    dark.palette.surface = Color::fromHex("#1E1E2E");
    dark.palette.foreground = Color::fromHex("#E6E6F0");
    section2.setThemeOverride(dark);
    auto& knob_row = section2.addChild<View>();
    LayoutViewStyle kr;
    kr.direction = LayoutDirection::LeftToRight;
    kr.element.child_gap = 8.0;
    kr.element.sizing.width = growAxis();
    kr.element.sizing.height = fixedAxis(60.0);
    knob_row.setStyle(kr);
    for (int i = 0; i < 3; ++i) {
        auto& k = knob_row.addChild<Knob>();
        auto ks = k.style();
        ks.element.sizing.width = growAxis();
        ks.element.sizing.height = fixedAxis(60.0);
        k.setStyle(ks);
        focusables.push_back(&k);
    }

    window->updateLayout();
    REQUIRE(focusables.size() >= 30);

    Event tab;
    tab.type_ = EventType::KeyDown;
    tab.key_ = KeyCode::Tab;
    std::vector<double> scrolls;
    for (size_t i = 0; i < focusables.size(); ++i) {
        root.handleKeyEvent(tab);
        scrolls.push_back(container.scrollPosition().y);
    }
    std::string seq;
    for (double v : scrolls) {
        seq += std::to_string(v) + " ";
    }
    INFO("scroll sequence (" + std::to_string(scrolls.size()) + "): " + seq);
    for (size_t i = 1; i < scrolls.size(); ++i) {
        CHECK(scrolls[i] >= scrolls[i - 1] - 1e-6);
    }
    // The last focusable element (Metal view of section 2) must be focused
    // and scrolled into view.
    CHECK(focusables.back()->focused());
    CHECK(scrolls.back() > 0.0);
}
