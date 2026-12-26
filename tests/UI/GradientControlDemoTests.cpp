#include "../../demo/UserInterfaceDemo/ContentPage.hpp"
#include "../../demo/UserInterfaceDemo/DemoStyles.hpp"
#include "../../demo/UserInterfaceDemo/PageFactories.hpp"

#include <grain/UI/GradientControl.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/View.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <memory>
#include <string>

using namespace Grain;
using namespace Grain::UserInterfaceDemo;

TEST_CASE(
    "GradientControl demo page exposes its model and linked step editor",
    "[GradientControl][Demo][Accessibility]"
) {
    auto page = makeGradientControlPage();
    REQUIRE(page != nullptr);
    DemoStyles styles;
    View root;
    page->build(root, styles);

    GradientControl* control = nullptr;
    Slider* step_slider = nullptr;
    int control_count = 0;
    int slider_count = 0;
    root.traverse([&](UIElement& element) {
        if (auto* candidate = dynamic_cast<GradientControl*>(element.asComponent())) {
            control = candidate;
            ++control_count;
        }
        if (auto* candidate = dynamic_cast<Slider*>(element.asComponent())) {
            step_slider = candidate;
            ++slider_count;
        }
        return true;
    });

    REQUIRE(control_count == 1);
    REQUIRE(slider_count == 1);
    REQUIRE(control != nullptr);
    REQUIRE(step_slider != nullptr);

    REQUIRE(control->gradient() != nullptr);
    CHECK(control->gradient()->stopCount() == 4);
    CHECK(control->gradient()->selectedStopCount() == 0);
    REQUIRE(control->gradient()->stopPtrAtIndex(1) != nullptr);
    CHECK(control->gradient()->stopPtrAtIndex(1)->isTwoColored());

    CHECK(control->accessibilityLabel() == "Gradient stops");
    const auto& hint = control->accessibilityHint();
    CHECK(hint.find("Shift-click") != std::string::npos);
    CHECK(hint.find("right-click") != std::string::npos);
    CHECK(control->accessibilityInfo().label == "Gradient stops");
    CHECK(control->accessibilityInfo().hint == hint);

    CHECK(step_slider->min().asDouble() == 0.0);
    CHECK(step_slider->max().asDouble() == 32.0);
    CHECK(step_slider->step().asDouble() == 1.0);
    CHECK(step_slider->bigStep().asDouble() == 1.0);
    CHECK(step_slider->value().asDouble() == 0.0);

    REQUIRE(control->selectAllStops());
    REQUIRE(step_slider->setValue(FixValue(7)));
    for (std::int32_t index = 0; index < control->gradient()->stopCount(); ++index) {
        const auto* stop = control->gradient()->stopPtrAtIndex(index);
        REQUIRE(stop != nullptr);
        CHECK(stop->stepCount() == 7);
    }
    CHECK(step_slider->value().asDouble() == 7.0);

    REQUIRE(control->resetGradient());
    CHECK(control->gradient()->stopCount() == 4);
    CHECK(control->gradient()->selectedStopCount() == 0);
    CHECK(step_slider->value().asDouble() == 0.0);

    // Keep the page alive until its complete widget hierarchy has been destroyed.
    page->prepareForDestruction();
    root.removeAllChildren();
    page.reset();
}
