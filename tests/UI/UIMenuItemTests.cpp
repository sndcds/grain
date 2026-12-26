#include <catch2/catch_test_macros.hpp>

#include <grain/UI/UIMenuItem.hpp>

#if defined(__APPLE__) && defined(__MACH__)
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#endif

using namespace Grain;

TEST_CASE("UIMenuItem reset clears active and hovered state", "[UIMenuItem]") {
    UIMenuItem item("Item");
    item.setActive(true);
    item.setHovered(true);

    item.resetInteractionState();

    CHECK_FALSE(item.active());
    CHECK_FALSE(item.hovered());
}

TEST_CASE(
    "UIMenuItem shares Button selection state without duplicate notifications",
    "[UIMenuItem][Button][Accessibility]"
) {
    UIMenuItem item("Item");
    int notification_count = 0;
    auto connection = item.accessibilityChanged.connect([&] { ++notification_count; });

    CHECK_FALSE(item.selected());
    CHECK_FALSE(item.selectable());
    CHECK_FALSE(item.accessibilityInfo().selected.has_value());

    item.setSelected(true);
    CHECK(notification_count == 1);
    CHECK(item.selected());
    CHECK(item.selectable());
    REQUIRE(item.accessibilityInfo().selected.has_value());
    CHECK(*item.accessibilityInfo().selected);

    item.setSelected(true);
    CHECK(notification_count == 1);

    item.setSelectable(false);
    CHECK(notification_count == 2);
    CHECK_FALSE(item.selected());
    CHECK_FALSE(item.selectable());
    CHECK_FALSE(item.accessibilityInfo().selected.has_value());

    item.setSelectable(false);
    CHECK(notification_count == 2);

    item.setSelected(true);
    CHECK(notification_count == 3);
    CHECK(item.selected());
    CHECK(item.selectable());

    item.setSelectable(true);
    CHECK(notification_count == 3);
}

#if defined(__APPLE__) && defined(__MACH__)
TEST_CASE("UIMenuItem active state has a visible rendering", "[UIMenuItem][Rendering]") {
    const Rectd bounds{0.0, 0.0, 180.0, 32.0};

    Image inactive_image;
    Image active_image;
    REQUIRE(inactive_image.create(180, 32, 4, Image::PixelType::UInt8));
    REQUIRE(active_image.create(180, 32, 4, Image::PixelType::UInt8));

    auto inactive_gc = GraphicContext::createGraphicContext(inactive_image);
    auto active_gc = GraphicContext::createGraphicContext(active_image);
    REQUIRE(inactive_gc != nullptr);
    REQUIRE(active_gc != nullptr);

    inactive_gc->setFillColor(Color::white());
    inactive_gc->fillRect(bounds);
    active_gc->setFillColor(Color::white());
    active_gc->fillRect(bounds);

    UIMenuItem inactive("Item");
    inactive.layoutPositioning(bounds);
    inactive.draw(*inactive_gc, bounds);

    UIMenuItem active("Item");
    active.setActive(true);
    active.layoutPositioning(bounds);
    active.draw(*active_gc, bounds);

    bool differs = false;
    for (std::uint32_t y = 0; y < 32; ++y) {
        for (std::uint32_t x = 0; x < 180; ++x) {
            for (std::uint32_t channel = 0; channel < 4; ++channel) {
                if (inactive_image.pixel<std::uint8_t>(x, y, channel) !=
                    active_image.pixel<std::uint8_t>(x, y, channel)) {
                    differs = true;
                }
            }
        }
    }

    CHECK(differs);
}
#endif
