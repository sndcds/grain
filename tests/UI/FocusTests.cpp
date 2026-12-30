#include <grain/UI/BezierCurveControl.hpp>
#include <grain/UI/LevelCurveControl.hpp>
#include <grain/UI/TextField.hpp>
#include <grain/Geometry/BezierValueCurve.hpp>
#include <memory>
#include <catch2/catch_test_macros.hpp>

#include <array>

#include <grain/UI/Button.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/UIMenuSeparator.hpp>
#include <grain/UI/View.hpp>

#if defined(__APPLE__) && defined(__MACH__)
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#endif

using namespace Grain;

namespace {

auto tabEvent(bool reverse = false) -> Event {
    Event event;
    event.type_ = EventType::KeyDown;
    event.key_ = KeyCode::Tab;

    if (reverse) {
        event.modifiers_ = KeyModifiers::Shift;
    }

    return event;
}

void pressTab(View& root, bool reverse = false) {
    root.handleKeyEvent(tabEvent(reverse));
}

#if defined(__APPLE__) && defined(__MACH__)
class FocusRenderingComponent final : public Component {
  public:
    void draw(GraphicContext& gc, const Rectd& dirty_rect) override {
        (void)dirty_rect;

        gc.setFillColor({0.0f, 1.0f, 0.0f, 1.0f});
        gc.fillRect(bounds());

        // The View must restore this state before drawing the focus outline.
        gc.translate(1000.0, 1000.0);
        gc.setStrokeColor({0.0f, 0.0f, 1.0f, 1.0f});
    }
};
#endif

} // namespace

TEST_CASE("Components are focusable by default and passive elements opt out",
          "[Focus][Component]") {
    Component component;
    Button button;
    Slider slider;
    Label label;
    UIMenuSeparator separator;
    View view;

    CHECK(component.canGetFocus());
    CHECK(button.canGetFocus());
    CHECK(slider.canGetFocus());
    CHECK_FALSE(label.canGetFocus());
    CHECK_FALSE(separator.canGetFocus());
    CHECK_FALSE(view.canGetFocus());

    view.setCanGetFocus(true);
    CHECK(view.canGetFocus());

    button.setEnabled(false);
    CHECK_FALSE(button.canGetFocus());

    component.setCanGetFocus(false);
    CHECK_FALSE(component.canGetFocus());
}

TEST_CASE("UIElement owns shared visibility and focus accessors", "[UIElement][State][Focus]") {
    Component component;
    View view;
    UIElement& component_element = component;
    UIElement& view_element = view;

    CHECK(component_element.visible());
    CHECK_FALSE(component_element.hidden());
    CHECK(component_element.canGetFocus());
    CHECK_FALSE(view_element.canGetFocus());

    view_element.setCanGetFocus(true);
    CHECK(view_element.canGetFocus());

    int gained_count = 0;
    int lost_count = 0;
    auto gained_connection = component_element.focusGained.connect([&] { ++gained_count; });
    auto lost_connection = component_element.focusLost.connect([&] { ++lost_count; });

    component_element.setFocused(true);
    CHECK(component_element.focused());
    CHECK(gained_count == 1);

    component_element.setFocused(true);
    CHECK(gained_count == 1);

    component_element.setHidden(true);
    CHECK(component_element.hidden());
    CHECK_FALSE(component_element.visible());
    CHECK_FALSE(component_element.focused());
    CHECK_FALSE(component_element.canGetFocus());
    CHECK(lost_count == 1);

    component_element.setHidden(false);
    CHECK_FALSE(component_element.hidden());
    CHECK(component_element.visible());
    CHECK(component_element.canGetFocus());

    view_element.setHidden(true);
    CHECK(view_element.hidden());
    CHECK_FALSE(view_element.canGetFocus());

    view_element.setHidden(false);
    CHECK_FALSE(view_element.hidden());
    CHECK(view_element.canGetFocus());
}

TEST_CASE(
    "UIElement focusability changes preserve root View coordination",
    "[UIElement][State][Focus][View]"
) {
    View root;
    auto& group = root.addChild<View>();
    auto& component = root.addChild<Component>();
    group.setCanGetFocus(true);

    root.setLayoutBounds(Rectd{0.0, 0.0, 300.0, 200.0});
    root.updateLayoutIfNeeded();

    pressTab(root);
    REQUIRE(group.focused());

    UIElement& group_element = group;
    group_element.setCanGetFocus(false);
    CHECK_FALSE(group.focused());
    CHECK(root.focusedElement() == nullptr);

    pressTab(root);
    REQUIRE(component.focused());

    UIElement& component_element = component;
    component_element.setCanGetFocus(false);
    CHECK_FALSE(component.focused());
    CHECK(root.focusedElement() == nullptr);
}

TEST_CASE("Tab and Shift+Tab wrap through eligible Components", "[Focus][Keyboard]") {
    View root;
    auto& first = root.addChild<Button>("First");
    auto& label = root.addChild<Label>("Passive label");
    auto& second = root.addChild<Slider>(0, 100, 25);
    auto& separator = root.addChild<UIMenuSeparator>();
    auto& disabled = root.addChild<Button>("Disabled");
    auto& third = root.addChild<Component>();

    disabled.setEnabled(false);

    root.setLayoutBounds(Rectd{0.0, 0.0, 500.0, 300.0});
    root.updateLayoutIfNeeded();

    pressTab(root);
    CHECK(first.focused());
    CHECK_FALSE(label.focused());
    CHECK_FALSE(second.focused());
    CHECK_FALSE(separator.focused());
    CHECK_FALSE(disabled.focused());
    CHECK_FALSE(third.focused());

    pressTab(root);
    CHECK_FALSE(first.focused());
    CHECK(second.focused());
    CHECK_FALSE(third.focused());

    pressTab(root);
    CHECK_FALSE(second.focused());
    CHECK(third.focused());

    pressTab(root);
    CHECK(first.focused());
    CHECK_FALSE(third.focused());

    pressTab(root, true);
    CHECK_FALSE(first.focused());
    CHECK(third.focused());

    pressTab(root, true);
    CHECK(second.focused());
    CHECK_FALSE(third.focused());

    pressTab(root, true);
    CHECK(first.focused());
    CHECK_FALSE(second.focused());

    pressTab(root, true);
    CHECK(third.focused());
    CHECK_FALSE(first.focused());
}

TEST_CASE("Shift+Tab starts at the last eligible element when nothing is focused",
          "[Focus][Keyboard]") {
    View root;
    auto& first = root.addChild<Component>();
    auto& last = root.addChild<Component>();

    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    root.updateLayoutIfNeeded();

    pressTab(root, true);

    CHECK_FALSE(first.focused());
    CHECK(last.focused());
}

TEST_CASE("Focusable Views participate in depth-first Tab order", "[Focus][View][Keyboard]") {
    View root;
    auto& group = root.addChild<View>();
    auto& child = group.addChild<Component>();
    auto& after = root.addChild<Component>();

    group.setCanGetFocus(true);

    root.setLayoutBounds(Rectd{0.0, 0.0, 300.0, 200.0});
    root.updateLayoutIfNeeded();

    pressTab(root);
    CHECK(group.focused());
    CHECK_FALSE(child.focused());
    CHECK_FALSE(after.focused());

    pressTab(root);
    CHECK_FALSE(group.focused());
    CHECK(child.focused());
    CHECK_FALSE(after.focused());

    pressTab(root);
    CHECK(after.focused());
    CHECK_FALSE(child.focused());

    pressTab(root, true);
    CHECK(child.focused());
    CHECK_FALSE(after.focused());

    pressTab(root, true);
    CHECK(group.focused());
    CHECK_FALSE(child.focused());

    group.setVisible(false);
    CHECK_FALSE(group.focused());

    pressTab(root);
    CHECK(after.focused());
    CHECK_FALSE(child.focused());

    pressTab(root);
    CHECK(after.focused());
}

TEST_CASE("Focus order is a UIElement property independent of focus eligibility",
          "[Focus][FocusOrder]") {
    Component component;
    View view;

    CHECK(component.focusOrder() == 0);
    CHECK(view.focusOrder() == 0);

    static_assert(noexcept(component.setFocusOrder(1)));
    static_assert(noexcept(component.focusOrder()));

    component.setFocusOrder(-20);
    view.setFocusOrder(30);

    CHECK(component.focusOrder() == -20);
    CHECK(view.focusOrder() == 30);

    component.setCanGetFocus(false);
    CHECK(component.focusOrder() == -20);
    CHECK_FALSE(component.canGetFocus());
}

TEST_CASE("Focus order sorts stably around automatic tree-order elements",
          "[Focus][FocusOrder][Keyboard]") {
    View root;
    auto& first = root.addChild<Component>();
    auto& automatic_first = root.addChild<Component>();
    auto& second = root.addChild<Component>();
    auto& before = root.addChild<Component>();
    auto& third = root.addChild<Component>();
    auto& automatic_second = root.addChild<Component>();

    first.setFocusOrder(20);
    second.setFocusOrder(10);
    before.setFocusOrder(-10);
    third.setFocusOrder(20);

    root.setLayoutBounds(Rectd{0.0, 0.0, 400.0, 200.0});
    root.updateLayoutIfNeeded();

    const std::array<UIElement*, 6> expected{&before, &automatic_first, &automatic_second,
                                             &second, &first,           &third};

    for (const auto* element : expected) {
        pressTab(root);
        CHECK(element->focused());
    }

    pressTab(root);
    CHECK(before.focused());

    for (auto it = expected.rbegin(); it != expected.rend(); ++it) {
        pressTab(root, true);
        CHECK((*it)->focused());
    }
}

TEST_CASE("Focus order changes apply to the next Tab traversal", "[Focus][FocusOrder][Keyboard]") {
    View root;
    auto& first = root.addChild<Component>();
    auto& second = root.addChild<Component>();
    auto& third = root.addChild<Component>();

    first.setFocusOrder(30);
    second.setFocusOrder(10);
    third.setFocusOrder(20);

    root.setLayoutBounds(Rectd{0.0, 0.0, 300.0, 100.0});
    root.updateLayoutIfNeeded();

    pressTab(root);
    REQUIRE(second.focused());

    // The old chain was second → third → first. The new chain is
    // third → second → first, so Tab from second must now reach first.
    third.setFocusOrder(-10);
    pressTab(root);

    CHECK(first.focused());
    CHECK_FALSE(second.focused());
    CHECK_FALSE(third.focused());
}

TEST_CASE("Focus order applies root-wide to Views and Components",
          "[Focus][FocusOrder][View][Keyboard]") {
    View root;
    auto& group = root.addChild<View>();
    auto& child = group.addChild<Component>();
    auto& after = root.addChild<Component>();

    group.setCanGetFocus(true);
    group.setFocusOrder(30);
    child.setFocusOrder(10);
    after.setFocusOrder(20);

    root.setLayoutBounds(Rectd{0.0, 0.0, 300.0, 200.0});
    root.updateLayoutIfNeeded();

    pressTab(root);
    CHECK(child.focused());
    CHECK_FALSE(group.focused());
    CHECK_FALSE(after.focused());

    pressTab(root);
    CHECK(after.focused());
    CHECK_FALSE(child.focused());

    pressTab(root);
    CHECK(group.focused());
    CHECK_FALSE(after.focused());

    pressTab(root, true);
    CHECK(after.focused());
    CHECK_FALSE(group.focused());
}

#if defined(__APPLE__) && defined(__MACH__)
TEST_CASE("Focused custom Components draw an inset outline in the parent graphics state",
          "[Focus][Component][Rendering]") {
    Image image;
    REQUIRE(image.create(80, 60, 4, Image::PixelType::UInt8));

    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    View root;
    auto& component = root.addChild<FocusRenderingComponent>();

    LayoutComponentStyle style;
    style.element.focus.color = {1.0f, 0.0f, 0.0f, 1.0f};
    style.element.focus.line_width = 4.0;
    style.element.focus.inset = 2.0;
    component.setStyle(style);

    root.setLayoutBounds(Rectd{0.0, 0.0, 80.0, 60.0});
    root.updateLayoutIfNeeded();
    component.layoutPositioning(Rectd{10.0, 10.0, 60.0, 40.0});

    const auto has_red_pixels = [&image]() {
        for (uint32_t y = 0; y < image.height(); ++y) {
            for (uint32_t x = 0; x < image.width(); ++x) {
                const int red = image.pixel<uint8_t>(x, y, 0);
                const int green = image.pixel<uint8_t>(x, y, 1);
                const int blue = image.pixel<uint8_t>(x, y, 2);

                if (red > 150 && red > green + 50 && red > blue + 50) {
                    return true;
                }
            }
        }

        return false;
    };

    const auto clear_image = [&gc]() {
        gc->setFillColor(Color::white());
        gc->fillRect(Rectd{0.0, 0.0, 80.0, 60.0});
    };

    clear_image();
    root.drawChildren(*gc, Rectd{0.0, 0.0, 80.0, 60.0});
    CHECK_FALSE(has_red_pixels());

    pressTab(root);
    REQUIRE(component.focused());

    clear_image();
    root.drawChildren(*gc, Rectd{0.0, 0.0, 80.0, 60.0});

    CHECK(has_red_pixels());

    const int center_red = image.pixel<uint8_t>(40, 30, 0);
    const int center_green = image.pixel<uint8_t>(40, 30, 1);
    const int center_blue = image.pixel<uint8_t>(40, 30, 2);

    CHECK(center_red < 80);
    CHECK(center_green > 150);
    CHECK(center_blue < 80);
}
#endif

TEST_CASE("Tab focus moves through BezierCurveControl and LevelCurveControl", "[Focus][Keyboard]") {
    View root;
    auto& field = root.addChild<TextField>();
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(curve->addLinearPoint(0.0, 0.0));
    static_cast<void>(curve->addLinearPoint(1.0, 1.0));
    auto& bezier = root.addChild<BezierCurveControl>(curve);
    auto& level = root.addChild<LevelCurveControl>();
    auto& button = root.addChild<Button>("After");

    root.setLayoutBounds(Rectd{0.0, 0.0, 500.0, 600.0});
    root.updateLayoutIfNeeded();

    pressTab(root);
    CHECK(field.focused());
    pressTab(root);
    CHECK(bezier.focused());
    pressTab(root);
    CHECK(level.focused());
    pressTab(root);
    CHECK(button.focused());
    pressTab(root);
    CHECK(field.focused()); // wraps around, nothing gets stuck
}
