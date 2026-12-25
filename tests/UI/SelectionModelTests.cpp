#include <grain/UI/SelectionModel.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace Grain;

namespace {

auto item(SelectionItemId id, std::string label, bool enabled = true) -> SelectionItem {
    SelectionItem result;
    result.id = id;
    result.label = std::move(label);
    result.enabled = enabled;
    return result;
}

auto separator() -> SelectionItem {
    SelectionItem result;
    result.separator = true;
    return result;
}

class ThrowOnCopySlot {
  public:
    explicit ThrowOnCopySlot(bool& throw_on_copy) noexcept : throw_on_copy_(&throw_on_copy) {}
    ThrowOnCopySlot(const ThrowOnCopySlot& other) noexcept(false)
        : throw_on_copy_(other.throw_on_copy_) {
        if (*throw_on_copy_) {
            *throw_on_copy_ = false;
            throw std::runtime_error("snapshot copy");
        }
    }
    ThrowOnCopySlot(ThrowOnCopySlot&&) noexcept = default;
    auto operator=(const ThrowOnCopySlot&) -> ThrowOnCopySlot& = default;
    auto operator=(ThrowOnCopySlot&&) noexcept -> ThrowOnCopySlot& = default;

    void operator()() const noexcept {}

  private:
    bool* throw_on_copy_;
};

} // namespace

namespace Grain {

class SelectionModelTestAccess {
  public:
    template <typename Slot> static auto connectIdle(SelectionModel& model, Slot&& slot) {
        return model.connectIdleSynchronizer(std::forward<Slot>(slot));
    }

    static auto isMutating(const SelectionModel& model) noexcept -> bool {
        return model.isMutating();
    }
};

} // namespace Grain

TEST_CASE("SelectionModel validates complete snapshots before mutation",
          "[SelectionModel][Errors]") {
    SelectionModel model;
    int items_notifications = 0;
    int selection_notifications = 0;
    auto items_connection = model.itemsChanged.connect([&] { ++items_notifications; });
    auto selection_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId>) { ++selection_notifications; });

    CHECK_FALSE(model.setItems({item(1, "A"), item(1, "Duplicate")}));
    CHECK_FALSE(model.setItems({item(0, "Zero")}));
    CHECK_FALSE(model.setItems({SelectionItem{.id = 1, .separator = true}}));
    CHECK(model.items().empty());
    CHECK_FALSE(model.selectedId().has_value());
    CHECK(items_notifications == 0);
    CHECK(selection_notifications == 0);

    CHECK(model.setItems({item(1, "A"), separator(), item(2, "B")}));
    CHECK(model.items().size() == 3);
    CHECK(items_notifications == 1);
}

TEST_CASE("SelectionModel selection is exclusive optional and no-op aware",
          "[SelectionModel][Notifications]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "A"), separator(), item(2, "B"), item(3, "Disabled", false)}));

    std::vector<std::optional<SelectionItemId>> selections;
    auto connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId> id) { selections.push_back(id); });

    CHECK(model.select(1));
    CHECK(model.selectedId() == 1);
    CHECK(model.selectedIndex() == 0);
    CHECK(model.select(1));
    REQUIRE(selections.size() == 1);
    CHECK(selections[0] == 1);

    CHECK(model.select(2));
    CHECK(model.selectedId() == 2);
    CHECK(model.selectedIndex() == 2);
    REQUIRE(selections.size() == 2);
    CHECK(selections[1] == 2);

    CHECK(model.select(1));
    CHECK(model.selectedId() == 1);
    REQUIRE(selections.size() == 3);
    CHECK(selections[2] == 1);

    CHECK_FALSE(model.select(3));
    CHECK_FALSE(model.select(99));
    CHECK_FALSE(model.select(0));
    CHECK(model.selectedId() == 1);
    CHECK(selections.size() == 3);

    CHECK(model.clearSelection());
    CHECK_FALSE(model.selectedId().has_value());
    CHECK_FALSE(model.selectedIndex().has_value());
    REQUIRE(selections.size() == 4);
    CHECK_FALSE(selections[3].has_value());

    CHECK(model.clearSelection());
    CHECK(selections.size() == 4);
}

TEST_CASE("SelectionModel dynamic snapshots preserve identity and reconcile removal",
          "[SelectionModel][Dynamic]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "A"), item(2, "B")}));
    REQUIRE(model.select(2));

    int items_notifications = 0;
    int selection_notifications = 0;
    auto items_connection = model.itemsChanged.connect([&] { ++items_notifications; });
    auto selection_connection = model.selectionChanged.connect(
        [&](std::optional<SelectionItemId>) { ++selection_notifications; });

    CHECK(model.setItems({item(2, "B"), item(4, "C"), item(1, "A")}));
    CHECK(model.selectedId() == 2);
    CHECK(model.selectedIndex() == 0);
    CHECK(items_notifications == 1);
    CHECK(selection_notifications == 0);

    CHECK(model.setItems({item(2, "B"), item(4, "C"), item(1, "A")}));
    CHECK(items_notifications == 1);
    CHECK(selection_notifications == 0);

    CHECK(model.setItems({item(4, "C"), item(1, "A")}));
    CHECK_FALSE(model.selectedId().has_value());
    CHECK(items_notifications == 2);
    CHECK(selection_notifications == 1);

    REQUIRE(model.select(1));
    CHECK(model.setItems({item(4, "C"), item(1, "A", false)}));
    CHECK_FALSE(model.selectedId().has_value());
    CHECK(items_notifications == 3);
    CHECK(selection_notifications == 3);
}

TEST_CASE("SelectionModel defers nested mutations in FIFO order",
          "[SelectionModel][Notifications][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "A"), item(2, "B")}));
    REQUIRE(model.select(1));

    std::vector<std::string> events;
    bool queued_select = false;
    bool queued_clear = false;
    auto items_connection = model.itemsChanged.connect([&] {
        events.push_back("items");
        if (!queued_select) {
            queued_select = true;
            CHECK(model.selectedId() == 1);
            CHECK(model.select(2));
            CHECK(model.selectedId() == 1);
        }
    });
    auto selection_connection =
        model.selectionChanged.connect([&](std::optional<SelectionItemId> id) {
            events.push_back(id.has_value() ? "select" + std::to_string(*id) : "clear");
            if (id == 2 && !queued_clear) {
                queued_clear = true;
                CHECK(model.clearSelection());
                CHECK(model.selectedId() == 2);
            }
        });

    CHECK(model.setItems({item(1, "A"), item(2, "B"), item(3, "C")}));
    CHECK(queued_select);
    CHECK(queued_clear);
    CHECK_FALSE(model.selectedId().has_value());
    CHECK(events == std::vector<std::string>{"items", "select2", "clear"});
}

TEST_CASE("SelectionModel drains queued mutations before rethrowing the first error",
          "[SelectionModel][Notifications][Errors]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "A"), item(2, "B")}));
    REQUIRE(model.select(1));

    int items_calls = 0;
    int selection_calls = 0;
    bool queue_select = true;
    auto items_connection = model.itemsChanged.connect([&]() -> void {
        ++items_calls;
        if (queue_select) {
            queue_select = false;
            CHECK(model.select(2));
        }
        throw std::runtime_error("items");
    });
    auto selection_connection =
        model.selectionChanged.connect([&](std::optional<SelectionItemId>) -> void {
            ++selection_calls;
            throw std::runtime_error("selection");
        });

    CHECK_THROWS_WITH(model.setItems({item(2, "B"), item(3, "C")}), "items");
    CHECK(model.selectedId() == 2);
    CHECK(items_calls == 1);
    CHECK(selection_calls == 2);

    items_connection.disconnect();
    selection_connection.disconnect();
    CHECK_NOTHROW(model.clearSelection());
    CHECK_FALSE(model.selectedId().has_value());
}

TEST_CASE("SelectionModel snapshot copy failure resets the drain state",
          "[SelectionModel][Errors][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "A"), item(2, "B")}));

    bool throw_on_copy = false;
    auto connection = SelectionModelTestAccess::connectIdle(model, ThrowOnCopySlot(throw_on_copy));
    throw_on_copy = true;

    CHECK_THROWS_WITH(model.select(1), "snapshot copy");
    CHECK(model.selectedId() == 1);
    CHECK_FALSE(SelectionModelTestAccess::isMutating(model));

    CHECK_NOTHROW(model.select(2));
    CHECK(model.selectedId() == 2);
    CHECK_FALSE(SelectionModelTestAccess::isMutating(model));
}
