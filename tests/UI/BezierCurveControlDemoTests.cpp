#include "../../demo/UserInterfaceDemo/ContentPage.hpp"
#include "../../demo/UserInterfaceDemo/DemoStyles.hpp"
#include "../../demo/UserInterfaceDemo/PageFactories.hpp"

#include <grain/UI/BezierCurveControl.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/CheckBox.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/View.hpp>

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <string>

using namespace Grain;
using namespace Grain::UserInterfaceDemo;

TEST_CASE(
    "BezierCurveControl demo page exposes editing presets appearance and lifetime",
    "[BezierCurveControl][Demo][Accessibility]"
) {
    auto page = makeBezierCurveControlPage();
    REQUIRE(page != nullptr);
    DemoStyles styles;
    View root;
    page->build(root, styles);

    BezierCurveControl* control = nullptr;
    Label* feedback = nullptr;
    std::map<std::string, Button*> buttons;
    std::map<std::string, CheckBox*> checkboxes;
    int control_count = 0;
    root.traverse([&](UIElement& element) {
        if (auto* bezier_candidate = dynamic_cast<BezierCurveControl*>(element.asComponent())) {
            control = bezier_candidate;
            ++control_count;
        }
        if (auto* checkbox_candidate = dynamic_cast<CheckBox*>(element.asComponent())) {
            checkboxes[checkbox_candidate->title()] = checkbox_candidate;
        } else if (auto* button_candidate = dynamic_cast<Button*>(element.asComponent())) {
            buttons[button_candidate->title()] = button_candidate;
        }
        if (auto* label_candidate = dynamic_cast<Label*>(element.asComponent());
            label_candidate != nullptr && label_candidate->text().rfind("Points ", 0) == 0) {
            feedback = label_candidate;
        }
        return true;
    });

    REQUIRE(control_count == 1);
    REQUIRE(control != nullptr);
    REQUIRE(feedback != nullptr);
    REQUIRE(buttons.contains("Legacy"));
    REQUIRE(buttons.contains("Linear"));
    REQUIRE(buttons.contains("Smooth"));
    REQUIRE(buttons.contains("Fit"));
    REQUIRE(checkboxes.contains("Grid"));
    REQUIRE(checkboxes.contains("Keyboard"));
    REQUIRE(checkboxes.contains("Thick curve"));
    REQUIRE(checkboxes.contains("Disabled"));
    REQUIRE(checkboxes.contains("Hidden"));

    const auto& curve = control->bezierValueCurve();
    REQUIRE(curve != nullptr);
    REQUIRE(curve->pointCount() == 4);
    CHECK(control->range().min_x_ == 0.0);
    CHECK(control->range().max_x_ == 510.0);
    CHECK(control->range().min_y_ == 190.0);
    CHECK(control->range().max_y_ == 410.0);
    CHECK(feedback->text().find("Points 4") != std::string::npos);
    CHECK(control->accessibilityLabel() == "Bezier curve points");
    CHECK(control->accessibilityHint().find("split") != std::string::npos);
    CHECK(control->accessibilityHint().find("Alt-drag") != std::string::npos);

    buttons["Smooth"]->click();
    for (const auto& point : curve->points()) {
        CHECK(point.pointType() == BezierCurveControl::PointType::Smooth2);
    }
    buttons["Linear"]->click();
    for (const auto& point : curve->points()) {
        CHECK(point.pointType() == BezierCurveControl::PointType::Linear);
    }

    checkboxes["Grid"]->setChecked(false);
    checkboxes["Keyboard"]->setChecked(true);
    checkboxes["Thick curve"]->setChecked(true);
    CHECK_FALSE(control->bezierCurveStyle().grid_visible);
    CHECK(control->showKeyboard());
    CHECK(control->bezierCurveStyle().curve_width == 4.0);

    buttons["Fit"]->click();
    CHECK(control->range().min_x_ != 0.0);
    buttons["Legacy"]->click();
    REQUIRE(curve->pointCount() == 4);
    CHECK(control->range().min_x_ == 0.0);
    CHECK(control->range().max_x_ == 510.0);
    CHECK(curve->pointAtIndex(0)->pointType() == BezierCurveControl::PointType::Linear);
    CHECK(curve->pointAtIndex(2)->pointType() == BezierCurveControl::PointType::Smooth2);

    checkboxes["Disabled"]->setChecked(true);
    CHECK_FALSE(control->enabled());
    CHECK_FALSE(buttons["Linear"]->enabled());
    CHECK_FALSE(checkboxes["Grid"]->enabled());
    checkboxes["Disabled"]->setChecked(false);
    CHECK(control->enabled());

    checkboxes["Hidden"]->setChecked(true);
    CHECK_FALSE(control->visible());
    CHECK_FALSE(buttons["Smooth"]->visible());
    checkboxes["Hidden"]->setChecked(false);
    CHECK(control->visible());

    // Keep the page and its shared model alive until widget teardown finishes.
    page->prepareForDestruction();
    root.removeAllChildren();
    page.reset();
}
