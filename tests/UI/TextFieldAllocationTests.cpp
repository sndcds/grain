#include <grain/UI/ComboBox.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <new>
#include <string>
#include <vector>

using namespace Grain;

namespace {

class AllocationComboBox final : public ComboBox {
  public:
    using ComboBox::ComboBox;

    void beginBatch() noexcept {
        beginNotificationBatch();
    }
    auto endBatch() -> bool {
        return endNotificationBatch();
    }

    int fail_reservations = 0;
    int skip_reservations = 0;

  protected:
    auto reserveEditNotification() -> EditNotificationReservation override {
        if (skip_reservations > 0) {
            --skip_reservations;
            return TextField::reserveEditNotification();
        }
        if (fail_reservations > 0) {
            --fail_reservations;
            throw std::bad_alloc();
        }
        return TextField::reserveEditNotification();
    }

    void scheduleCursorBlink() override {}
};

auto item(SelectionItemId id, const char* label) -> SelectionItem {
    SelectionItem result;
    result.id = id;
    result.label = label;
    return result;
}

TEST_CASE("TextField notification reservation failure is atomic before mutation",
          "[TextField][ComboBox][Errors][Allocation][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "Alpha"), item(2, "Beta")}));
    AllocationComboBox combo(model);
    combo.setText("Alpha");
    REQUIRE(combo.selectedId() == 1);

    int text_notifications = 0;
    auto text_connection = combo.textChanged.connect([&] { ++text_notifications; });
    combo.fail_reservations = 1;

    CHECK_THROWS_AS(combo.setText("Custom"), std::bad_alloc);
    CHECK(combo.text() == "Alpha");
    CHECK(combo.selectedId() == 1);
    CHECK(model.selectedId() == 1);
    CHECK(text_notifications == 0);
    CHECK(combo.fail_reservations == 0);

    CHECK_NOTHROW(combo.setText("Custom"));
    CHECK(combo.text() == "Custom");
    CHECK_FALSE(combo.selectedId().has_value());
    CHECK_FALSE(model.selectedId().has_value());
    CHECK(text_notifications == 1);
}

TEST_CASE("TextField repeated reservation failures preserve batched numeric notifications",
          "[TextField][ComboBox][Errors][Allocation][Notifications][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "1"), item(2, "2"), item(3, "3")}));
    AllocationComboBox combo(model);
    combo.setNumberMode(true);
    combo.setValueInt(1);
    REQUIRE(combo.selectedId() == 1);

    std::vector<std::int32_t> values;
    int text_notifications = 0;
    auto value_connection =
        combo.valueChanged.connect([&](FixValue value) { values.push_back(value.asInt32()); });
    auto text_connection = combo.textChanged.connect([&] { ++text_notifications; });

    combo.fail_reservations = 2;
    combo.beginBatch();
    CHECK_THROWS_AS(combo.setValueInt(2), std::bad_alloc);
    CHECK_THROWS_AS(combo.setValueInt(3), std::bad_alloc);
    CHECK(combo.valueAsInt32() == 1);
    CHECK(combo.text() == "1");
    CHECK(combo.selectedId() == 1);
    static_cast<void>(combo.endBatch());
    CHECK(values.empty());
    CHECK(text_notifications == 0);
    CHECK(combo.fail_reservations == 0);

    combo.beginBatch();
    combo.setValueInt(2);
    combo.setValueInt(3);
    static_cast<void>(combo.endBatch());

    CHECK(values == std::vector<std::int32_t>{2, 3});
    CHECK(text_notifications == 2);
    CHECK(combo.valueAsInt32() == 3);
    CHECK(combo.text() == "3");
    CHECK(combo.selectedId() == 3);
    CHECK(model.selectedId() == 3);
}

TEST_CASE("TextField mode normalization reservation fails before mode publication",
          "[TextField][ComboBox][Errors][Allocation][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "1"), item(2, "2")}));
    AllocationComboBox combo(model);
    combo.setText("2");
    REQUIRE(combo.valueAsInt32() == 0);

    int mode_notifications = 0;
    auto mode_connection = combo.numberModeChanged.connect([&](bool) { ++mode_notifications; });
    combo.fail_reservations = 1;
    CHECK_THROWS_AS(combo.setNumberMode(true), std::bad_alloc);
    CHECK_FALSE(combo.accessibilityInfo().numeric_value.has_value());
    CHECK(combo.valueAsInt32() == 0);
    CHECK(combo.text() == "2");
    CHECK(mode_notifications == 0);

    CHECK_NOTHROW(combo.setNumberMode(true));
    CHECK(combo.accessibilityInfo().numeric_value.has_value());
    CHECK(combo.valueAsInt32() == 2);
    CHECK(combo.text() == "2");
    CHECK(mode_notifications == 1);
}

TEST_CASE("TextField range normalization reservation fails before range publication",
          "[TextField][ComboBox][Errors][Allocation][Reentrancy]") {
    SelectionModel model;
    REQUIRE(model.setItems({item(1, "1"), item(2, "2"), item(3, "3")}));
    AllocationComboBox combo(model);
    combo.setNumberMode(true);
    combo.setValueRangeInt32(0, 10);
    combo.setValueInt(1);
    REQUIRE(combo.selectedId() == 1);

    combo.skip_reservations = 1;
    combo.fail_reservations = 1;
    CHECK_THROWS_AS(combo.setValueRangeInt32(2, 3), std::bad_alloc);
    CHECK(combo.minimum().asInt32() == 0);
    CHECK(combo.maximum().asInt32() == 10);
    CHECK(combo.valueAsInt32() == 1);
    CHECK(combo.text() == "1");
    CHECK(combo.selectedId() == 1);

    CHECK_NOTHROW(combo.setValueRangeInt32(2, 3));
    CHECK(combo.minimum().asInt32() == 2);
    CHECK(combo.maximum().asInt32() == 3);
    CHECK(combo.valueAsInt32() == 2);
    CHECK(combo.text() == "2");
    CHECK(combo.selectedId() == 2);
}

} // namespace
