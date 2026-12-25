#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Component.hpp>
#include <grain/UI/View.hpp>

#include <functional>

using namespace Grain;

namespace {

auto mouseEvent(EventType type, Vec2d position, MouseButton button = MouseButton::None) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = button;
    return event;
}

class RecordingComponent final : public Component {
  public:
    auto handleEvent(const Event& event) -> bool override {
        ++call_count;
        last_event = event;

        if (event.type_ == EventType::KeyDown || event.type_ == EventType::KeyUp ||
            event.type_ == EventType::ModifiersChanged) {
            ++key_call_count;
        }

        return handler ? handler(event) : false;
    }

    std::function<bool(const Event&)> handler;
    Event last_event;
    int call_count = 0;
    int key_call_count = 0;
};

class RemovingComponent final : public Component {
  public:
    auto handleEvent(const Event& event) -> bool override {
        if (event.type_ == EventType::MouseButtonDown && remove_on_mouse_down) {
            remove_on_mouse_down = false;
            const bool handling_result = result;
            owner->removeChild(this);
            return handling_result;
        }
        return false;
    }

    View* owner = nullptr;
    bool remove_on_mouse_down = false;
    bool result = true;
};

class RecordingView final : public View {
  public:
    auto onMouseEvent(const Event& event) -> bool override {
        ++mouse_call_count;
        last_mouse_event = event;
        return mouse_handler ? mouse_handler(event) : false;
    }

    auto onKeyEvent(const Event& event) -> bool override {
        ++key_call_count;
        last_key_event = event;
        return key_handler ? key_handler(event) : false;
    }

    std::function<bool(const Event&)> mouse_handler;
    std::function<bool(const Event&)> key_handler;
    Event last_mouse_event;
    Event last_key_event;
    int mouse_call_count = 0;
    int key_call_count = 0;
};

struct EventFixture {
    EventFixture()
        : parent(root.addChild<RecordingView>()), child(parent.addChild<RecordingComponent>()) {
        root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 150.0});
        root.updateLayoutIfNeeded();
        parent.setLayoutBounds(Rectd{10.0, 10.0, 180.0, 130.0});
        child.layoutPositioning(Rectd{20.0, 20.0, 100.0, 40.0});
        child.setCanGetFocus(true);
    }

    View root;
    RecordingView& parent;
    RecordingComponent& child;
};

} // namespace

TEST_CASE("Handled Component events stop bubbling and retain capture", "[View][Events][Routing]") {
    EventFixture fixture;
    fixture.child.handler = [](const Event&) { return true; };

    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {30.0, 30.0}, MouseButton::Left));
    fixture.root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {150.0, 120.0}));
    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonUp, {150.0, 120.0}, MouseButton::Left));

    CHECK(fixture.child.call_count == 3);
    CHECK(fixture.parent.mouse_call_count == 0);
}

TEST_CASE("Unhandled Component events bubble and capture the handling ancestor",
          "[View][Events][Routing]") {
    EventFixture fixture;
    fixture.child.handler = [](const Event&) { return false; };
    fixture.parent.mouse_handler = [](const Event&) { return true; };

    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {30.0, 30.0}, MouseButton::Left));

    CHECK(fixture.child.call_count == 1);
    CHECK(fixture.parent.mouse_call_count == 1);
    CHECK(fixture.parent.last_mouse_event.mouse_pos_.x == 20.0);
    CHECK(fixture.parent.last_mouse_event.mouse_pos_.y == 20.0);

    fixture.root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {250.0, 200.0}));

    CHECK(fixture.child.call_count == 1);
    CHECK(fixture.parent.mouse_call_count == 2);
    CHECK(fixture.parent.last_mouse_event.mouse_pos_.x == 240.0);
    CHECK(fixture.parent.last_mouse_event.mouse_pos_.y == 190.0);

    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonUp, {250.0, 200.0}, MouseButton::Left));

    CHECK(fixture.parent.mouse_call_count == 3);
}

TEST_CASE("Unhandled View mouse down does not capture the pointer", "[View][Events][Capture]") {
    View root;
    auto& view = root.addChild<RecordingView>();
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 150.0});
    root.updateLayoutIfNeeded();
    view.setLayoutBounds(Rectd{10.0, 10.0, 180.0, 130.0});
    view.mouse_handler = [](const Event&) { return false; };

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {30.0, 30.0}, MouseButton::Left));
    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {250.0, 200.0}));

    CHECK(view.mouse_call_count == 1);
}

TEST_CASE("Unhandled keyboard events bubble from the focused Component",
          "[View][Events][Keyboard]") {
    EventFixture fixture;
    fixture.child.handler = [](const Event&) { return false; };
    fixture.parent.mouse_handler = [](const Event& event) {
        return event.type_ == EventType::MouseButtonDown;
    };
    fixture.parent.key_handler = [](const Event&) { return true; };

    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {30.0, 30.0}, MouseButton::Left));

    Event key_event;
    key_event.type_ = EventType::KeyDown;
    key_event.key_ = KeyCode::A;
    fixture.root.handleKeyEvent(key_event);

    CHECK(fixture.child.key_call_count == 1);
    CHECK(fixture.parent.key_call_count == 1);
    CHECK(fixture.parent.last_key_event.key_ == KeyCode::A);
}

TEST_CASE("Handled keyboard events do not bubble to parent Views", "[View][Events][Keyboard]") {
    EventFixture fixture;
    fixture.child.handler = [](const Event& event) {
        return event.type_ == EventType::KeyDown || event.type_ == EventType::MouseButtonDown;
    };
    fixture.parent.key_handler = [](const Event&) { return true; };

    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {30.0, 30.0}, MouseButton::Left));

    Event key_event;
    key_event.type_ = EventType::KeyDown;
    key_event.key_ = KeyCode::A;
    fixture.root.handleKeyEvent(key_event);

    CHECK(fixture.child.key_call_count == 1);
    CHECK(fixture.parent.key_call_count == 0);
}

TEST_CASE("Reentrant removal cannot leave a dangling mouse capture",
          "[View][Events][Capture][Lifetime]") {
    bool result = true;
    SECTION("handled removal") {
        result = true;
    }
    SECTION("unhandled removal") {
        result = false;
    }

    View root;
    auto& child = root.addChild<RemovingComponent>();
    child.owner = &root;
    child.remove_on_mouse_down = true;
    child.result = result;
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 150.0});
    root.updateLayoutIfNeeded();
    child.layoutPositioning(Rectd{20.0, 20.0, 100.0, 40.0});

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {30.0, 30.0}));
    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {30.0, 30.0}, MouseButton::Left));
    REQUIRE(root.elementCount_() == 0);

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {150.0, 120.0}));
    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonUp, {150.0, 120.0}, MouseButton::Left));
    CHECK(root.elementCount_() == 0);
}
