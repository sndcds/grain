#include <grain/Graphics/Gradient.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>

using namespace Grain;

TEST_CASE("Gradient selected stops move from their remembered origins", "[Gradient][Drag]") {
    Gradient gradient;
    gradient.addStop(0.5F, Color::black());
    auto* stop = gradient.mutStopPtrAtIndex(0);
    REQUIRE(stop != nullptr);
    stop->select();
    gradient.rememberSelectedStops();

    CHECK(gradient.moveSelectedStops(0.1F));
    CHECK(stop->pos() == Catch::Approx(0.6F));
    CHECK(gradient.moveSelectedStops(0.2F));
    CHECK(stop->pos() == Catch::Approx(0.7F));

    // Boundary clamping and a zero delta both reapply the remembered origin;
    // they do not leave the stop stranded at its previous dragged position.
    CHECK(gradient.moveSelectedStops(2.0F));
    CHECK(stop->pos() == Catch::Approx(1.0F));
    CHECK(gradient.moveSelectedStops(0.0F));
    CHECK(stop->pos() == Catch::Approx(0.5F));
    CHECK(gradient.moveSelectedStops(-2.0F));
    CHECK(stop->pos() == Catch::Approx(0.0F));
    CHECK(gradient.moveSelectedStops(0.2F));
    CHECK(stop->pos() == Catch::Approx(0.7F));

    CHECK_FALSE(gradient.moveSelectedStops(std::numeric_limits<float>::quiet_NaN()));
    CHECK(stop->pos() == Catch::Approx(0.7F));
}

TEST_CASE(
    "Gradient multi-stop dragging preserves spacing and restores origins",
    "[Gradient][Drag]"
) {
    Gradient gradient;
    gradient.addStop(0.2F, Color::black());
    gradient.addStop(0.4F, Color::white());
    gradient.addStop(0.8F, Color::black());
    gradient.mutStopPtrAtIndex(0)->select();
    gradient.mutStopPtrAtIndex(1)->select();
    gradient.rememberSelectedStops();

    CHECK(gradient.moveSelectedStops(2.0F));
    CHECK(gradient.stopPtrAtIndex(0)->pos() == Catch::Approx(0.8F));
    CHECK(gradient.stopPtrAtIndex(1)->pos() == Catch::Approx(1.0F));
    CHECK(gradient.stopPtrAtIndex(2)->pos() == Catch::Approx(0.8F));

    CHECK(gradient.moveSelectedStops(-2.0F));
    CHECK(gradient.stopPtrAtIndex(0)->pos() == Catch::Approx(0.0F));
    CHECK(gradient.stopPtrAtIndex(1)->pos() == Catch::Approx(0.2F));
    CHECK(gradient.stopPtrAtIndex(2)->pos() == Catch::Approx(0.8F));

    CHECK(gradient.moveSelectedStops(0.0F));
    CHECK(gradient.stopPtrAtIndex(0)->pos() == Catch::Approx(0.2F));
    CHECK(gradient.stopPtrAtIndex(1)->pos() == Catch::Approx(0.4F));

    Gradient unselected;
    unselected.addStop(0.5F, Color::black());
    CHECK_FALSE(unselected.moveSelectedStops(0.1F));
}

TEST_CASE(
    "Gradient stop construction clamps positions and preserves color modes",
    "[Gradient][Stop]"
) {
    const GradientStop low(-1.0F, Color(1.0F, 0.0F, 0.0F, 1.0F));
    const GradientStop high(2.0F, Color::black(), Color::white());

    CHECK(low.pos() == Catch::Approx(0.0F));
    CHECK_FALSE(low.isTwoColored());
    CHECK(low.rightColor() == low.leftColor());
    CHECK(high.pos() == Catch::Approx(1.0F));
    CHECK(high.isTwoColored());
    CHECK(high.leftColor() == Color::black());
    CHECK(high.rightColor() == Color::white());
}

TEST_CASE("Gradient lookup defines endpoints and discontinuities", "[Gradient][Lookup]") {
    const Color red(1.0F, 0.0F, 0.0F, 1.0F);
    const Color blue(0.0F, 0.0F, 1.0F, 1.0F);

    SECTION("endpoints and an exact two-colored stop") {
        Gradient gradient;
        gradient.addStop(0.0F, Color::black());
        gradient.addStop(0.5F, red, blue);
        gradient.addStop(1.0F, blue);

        Color color;
        REQUIRE(gradient.lookupColor(0.0F, color));
        CHECK(color == Color::black());
        REQUIRE(gradient.lookupColor(0.5F, color));
        CHECK(color == red);
        REQUIRE(gradient.lookupColor(std::nextafter(0.5F, 1.0F), color));
        CHECK(color == blue);
        REQUIRE(gradient.lookupColor(1.0F, color));
        CHECK(color == blue);
    }

    SECTION("exact duplicate positions") {
        Gradient gradient;
        gradient.addStop(0.0F, Color::black());
        gradient.addStop(0.5F, red);
        gradient.addStop(0.5F, blue);
        gradient.addStop(1.0F, blue);

        Color color;
        REQUIRE(gradient.lookupColor(0.5F, color));
        CHECK(color == red);
        REQUIRE(gradient.lookupColor(std::nextafter(0.5F, 1.0F), color));
        CHECK(color == blue);
    }

    SECTION("a sub-epsilon segment") {
        constexpr float center = 33.0F / 64.0F;
        const float left = center - 0.00000025F;
        const float right = center + 0.00000025F;
        REQUIRE(right > left);
        REQUIRE(right - left <= 1.0e-6F);
        Gradient gradient;
        gradient.addStop(left, red);
        gradient.addStop(right, blue);

        Color color;
        REQUIRE(gradient.lookupColor(left, color));
        CHECK(color == red);
        REQUIRE(gradient.lookupColor(center, color));
        CHECK(color == blue);
        REQUIRE(gradient.lookupColor(right, color));
        CHECK(color == blue);
    }
}
