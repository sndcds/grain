#include <catch2/catch_test_macros.hpp>

#include <grain/UI/TextEditor.hpp>
#include <grain/UI/View.hpp>

#include <utility>

using namespace Grain;

namespace {

auto mouseEvent(EventType type, Vec2d position, MouseButton button = MouseButton::None) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = button;
    if (type == EventType::MouseButtonDown) {
        event.mouse_click_count_ = 1;
    }
    return event;
}

struct EditorFixture {
    EditorFixture() : editor(root.addChild<TextEditor>()) {
        Text::TextDocument document;
        document.assign("Hello world");
        editor.setDocument(std::move(document));

        root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
        root.updateLayoutIfNeeded();
        editor.layoutPositioning(Rectd{0.0, 0.0, 200.0, 100.0});
    }

    View root;
    TextEditor& editor;
};

} // namespace

TEST_CASE("TextEditor mouse selection is cancelled on focus loss and hiding",
          "[TextEditor][Lifecycle]") {
    EditorFixture fixture;
    auto& editor = fixture.editor;
    auto& root = fixture.root;

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {10.0, 10.0}, MouseButton::Left));
    REQUIRE(editor.controller().mouseSelecting());

    Event focus_lost;
    focus_lost.type_ = EventType::WindowFocusLost;
    root.handleEvent(focus_lost);

    CHECK_FALSE(editor.controller().mouseSelecting());

    root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {10.0, 10.0}, MouseButton::Left));
    REQUIRE(editor.controller().mouseSelecting());

    editor.setVisible(false);
    CHECK_FALSE(editor.controller().mouseSelecting());

    editor.setVisible(true);

    const auto cursor = editor.controller().state().cursor;
    const auto selection = editor.controller().state().selection;

    root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {50.0, 10.0}));

    CHECK(editor.controller().state().cursor == cursor);
    CHECK(editor.controller().state().selection == selection);
    CHECK_FALSE(editor.controller().mouseSelecting());
}
