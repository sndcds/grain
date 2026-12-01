#include <grain/Synth/WaveformPartial.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace Grain::Synth;

TEST_CASE(
    "WaveformPartial stores its harmonic properties",
    "[Synth][WaveformPartials]"
) {
    const WaveformPartial partial = {
        3,
        0.5f,
        1.25
    };

    REQUIRE(partial.harmonic_number_ == 3);
    REQUIRE(partial.amplitude_ == Catch::Approx(0.5f));
    REQUIRE(partial.phase_ == Catch::Approx(1.25));
}

TEST_CASE(
    "WaveformPartial has sensible default values",
    "[Synth][WaveformPartials]"
) {
    const WaveformPartial partial;

    REQUIRE(partial.harmonic_number_ == 1);
    REQUIRE(partial.amplitude_ == Catch::Approx(1.0f));
    REQUIRE(partial.phase_ == Catch::Approx(0.0));
}

TEST_CASE(
    "WaveformPartial supports a zero amplitude",
    "[Synth][WaveformPartials]"
) {
    const WaveformPartial partial = {
        5,
        0.0f,
        0.0
    };

    REQUIRE(partial.harmonic_number_ == 5);
    REQUIRE(partial.amplitude_ == Catch::Approx(0.0f));
}