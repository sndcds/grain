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
    REQUIRE(buttons.contains("Types"));
    REQUIRE(buttons.contains("Fit"));
    REQUIRE(buttons.contains("Undo"));
    REQUIRE(buttons.contains("Redo"));
    REQUIRE(buttons.contains("Decay none"));
    REQUIRE(buttons.contains("Decay point 2"));
    REQUIRE(buttons.contains("Decay point 3"));
    REQUIRE(buttons.contains("Max X 510"));
    REQUIRE(buttons.contains("Max X 255"));
    REQUIRE(checkboxes.contains("Grid"));
    REQUIRE(checkboxes.contains("Keyboard"));
    REQUIRE(checkboxes.contains("Thick curve"));
    REQUIRE(checkboxes.contains("Fixed start"));
    REQUIRE(checkboxes.contains("Fixed end"));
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
    CHECK(feedback->text().find("Undo 0/5") != std::string::npos);
    CHECK(feedback->text().find("Redo 0/5") != std::string::npos);
    CHECK(control->accessibilityLabel() == "Bezier curve points");
    CHECK(control->accessibilityHint().find("split") != std::string::npos);
    CHECK(control->accessibilityHint().find("Alt-drag") != std::string::npos);
    CHECK(control->accessibilityHint().find("ringed circle") != std::string::npos);
    CHECK(checkboxes["Fixed start"]->checked());
    REQUIRE(curve->pointAtIndex(0) != nullptr);
    CHECK(curve->pointAtIndex(0)->isXFixed());
    CHECK(curve->pointAtIndex(0)->isYFixed());
    CHECK(curve->decayBeginIndex() == 1);
    REQUIRE(curve->pointAtIndex(1) != nullptr);
    CHECK(curve->pointAtIndex(1)->isDecayBegin());
    CHECK(feedback->text().find("Start fixed") != std::string::npos);
    CHECK(feedback->text().find("Decay 2") != std::string::npos);

    buttons["Decay point 3"]->click();
    CHECK(curve->decayBeginIndex() == 2);
    CHECK_FALSE(curve->pointAtIndex(1)->isDecayBegin());
    REQUIRE(curve->pointAtIndex(2) != nullptr);
    CHECK(curve->pointAtIndex(2)->isDecayBegin());
    CHECK(feedback->text().find("Decay 3") != std::string::npos);
    buttons["Decay none"]->click();
    CHECK(curve->decayBeginIndex() == -1);
    CHECK(feedback->text().find("Decay none") != std::string::npos);
    buttons["Decay point 2"]->click();
    CHECK(curve->decayBeginIndex() == 1);
    checkboxes["Fixed start"]->setChecked(false);
    CHECK_FALSE(curve->pointAtIndex(0)->isXFixed());
    CHECK_FALSE(curve->pointAtIndex(0)->isYFixed());
    CHECK(feedback->text().find("Start free") != std::string::npos);
    checkboxes["Fixed start"]->setChecked(true);
    CHECK(curve->pointAtIndex(0)->isXFixed());
    CHECK(curve->pointAtIndex(0)->isYFixed());
    CHECK_FALSE(curve->pointAtIndex(curve->pointCount() - 1)->isXFixed());
    checkboxes["Fixed end"]->setChecked(true);
    CHECK(curve->pointAtIndex(curve->pointCount() - 1)->isXFixed());
    CHECK(feedback->text().find("End fixed") != std::string::npos);
    checkboxes["Fixed end"]->setChecked(false);

    control->clearHistory();
    CHECK(control->undoSteps() == 0);
    buttons["Smooth"]->click();
    for (const auto& point : curve->points()) {
        CHECK(point.pointType() == BezierCurveControl::PointType::Smooth2);
    }
    CHECK(control->undoSteps() == 1);
    CHECK(feedback->text().find("Undo 1/5") != std::string::npos);
    buttons["Undo"]->click();
    CHECK(control->redoSteps() == 1);
    CHECK(curve->pointAtIndex(0)->pointType() == BezierCurveControl::PointType::Linear);
    CHECK(curve->pointAtIndex(2)->pointType() == BezierCurveControl::PointType::Smooth2);
    buttons["Redo"]->click();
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

    buttons["Max X 255"]->click();
    CHECK(control->range().max_x_ == 255.0);
    buttons["Legacy"]->click();
    CHECK(control->range().max_x_ == 255.0);
    buttons["Max X 510"]->click();
    CHECK(control->range().max_x_ == 510.0);

    REQUIRE(control->selectAllPoints());
    CHECK(control->selectedPointsCount() > 0);
    checkboxes["Disabled"]->setChecked(true);
    CHECK_FALSE(control->enabled());
    CHECK(control->selectedPointsCount() == 0);
    CHECK_FALSE(buttons["Linear"]->enabled());
    CHECK_FALSE(buttons["Types"]->enabled());
    CHECK_FALSE(buttons["Undo"]->enabled());
    CHECK_FALSE(checkboxes["Grid"]->enabled());
    checkboxes["Disabled"]->setChecked(false);
    CHECK(control->enabled());

    checkboxes["Hidden"]->setChecked(true);
    CHECK_FALSE(control->visible());
    CHECK_FALSE(buttons["Smooth"]->visible());
    CHECK_FALSE(buttons["Types"]->visible());
    checkboxes["Hidden"]->setChecked(false);
    CHECK(control->visible());

    buttons["Types"]->click();
    REQUIRE(curve->pointCount() == 6);
    CHECK(curve->pointAtIndex(0)->pointType() == BezierCurveControl::PointType::Linear);
    CHECK(curve->pointAtIndex(1)->pointType() == BezierCurveControl::PointType::Corner);
    CHECK(curve->pointAtIndex(2)->pointType() == BezierCurveControl::PointType::Left);
    CHECK(curve->pointAtIndex(3)->pointType() == BezierCurveControl::PointType::Right);
    CHECK(curve->pointAtIndex(4)->pointType() == BezierCurveControl::PointType::Smooth1);
    CHECK(curve->pointAtIndex(5)->pointType() == BezierCurveControl::PointType::Smooth2);
    CHECK(feedback->text().find("Points 6") != std::string::npos);
    CHECK(control->bezierCurveStyle().draw_padding > 0.0);

    // Keep the page and its shared model alive until widget teardown finishes.
    page->prepareForDestruction();
    root.removeAllChildren();
    page.reset();
}

TEST_CASE(
    "BezierCurveControl demo presets fit the default content width",
    "[BezierCurveControl][Demo][Layout]"
) {
    auto page = makeBezierCurveControlPage();
    REQUIRE(page != nullptr);
    DemoStyles styles;
    View root;
    page->build(root, styles);
    root.setLayoutBounds(Rectd{0.0, 0.0, 893.0, 720.0});
    root.requestLayout();
    root.updateLayoutIfNeeded();

    std::map<std::string, Rectd> buttons;
    root.traverse([&](UIElement& element) {
        if (auto* button = dynamic_cast<Button*>(element.asComponent())) {
            buttons[button->title()] = button->bounds();
        }
        return true;
    });
    for (const auto* name : {"Legacy", "Linear", "Smooth", "Types", "Fit"}) {
        REQUIRE(buttons.contains(name));
        const auto bounds = buttons.at(name);
        CHECK(bounds.width > 0.0);
        CHECK(bounds.x >= root.bounds().x);
        CHECK(bounds.right() <= root.bounds().right());
        CHECK(bounds.y >= root.bounds().y);
        CHECK(bounds.bottom() <= root.bounds().bottom());
    }

    page->prepareForDestruction();
    root.removeAllChildren();
    page.reset();
}
