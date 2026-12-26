#include <catch2/catch_test_macros.hpp>

#include <grain/Platform/App.hpp>

using namespace Grain;

TEST_CASE("Window close enablement is explicit and restorable", "[Platform][Window]") {
    auto& app = App::instance();
    auto* window =
        app.addWindow("platform-window-close-test", "Window Close Test", Recti{0, 0, 320, 240});
    REQUIRE(window != nullptr);
    REQUIRE(window->closeEnabled());

    if (!window->setCloseEnabled(false)) {
        CHECK(window->closeEnabled());
        return;
    }

    CHECK_FALSE(window->closeEnabled());
    CHECK(window->setCloseEnabled(false));
    CHECK_FALSE(window->closeEnabled());
    REQUIRE(window->setCloseEnabled(true));
    CHECK(window->closeEnabled());
}
