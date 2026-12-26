#include "../../demo/UserInterfaceDemo/ContentPage.hpp"
#include "../../demo/UserInterfaceDemo/DemoStyles.hpp"
#include "../../demo/UserInterfaceDemo/PageFactories.hpp"

#include <grain/UI/Knob.hpp>
#include <grain/UI/View.hpp>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>

using namespace Grain;
using namespace Grain::UserInterfaceDemo;

TEST_CASE(
    "Knob demo page exposes its preview accessibility metadata",
    "[Knob][Demo][Accessibility]"
) {
    auto page = makeKnobPage();
    REQUIRE(page != nullptr);
    DemoStyles styles;
    View root;
    page->build(root, styles);

    Knob* knob = nullptr;
    int knob_count = 0;
    root.traverse([&](UIElement& element) {
        if (auto* candidate = dynamic_cast<Knob*>(element.asComponent())) {
            knob = candidate;
            ++knob_count;
        }
        return true;
    });

    REQUIRE(knob_count == 1);
    REQUIRE(knob != nullptr);
    CHECK(knob->accessibilityLabel() == "Knob value");
    const auto& hint = knob->accessibilityHint();
    CHECK(hint.find("outer track") != std::string::npos);
    CHECK(hint.find("vertically") != std::string::npos);
    CHECK(hint.find("double-click") != std::string::npos);
    CHECK(knob->accessibilityInfo().label == "Knob value");
    CHECK(knob->accessibilityInfo().hint == hint);

    // Keep the page alive until its complete widget hierarchy has been destroyed.
    page->prepareForDestruction();
    root.removeAllChildren();
    page.reset();
}
