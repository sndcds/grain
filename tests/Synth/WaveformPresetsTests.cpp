#include <grain/Synth/WaveformPresets.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace Grain::Synth;

TEST_CASE("WaveformPresets creates a sine spectrum", "[Synth][WaveformPresets]") {
    const WaveformPartials partials = WaveformPresets::sine();

    REQUIRE(partials.size() == 1);
    REQUIRE(partials.partialAt(0)->harmonic_number_ == 1);
    REQUIRE(partials.partialAt(0)->amplitude_ == Catch::Approx(1.0f));
}

TEST_CASE("WaveformPresets creates a sawtooth spectrum", "[Synth][WaveformPresets]") {
    const WaveformPartials partials = WaveformPresets::sawtooth(4);

    REQUIRE(partials.size() == 4);
    REQUIRE(partials.partialAt(0)->harmonic_number_ == 1);
    REQUIRE(partials.partialAt(1)->harmonic_number_ == 2);
    REQUIRE(partials.partialAt(2)->harmonic_number_ == 3);
    REQUIRE(partials.partialAt(3)->harmonic_number_ == 4);

    REQUIRE(partials.partialAt(1)->amplitude_ == Catch::Approx(0.5f));
    REQUIRE(partials.partialAt(3)->amplitude_ == Catch::Approx(0.25f));
}

TEST_CASE("WaveformPresets creates a square spectrum", "[Synth][WaveformPresets]") {
    const WaveformPartials partials = WaveformPresets::square(8);

    REQUIRE(partials.size() == 4);
    REQUIRE(partials.partialAt(0)->harmonic_number_ == 1);
    REQUIRE(partials.partialAt(1)->harmonic_number_ == 3);
    REQUIRE(partials.partialAt(2)->harmonic_number_ == 5);
    REQUIRE(partials.partialAt(3)->harmonic_number_ == 7);

    REQUIRE(partials.partialAt(1)->amplitude_ == Catch::Approx(1.0f / 3.0f));
}

TEST_CASE("WaveformPresets creates a triangle spectrum", "[Synth][WaveformPresets]") {
    const WaveformPartials partials = WaveformPresets::triangle(8);

    REQUIRE(partials.size() == 4);
    REQUIRE(partials.partialAt(0)->harmonic_number_ == 1);
    REQUIRE(partials.partialAt(1)->harmonic_number_ == 3);
    REQUIRE(partials.partialAt(2)->harmonic_number_ == 5);
    REQUIRE(partials.partialAt(3)->harmonic_number_ == 7);

    REQUIRE(partials.partialAt(0)->amplitude_ == Catch::Approx(1.0f));
    REQUIRE(partials.partialAt(1)->amplitude_ == Catch::Approx(-1.0f / 9.0f));
    REQUIRE(partials.partialAt(2)->amplitude_ == Catch::Approx(1.0f / 25.0f));
}