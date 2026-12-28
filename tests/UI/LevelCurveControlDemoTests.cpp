#include "../../demo/UserInterfaceDemo/ContentPage.hpp"
#include "../../demo/UserInterfaceDemo/DemoStyles.hpp"
#include "../../demo/UserInterfaceDemo/PageFactories.hpp"

#include <grain/UI/Button.hpp>
#include <grain/UI/CheckBox.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/LevelCurveControl.hpp>
#include <grain/UI/View.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <string>

using namespace Grain;
using namespace Grain::UserInterfaceDemo;

TEST_CASE(
    "LevelCurveControl demo page exposes presets appearance feedback and state controls",
    "[LevelCurveControl][Demo][Accessibility]"
) {
    auto page = makeLevelCurveControlPage();
    REQUIRE(page != nullptr);
    DemoStyles styles;
    View root;
    page->build(root, styles);

    LevelCurveControl* control = nullptr;
    Label* feedback = nullptr;
    std::map<std::string, Button*> buttons;
    std::map<std::string, CheckBox*> checkboxes;
    int control_count = 0;
    root.traverse([&](UIElement& element) {
        if (auto* candidate = dynamic_cast<LevelCurveControl*>(element.asComponent())) {
            control = candidate;
            ++control_count;
        }
        if (auto* checkbox_candidate = dynamic_cast<CheckBox*>(element.asComponent())) {
            checkboxes[checkbox_candidate->title()] = checkbox_candidate;
        } else if (auto* button_candidate = dynamic_cast<Button*>(element.asComponent())) {
            buttons[button_candidate->title()] = button_candidate;
        }
        if (auto* candidate = dynamic_cast<Label*>(element.asComponent());
            candidate != nullptr && candidate->text().rfind("y1 ", 0) == 0) {
            feedback = candidate;
        }
        return true;
    });

    REQUIRE(control_count == 1);
    REQUIRE(control != nullptr);
    REQUIRE(feedback != nullptr);
    control->layoutPositioning(Rectd{0.0, 0.0, 420.0, 240.0});
    CHECK(control->style().element.padding.left == Catch::Approx(8.0));
    CHECK(control->style().element.padding.top == Catch::Approx(8.0));
    const auto curve_rect = control->curveRect();
    CHECK(curve_rect.x >= 8.0);
    CHECK(curve_rect.y >= 8.0);
    CHECK(curve_rect.right() <= 420.0 - 8.0);
    CHECK(curve_rect.bottom() <= 240.0 - 8.0);
    REQUIRE(buttons.contains("Linear"));
    REQUIRE(buttons.contains("Smooth"));
    REQUIRE(buttons.contains("Reset"));
    REQUIRE(checkboxes.contains("Control lines"));
    REQUIRE(checkboxes.contains("Points"));
    REQUIRE(checkboxes.contains("Thick curve"));
    REQUIRE(checkboxes.contains("Disabled"));
    REQUIRE(checkboxes.contains("Hidden"));

    CHECK(*control->levelCurve() == LevelCurve{});
    CHECK(control->accessibilityLabel() == "Level curve points");
    CHECK(control->accessibilityHint().find("arrows nudge") != std::string::npos);
    CHECK(feedback->text().find("x2 0.33") != std::string::npos);
    CHECK(feedback->text().find("No selected point") != std::string::npos);

    buttons["Smooth"]->click();
    CHECK(control->levelCurve()->x2() == Catch::Approx(0.5));
    CHECK(control->levelCurve()->y2() == 0.0);
    CHECK(control->levelCurve()->x3() == Catch::Approx(0.5));
    CHECK(control->levelCurve()->y3() == 1.0);
    CHECK(
        control->levelCurve()->toIntArray(10000)
        == std::array<std::int32_t, 6>{0, 5000, 0, 5000, 10000, 10000}
    );
    CHECK(feedback->text().find("x2 0.50") != std::string::npos);

    buttons["Linear"]->click();
    CHECK(control->levelCurve()->x2() == Catch::Approx(1.0 / 3.0));
    CHECK(control->levelCurve()->y2() == Catch::Approx(1.0 / 3.0));
    CHECK(control->levelCurve()->x3() == Catch::Approx(2.0 / 3.0));
    CHECK(control->levelCurve()->y3() == Catch::Approx(2.0 / 3.0));

    REQUIRE(control->performAccessibilityAction(AccessibilityAction::Press));
    CHECK(control->selectedPointIndex() == 0);
    CHECK(feedback->text().find("Point 1") != std::string::npos);

    checkboxes["Control lines"]->setChecked(false);
    checkboxes["Points"]->setChecked(false);
    checkboxes["Thick curve"]->setChecked(true);
    CHECK_FALSE(control->levelCurveStyle().control_lines_visible);
    CHECK_FALSE(control->levelCurveStyle().points_visible);
    CHECK(control->levelCurveStyle().curve_width == Catch::Approx(4.0));

    buttons["Reset"]->click();
    CHECK(*control->levelCurve() == LevelCurve{});

    checkboxes["Disabled"]->setChecked(true);
    CHECK_FALSE(control->enabled());
    CHECK_FALSE(buttons["Linear"]->enabled());
    CHECK_FALSE(checkboxes["Control lines"]->enabled());
    checkboxes["Disabled"]->setChecked(false);
    CHECK(control->enabled());

    checkboxes["Hidden"]->setChecked(true);
    CHECK_FALSE(control->visible());
    CHECK_FALSE(buttons["Smooth"]->visible());
    checkboxes["Hidden"]->setChecked(false);
    CHECK(control->visible());

    // Keep the page alive until its complete widget hierarchy has been destroyed.
    page->prepareForDestruction();
    root.removeAllChildren();
    page.reset();
}
