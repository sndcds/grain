#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Button.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/View.hpp>

using namespace Grain;

namespace {

auto mouseEvent(EventType type, Vec2d position, MouseButton button = MouseButton::None) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = button;
    return event;
}

class DragView final : public View {
  public:
    auto onMouseEvent(const Event& event) -> bool override {
        if (event.type_ == EventType::MouseButtonDown && event.mouse_button_ == MouseButton::Left) {
            dragging_ = true;
            return true;
        }

        if (event.type_ == EventType::MouseButtonUp && event.mouse_button_ == MouseButton::Left) {
            dragging_ = false;
            return true;
        }

        return event.type_ == EventType::MouseMove && dragging_;
    }

    [[nodiscard]] auto dragging() const -> bool {
        return dragging_;
    }

    int cancellation_count = 0;

  protected:
    void onInteractionCancelled() override {
        dragging_ = false;
        ++cancellation_count;
    }

  private:
    bool dragging_ = false;
};

} // namespace

TEST_CASE("Disabling a Component cancels its interaction state", "[View][Component][Lifecycle]") {
    View root;
    auto& button = root.addChild<Button>("Press");
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    root.updateLayoutIfNeeded();
    button.layoutPositioning(Rectd{10.0, 10.0, 100.0, 40.0});
    button.setCanGetFocus(true);

    int click_count = 0;
    auto click_connection = button.clicked.connect([&click_count] { ++click_count; });

    bool enabled_notification = true;
    int enabled_notification_count = 0;
    auto enabled_connection = button.enabledChanged.connect(
        [&enabled_notification, &enabled_notification_count](bool enabled) {
            enabled_notification = enabled;
            ++enabled_notification_count;
        });

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {20.0, 20.0}));
    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {20.0, 20.0}, MouseButton::Left));

    CHECK(button.hovered());
    CHECK(button.focused());
    CHECK(button.pressed());

    button.setEnabled(false);

    CHECK_FALSE(button.enabled());
    CHECK_FALSE(button.hovered());
    CHECK_FALSE(button.focused());
    CHECK_FALSE(button.pressed());
    CHECK(enabled_notification_count == 1);
    CHECK_FALSE(enabled_notification);

    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonUp, {20.0, 20.0}, MouseButton::Left));

    CHECK(click_count == 0);
}

TEST_CASE("Clicking empty space clears keyboard focus", "[View][Focus][Lifecycle]") {
    View root;
    auto& button = root.addChild<Button>("Press");
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    root.updateLayoutIfNeeded();
    button.layoutPositioning(Rectd{10.0, 10.0, 100.0, 40.0});
    button.setCanGetFocus(true);

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {20.0, 20.0}, MouseButton::Left));
    CHECK(button.focused());

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {150.0, 80.0}, MouseButton::Left));

    CHECK_FALSE(button.focused());
}

TEST_CASE("Hiding a View cancels interactions in its subtree", "[View][Visibility][Lifecycle]") {
    View root;
    auto& container = root.addChild<View>();
    auto& button = container.addChild<Button>("Press");
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    root.updateLayoutIfNeeded();
    container.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    button.layoutPositioning(Rectd{10.0, 10.0, 100.0, 40.0});
    button.setCanGetFocus(true);

    int click_count = 0;
    auto click_connection = button.clicked.connect([&click_count] { ++click_count; });

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {20.0, 20.0}));
    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {20.0, 20.0}, MouseButton::Left));

    CHECK(button.hovered());
    CHECK(button.focused());
    CHECK(button.pressed());

    container.setVisible(false);

    CHECK_FALSE(button.hovered());
    CHECK_FALSE(button.focused());
    CHECK_FALSE(button.pressed());

    root.dispatchMouseEvent(mouseEvent(EventType::MouseButtonUp, {20.0, 20.0}, MouseButton::Left));

    CHECK(click_count == 0);
}

TEST_CASE("Window focus loss cancels Slider dragging and capture", "[View][Slider][Lifecycle]") {
    View root;
    auto& slider = root.addChild<Slider>(0.0, 100.0, 0.0);
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    root.updateLayoutIfNeeded();
    slider.layoutPositioning(Rectd{10.0, 10.0, 180.0, 30.0});

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {100.0, 25.0}, MouseButton::Left));

    Event focus_lost;
    focus_lost.type_ = EventType::WindowFocusLost;
    root.handleEvent(focus_lost);

    const double value_after_focus_loss = slider.value();

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {190.0, 25.0}));

    CHECK(slider.value() == value_after_focus_loss);
}

TEST_CASE("Disabling and re-enabling a Slider does not resume an old drag", "[Slider][Lifecycle]") {
    View root;
    auto& slider = root.addChild<Slider>(0.0, 100.0, 0.0);
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    root.updateLayoutIfNeeded();
    slider.layoutPositioning(Rectd{10.0, 10.0, 180.0, 30.0});

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {100.0, 25.0}, MouseButton::Left));

    const double value_before_disable = slider.value();

    slider.setEnabled(false);
    slider.setEnabled(true);

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {190.0, 25.0}));

    CHECK(slider.value() == value_before_disable);
}

TEST_CASE("View drag state is cancelled on focus loss and hiding", "[View][Lifecycle]") {
    View root;
    auto& view = root.addChild<DragView>();
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    root.updateLayoutIfNeeded();
    view.setLayoutBounds(Rectd{10.0, 10.0, 100.0, 60.0});

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {20.0, 20.0}, MouseButton::Left));
    REQUIRE(view.dragging());

    Event focus_lost;
    focus_lost.type_ = EventType::WindowFocusLost;
    root.handleEvent(focus_lost);

    CHECK_FALSE(view.dragging());
    CHECK(view.cancellation_count == 1);

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {20.0, 20.0}, MouseButton::Left));
    REQUIRE(view.dragging());

    view.setVisible(false);

    CHECK_FALSE(view.dragging());
    CHECK(view.cancellation_count == 2);

    view.setVisible(true);
    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {50.0, 50.0}));

    CHECK_FALSE(view.dragging());
    CHECK(view.cancellation_count == 2);
}

TEST_CASE("Invisible Views are skipped during hit testing", "[View][Visibility][Events]") {
    View root;
    auto& bottom = root.addChild<DragView>();
    auto& top = root.addChild<DragView>();

    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    root.updateLayoutIfNeeded();
    bottom.setLayoutBounds(Rectd{10.0, 10.0, 100.0, 60.0});
    top.setLayoutBounds(Rectd{10.0, 10.0, 100.0, 60.0});
    top.setVisible(false);

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {20.0, 20.0}, MouseButton::Left));

    CHECK(bottom.dragging());
    CHECK_FALSE(top.dragging());
}

TEST_CASE("Invisible parent Views exclude their subtree from hit testing",
          "[View][Visibility][Events]") {
    View root;
    auto& bottom = root.addChild<DragView>();
    auto& parent = root.addChild<View>();
    auto& top = parent.addChild<DragView>();

    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    root.updateLayoutIfNeeded();
    bottom.setLayoutBounds(Rectd{10.0, 10.0, 100.0, 60.0});
    parent.setLayoutBounds(Rectd{10.0, 10.0, 100.0, 60.0});
    top.setLayoutBounds(Rectd{10.0, 10.0, 100.0, 60.0});
    parent.setVisible(false);

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {20.0, 20.0}, MouseButton::Left));

    CHECK(bottom.dragging());
    CHECK_FALSE(top.dragging());
}
