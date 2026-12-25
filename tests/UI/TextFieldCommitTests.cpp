#include <grain/UI/TextField.hpp>

#include "../../src/UI/TextFieldInputClient.hpp"

#include <grain/UI/View.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>

#include <cstdint>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace Grain;

namespace {

auto keyEvent(KeyCode key) -> Event {
    Event event;
    event.type_ = EventType::KeyDown;
    event.key_ = key;
    return event;
}

class CommitField final : public TextField {
  public:
    auto replaceRecorded(std::string_view text) -> bool {
        return replaceTextWithPolicy(text, TextHistoryPolicy::RecordReplacement);
    }

    auto mutationGenerationForTest() const noexcept -> std::uint64_t {
        return mutationGeneration();
    }

    int commit_count = 0;
    bool throw_on_commit = false;
    bool throw_allocation = false;
    bool nest_then_throw_allocation = false;
    std::vector<std::pair<bool, bool>> history_in_hook;

  protected:
    void onTextCommitted() override {
        ++commit_count;
        history_in_hook.emplace_back(canUndo(), canRedo());
        if (nest_then_throw_allocation) {
            nest_then_throw_allocation = false;
            setText("C");
            throw std::bad_alloc();
        }
        if (throw_allocation) {
            throw std::bad_alloc();
        }
        if (throw_on_commit) {
            throw std::runtime_error("commit");
        }
    }

    void scheduleCursorBlink() override {}
};

class ReentrantRedrawView final : public View {
  public:
    CommitField* field = nullptr;
    bool inject = false;

    void requestRedraw() override {
        View::requestRedraw();
        injectNestedEdit();
    }

    void requestRedraw(const Rectd& dirty_rect) override {
        View::requestRedraw(dirty_rect);
        injectNestedEdit();
    }

  private:
    void injectNestedEdit() {
        if (inject) {
            inject = false;
            field->setText("C");
        }
    }
};

class ThrowingRedrawView final : public View {
  public:
    int throw_remaining = 0;

    void requestRedraw() override {
        throwIfRequested();
        View::requestRedraw();
    }

    void requestRedraw(const Rectd& dirty_rect) override {
        throwIfRequested();
        View::requestRedraw(dirty_rect);
    }

  private:
    void throwIfRequested() {
        if (throw_remaining > 0) {
            --throw_remaining;
            throw std::runtime_error("redraw");
        }
    }
};

} // namespace

TEST_CASE("TextField commit hook runs after state and before text observers",
          "[TextField][Commit][Notifications]") {
    CommitField field;
    bool expected_history = false;
    int notification_count = 0;
    auto connection = field.textChanged.connect([&] {
        ++notification_count;
        CHECK(field.commit_count == notification_count);
        CHECK(field.canUndo() == expected_history);
    });

    field.setText("A");
    CHECK(field.text() == "A");
    CHECK(field.commit_count == 1);
    CHECK(notification_count == 1);
    CHECK_FALSE(field.canUndo());

    expected_history = true;
    field.setCursorToEnd();
    field.insertText("B");
    CHECK(field.text() == "AB");
    CHECK(field.commit_count == 2);
    CHECK(notification_count == 2);
    CHECK(field.canUndo());

    expected_history = false;
    field.setText("C");
    CHECK(field.text() == "C");
    CHECK(field.commit_count == 3);
    CHECK(notification_count == 3);
    CHECK_FALSE(field.canUndo());
}

TEST_CASE("TextField recorded replacement participates in undo and redo",
          "[TextField][Commit][Undo]") {
    CommitField field;
    field.setText("A");
    field.setCursorToEnd();
    field.insertText("B");
    REQUIRE(field.text() == "AB");
    REQUIRE(field.canUndo());

    const int committed = field.commit_count;
    CHECK(field.replaceRecorded("C"));
    CHECK(field.text() == "C");
    CHECK(field.commit_count == committed + 1);
    CHECK(field.cursorIndex() == 1);
    CHECK(field.canUndo());

    CHECK(field.undo());
    CHECK(field.text() == "AB");
    CHECK(field.cursorIndex() == 2);
    CHECK(field.commit_count == committed + 2);
    CHECK(field.canRedo());

    CHECK(field.redo());
    CHECK(field.text() == "C");
    CHECK(field.cursorIndex() == 1);
    CHECK(field.commit_count == committed + 3);
    CHECK(field.canUndo());

    const int unchanged_commits = field.commit_count;
    CHECK_FALSE(field.replaceRecorded("C"));
    CHECK_FALSE(field.replaceRecorded(std::string_view("\xF0\x28\x8C\x28", 4)));
    CHECK(field.commit_count == unchanged_commits);
}

TEST_CASE("TextField commit errors do not prevent committed notifications",
          "[TextField][Commit][Errors]") {
    CommitField field;
    field.throw_on_commit = true;
    int text_notifications = 0;
    int accessibility_notifications = 0;
    auto text_connection = field.textChanged.connect([&] { ++text_notifications; });
    auto accessibility_connection =
        field.accessibilityChanged.connect([&] { ++accessibility_notifications; });

    CHECK_THROWS_WITH(field.setText("A"), "commit");
    CHECK(field.text() == "A");
    CHECK(field.commit_count == 1);
    CHECK(text_notifications == 1);
    CHECK(accessibility_notifications == 1);

    field.throw_on_commit = false;
    CHECK_NOTHROW(field.setText("B"));
    CHECK(field.text() == "B");
    CHECK(text_notifications == 2);
    CHECK(accessibility_notifications == 2);
}

TEST_CASE("TextField same-text clear resets history silently and invalid input preserves it",
          "[TextField][Commit][Undo][Notifications]") {
    CommitField field;
    field.setText("A");
    field.setCursorToEnd();
    field.insertText("B");
    REQUIRE(field.text() == "AB");
    REQUIRE(field.canUndo());

    int notifications = 0;
    auto connection = field.textChanged.connect([&] { ++notifications; });
    const int commits = field.commit_count;
    field.setText("AB");
    CHECK(field.text() == "AB");
    CHECK_FALSE(field.canUndo());
    CHECK_FALSE(field.canRedo());
    CHECK(field.commit_count == commits);
    CHECK(notifications == 0);

    field.insertText("C");
    REQUIRE(field.text() == "ABC");
    REQUIRE(field.canUndo());
    field.setText("\xFF");
    CHECK(field.text() == "ABC");
    CHECK(field.canUndo());
    CHECK_FALSE(field.replaceRecorded("ABC"));
    CHECK(field.canUndo());
    CHECK(notifications == 1);
}

TEST_CASE("TextField Return notifies after numeric commit and select-all cleanup",
          "[TextField][Commit][Keyboard][Notifications]") {
    CommitField field;
    field.setNumberMode(true);
    field.setText("12.0");

    int value_notifications = 0;
    int text_notifications = 0;
    auto check_final_selection = [&] {
        CHECK(field.hasSelection());
        CHECK(field.selectionBegin() == 0);
        CHECK(field.selectionEnd() == field.textLength());
        CHECK(field.cursorIndex() == field.textLength());
    };
    auto value_connection = field.valueChanged.connect([&](FixValue) {
        ++value_notifications;
        check_final_selection();
    });
    auto text_connection = field.textChanged.connect([&] {
        ++text_notifications;
        check_final_selection();
    });

    CHECK(field.handleEvent(keyEvent(KeyCode::Enter)));
    CHECK(field.text() == "12");
    CHECK(field.valueAsInt32() == 12);
    CHECK(value_notifications == 1);
    CHECK(text_notifications == 1);
    check_final_selection();
}

TEST_CASE("TextField Return cleanup survives observers and preserves reentrant cursor edits",
          "[TextField][Commit][Keyboard][Errors][Reentrancy]") {
    CommitField field;
    field.setNumberMode(true);
    field.setText("12.0");

    SECTION("throwing value observer does not skip select-all or text delivery") {
        int text_notifications = 0;
        auto value_connection =
            field.valueChanged.connect([](FixValue) { throw std::runtime_error("value"); });
        auto text_connection = field.textChanged.connect([&] {
            ++text_notifications;
            CHECK(field.hasSelection());
            CHECK(field.selectionEnd() == field.textLength());
        });

        CHECK_THROWS_WITH(field.handleEvent(keyEvent(KeyCode::Enter)), "value");
        CHECK(text_notifications == 1);
        CHECK(field.hasSelection());
        CHECK(field.selectionBegin() == 0);
        CHECK(field.selectionEnd() == field.textLength());
    }

    SECTION("observer cursor edit happens after the built-in select-all") {
        auto value_connection = field.valueChanged.connect([&](FixValue) {
            CHECK(field.hasSelection());
            CHECK(field.setCursor(0));
        });

        CHECK(field.handleEvent(keyEvent(KeyCode::Enter)));
        CHECK(field.cursorIndex() == 0);
        CHECK_FALSE(field.hasSelection());
    }
}

TEST_CASE("TextField Escape and focus loss finish cleanup before commit notifications",
          "[TextField][Commit][Focus][IME][Notifications][Errors]") {
    SECTION("Escape normalization notifies after selection removal") {
        CommitField field;
        field.setNumberMode(true);
        field.setValueInt(1);
        field.setText("2");
        REQUIRE(field.setSelection(0, 1));

        auto connection = field.textChanged.connect([&] {
            CHECK_FALSE(field.hasSelection());
            CHECK(field.text() == "1");
        });
        CHECK(field.handleEvent(keyEvent(KeyCode::Escape)));
        CHECK(field.text() == "1");
        CHECK_FALSE(field.hasSelection());
    }

    SECTION("focus loss commits IME after cursor and selection reset") {
        CommitField field;
        field.setText("A");
        field.setFocused(true);
        field.setCursorToEnd();
        TextFieldInputClient client(field);
        REQUIRE(client.setMarkedText("B", {0, 0}, {1, 0}));

        int notifications = 0;
        auto connection = field.textChanged.connect([&] {
            ++notifications;
            CHECK(field.text() == "AB");
            CHECK(field.cursorIndex() == 0);
            CHECK_FALSE(field.hasSelection());
            CHECK_FALSE(field.cursorVisible());
        });

        field.setFocused(false);
        CHECK(field.text() == "AB");
        CHECK(field.cursorIndex() == 0);
        CHECK_FALSE(field.hasSelection());
        CHECK(notifications == 1);
    }

    SECTION("throwing IME commit observer does not skip focus cleanup") {
        CommitField field;
        field.setText("A");
        field.setFocused(true);
        field.setCursorToEnd();
        TextFieldInputClient client(field);
        REQUIRE(client.setMarkedText("B", {0, 0}, {1, 0}));
        auto connection = field.textChanged.connect([] { throw std::runtime_error("ime commit"); });

        CHECK_THROWS_WITH(field.setFocused(false), "ime commit");
        CHECK(field.text() == "AB");
        CHECK_FALSE(field.focused());
        CHECK(field.cursorIndex() == 0);
        CHECK_FALSE(field.hasSelection());
        CHECK_FALSE(field.cursorVisible());
    }
}

TEST_CASE("TextField redraw failure cannot strand the resignation notification batch",
          "[TextField][Commit][Focus][Errors][Redraw]") {
    ThrowingRedrawView root;
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    auto& field = root.addChild<CommitField>();
    field.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    field.setText("A");
    field.setFocused(true);
    field.setCursorToEnd();
    TextFieldInputClient client(field);
    REQUIRE(client.setMarkedText("B", {0, 0}, {1, 0}));

    int notifications = 0;
    auto connection = field.textChanged.connect([&] { ++notifications; });
    root.throw_remaining = 1;
    CHECK_THROWS_WITH(field.setFocused(false), "redraw");
    CHECK(field.text() == "AB");
    CHECK_FALSE(field.focused());
    CHECK(field.cursorIndex() == 0);

    const int commits = field.commit_count;
    const int notifications_before_retry = notifications;
    root.throw_remaining = 0;
    CHECK_NOTHROW(field.setText("C"));
    CHECK(field.text() == "C");
    CHECK(field.commit_count == commits + 1);
    CHECK(notifications == notifications_before_retry + 1);
}

TEST_CASE("TextField mode redraw failures do not skip delivery or wedge transitions",
          "[TextField][Commit][Errors][Redraw][Notifications]") {
    ThrowingRedrawView root;
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    auto& field = root.addChild<CommitField>();
    field.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    field.setText("1");

    std::vector<bool> modes;
    int accessibility_notifications = 0;
    auto mode_connection = field.numberModeChanged.connect([&](bool number_mode) {
        modes.push_back(number_mode);
        CHECK(field.accessibilityInfo().numeric_value.has_value() == number_mode);
    });
    auto accessibility_connection =
        field.accessibilityChanged.connect([&] { ++accessibility_notifications; });

    root.throw_remaining = 20;
    CHECK_THROWS_WITH(field.setNumberMode(true), "redraw");
    CHECK(modes == std::vector<bool>{true});
    CHECK(accessibility_notifications >= 1);
    CHECK(field.accessibilityInfo().numeric_value.has_value());
    CHECK(field.valueAsInt32() == 1);
    CHECK(field.text() == "1");

    root.throw_remaining = 0;
    CHECK_NOTHROW(field.setNumberMode(false));
    CHECK(modes == std::vector<bool>{true, false});
    CHECK_FALSE(field.accessibilityInfo().numeric_value.has_value());
}

TEST_CASE("TextField value payloads survive reentrant numeric edits",
          "[TextField][Commit][Notifications][Reentrancy]") {
    CommitField field;
    field.setNumberMode(true);
    field.setValueInt(1);

    std::vector<int32_t> values;
    std::vector<std::string> text_deliveries;
    bool injected = false;
    auto value_connection = field.valueChanged.connect([&](FixValue value) {
        values.push_back(value.asInt32());
        if (value.asInt32() == 2 && !injected) {
            injected = true;
            field.setValueInt(3);
            CHECK(field.valueAsInt32() == 3);
        }
    });
    auto text_connection = field.textChanged.connect(
        [&] { text_deliveries.push_back(std::string(field.text().view())); });

    field.setValueInt(2);

    CHECK(injected);
    CHECK(values == std::vector<int32_t>{2, 3});
    CHECK(text_deliveries.size() == 2);
    CHECK(field.valueAsInt32() == 3);
    CHECK(field.text() == "3");
}

TEST_CASE("TextField redraw reentrancy preserves independent notification handoffs",
          "[TextField][Commit][Notifications][Redraw][Reentrancy]") {
    ReentrantRedrawView root;
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    auto& field = root.addChild<CommitField>();
    root.field = &field;
    field.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    field.setText("A");

    field.commit_count = 0;
    int text_notifications = 0;
    std::vector<int> delivered_commits;
    auto text_connection = field.textChanged.connect([&] {
        ++text_notifications;
        delivered_commits.push_back(field.commit_count);
    });
    root.inject = true;
    CHECK_NOTHROW(field.setText("B"));
    CHECK(field.text() == "C");
    CHECK(text_notifications == 2);
    CHECK(delivered_commits == std::vector<int>{1, 2});

    CHECK_NOTHROW(field.setText("D"));
    CHECK(field.text() == "D");
    CHECK(text_notifications == 3);
    CHECK(delivered_commits == std::vector<int>{1, 2, 3});
}

TEST_CASE("TextField allocation rollback preserves Clear-policy history",
          "[TextField][Commit][Errors][Allocation][Undo]") {
    CommitField field;
    field.setText("A");
    field.setCursorToEnd();
    field.insertText("B");
    REQUIRE(field.text() == "AB");
    REQUIRE(field.canUndo());

    const bool could_redo = field.canRedo();
    const auto generation = field.mutationGenerationForTest();
    int text_notifications = 0;
    int accessibility_notifications = 0;
    auto text_connection = field.textChanged.connect([&] { ++text_notifications; });
    auto accessibility_connection =
        field.accessibilityChanged.connect([&] { ++accessibility_notifications; });

    field.throw_allocation = true;
    CHECK_THROWS_AS(field.setText("C"), std::bad_alloc);
    CHECK(field.text() == "AB");
    CHECK(field.canUndo());
    CHECK(field.canRedo() == could_redo);
    CHECK(field.mutationGenerationForTest() == generation);
    CHECK(text_notifications == 0);
    CHECK(accessibility_notifications == 0);

    field.throw_allocation = false;
    CHECK(field.undo());
    CHECK(field.text() == "A");
}

TEST_CASE("TextField nested edit survives an outer allocation failure after delivery",
          "[TextField][Commit][Errors][Allocation][Reentrancy]") {
    CommitField field;
    field.setText("A");
    field.commit_count = 0;
    field.nest_then_throw_allocation = true;

    CHECK_THROWS_AS(field.setText("B"), std::bad_alloc);
    CHECK(field.text() == "C");
    CHECK(field.commit_count == 2);
    CHECK_FALSE(field.canUndo());
    CHECK_FALSE(field.canRedo());
}

TEST_CASE("TextField history is committed before every commit hook",
          "[TextField][Commit][Undo][Notifications]") {
    CommitField field;
    field.setText("A");
    field.setCursorToEnd();
    field.insertText("B");
    REQUIRE(field.text() == "AB");
    REQUIRE_FALSE(field.history_in_hook.empty());
    CHECK(field.history_in_hook.back().first);
    CHECK_FALSE(field.history_in_hook.back().second);

    field.setText("C");
    REQUIRE_FALSE(field.history_in_hook.empty());
    CHECK_FALSE(field.history_in_hook.back().first);
    CHECK_FALSE(field.history_in_hook.back().second);
}

TEST_CASE("TextField allocation rollback restores undo and redo indexes",
          "[TextField][Commit][Errors][Allocation][Undo]") {
    CommitField field;
    field.setText("A");
    field.setCursorToEnd();
    field.insertText("B");
    REQUIRE(field.text() == "AB");
    REQUIRE(field.canUndo());
    REQUIRE_FALSE(field.canRedo());

    auto generation = field.mutationGenerationForTest();
    field.throw_allocation = true;
    CHECK_THROWS_AS(field.undo(), std::bad_alloc);
    CHECK(field.text() == "AB");
    CHECK(field.canUndo());
    CHECK_FALSE(field.canRedo());
    CHECK(field.mutationGenerationForTest() == generation);

    field.throw_allocation = false;
    REQUIRE(field.undo());
    REQUIRE(field.text() == "A");
    REQUIRE_FALSE(field.canUndo());
    REQUIRE(field.canRedo());

    generation = field.mutationGenerationForTest();
    field.throw_allocation = true;
    CHECK_THROWS_AS(field.redo(), std::bad_alloc);
    CHECK(field.text() == "A");
    CHECK_FALSE(field.canUndo());
    CHECK(field.canRedo());
    CHECK(field.mutationGenerationForTest() == generation);

    field.throw_allocation = false;
    CHECK(field.redo());
    CHECK(field.text() == "AB");
}

TEST_CASE("TextField no-op numeric normalization still invalidates plain-text history",
          "[TextField][Commit][Undo][Numeric]") {
    CommitField field;
    field.setValueInt(1);
    field.setCursorToEnd();
    field.insertText("2");
    REQUIRE(field.text() == "12");
    REQUIRE(field.undo());
    REQUIRE(field.text() == "1");
    REQUIRE(field.canRedo());

    field.setNumberMode(true);
    CHECK(field.text() == "1");
    CHECK(field.valueAsInt32() == 1);
    CHECK_FALSE(field.canUndo());
    CHECK_FALSE(field.canRedo());
    CHECK_FALSE(field.redo());
    CHECK(field.text() == "1");
    CHECK(field.valueAsInt32() == 1);
}

TEST_CASE("TextField reentrant edits preserve per-commit accessibility order",
          "[TextField][Commit][Notifications][Reentrancy]") {
    CommitField field;
    field.setText("A");
    field.setCursorToEnd();

    bool inserted = false;
    std::vector<std::string> events;
    auto text_connection = field.textChanged.connect([&] {
        events.emplace_back("text");
        if (!inserted) {
            inserted = true;
            field.insertText("B");
        }
    });
    auto accessibility_connection =
        field.accessibilityChanged.connect([&] { events.emplace_back("accessibility"); });

    field.insertText("C");

    CHECK(field.text() == "ACB");
    CHECK(events == std::vector<std::string>{"text", "accessibility", "text", "accessibility"});
}
