#include "../../demo/UserInterfaceDemo/ContentPage.hpp"
#include "../../demo/UserInterfaceDemo/DemoStyles.hpp"
#include "../../demo/UserInterfaceDemo/PageFactories.hpp"

#include <grain/UI/CheckBox.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/Toggle.hpp>
#include <grain/UI/View.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <string>

using namespace Grain;
using namespace Grain::UserInterfaceDemo;

TEST_CASE(
    "Toggle demo page exposes switch feedback accessibility and state controls",
    "[Toggle][Demo][Accessibility]"
) {
    auto page = makeTogglePage();
    REQUIRE(page != nullptr);
    DemoStyles styles;
    View root;
    page->build(root, styles);

    Toggle* toggle = nullptr;
    Label* feedback = nullptr;
    std::map<std::string, CheckBox*> checkboxes;
    int toggle_count = 0;
    root.traverse([&](UIElement& element) {
        if (auto* candidate = dynamic_cast<Toggle*>(element.asComponent())) {
            toggle = candidate;
            ++toggle_count;
        }
        if (auto* candidate = dynamic_cast<CheckBox*>(element.asComponent())) {
            checkboxes[candidate->title()] = candidate;
        }
        if (auto* candidate = dynamic_cast<Label*>(element.asComponent());
            candidate != nullptr && candidate->text().rfind("Checked:", 0) == 0) {
            feedback = candidate;
        }
        return true;
    });

    REQUIRE(toggle_count == 1);
    REQUIRE(toggle != nullptr);
    REQUIRE(feedback != nullptr);
    REQUIRE(checkboxes.contains("Disabled"));
    REQUIRE(checkboxes.contains("Hidden"));
    CHECK_FALSE(toggle->checked());
    CHECK(feedback->text() == "Checked: false");
    CHECK(toggle->accessibilityLabel() == "Toggle switch");
    CHECK(toggle->accessibilityHint().find("left") != std::string::npos);
    CHECK(toggle->accessibilityHint().find("right") != std::string::npos);

    toggle->layoutPositioning(Rectd{0.0, 0.0, 100.0, 40.0});
    const double unchecked_x = toggle->indicatorCenter().x;
    REQUIRE(toggle->performAccessibilityAction(AccessibilityAction::Press));
    CHECK(toggle->checked());
    CHECK(feedback->text() == "Checked: true");
    CHECK(toggle->indicatorCenter().x < unchecked_x);

    toggle->click();
    CHECK_FALSE(toggle->checked());
    CHECK(feedback->text() == "Checked: false");
    CHECK(toggle->indicatorCenter().x == Catch::Approx(unchecked_x));

    checkboxes["Disabled"]->setChecked(true);
    CHECK_FALSE(toggle->enabled());
    CHECK_FALSE(toggle->performAccessibilityAction(AccessibilityAction::Press));
    checkboxes["Disabled"]->setChecked(false);
    CHECK(toggle->enabled());

    checkboxes["Hidden"]->setChecked(true);
    CHECK_FALSE(toggle->visible());
    checkboxes["Hidden"]->setChecked(false);
    CHECK(toggle->visible());

    // Keep the page alive until its complete widget hierarchy has been destroyed.
    page->prepareForDestruction();
    root.removeAllChildren();
    page.reset();
}
