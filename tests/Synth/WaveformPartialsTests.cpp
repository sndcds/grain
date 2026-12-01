#include <grain/Synth/WaveformPartial.hpp>
#include <grain/Synth/WaveformPartials.hpp>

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


TEST_CASE(
    "WaveformPartials stores partials",
    "[Synth][WaveformPartials]"
) {
    WaveformPartials partials;

    partials.addPartial({1, 1.0f, 0.0});
    partials.addPartial({3, 0.5f, 0.0});
    partials.addPartial({5, 0.25f, 0.0});

    REQUIRE(partials.size() == 3);
    REQUIRE_FALSE(partials.empty());
}


TEST_CASE(
    "WaveformPartials provides access to partials",
    "[Synth][WaveformPartials]"
) {
    WaveformPartials partials;

    partials.addPartial({3, 0.5f, 1.0});

    const WaveformPartial* partial = partials.partialAt(0);

    REQUIRE(partial != nullptr);
    REQUIRE(partial->harmonic_number_ == 3);
    REQUIRE(partial->amplitude_ == 0.5f);
    REQUIRE(partial->phase_ == 1.0);
}


TEST_CASE(
    "WaveformPartials rejects invalid indices",
    "[Synth][WaveformPartials]"
) {
    WaveformPartials partials;

    REQUIRE(partials.partialAt(0) == nullptr);
    REQUIRE_FALSE(partials.removePartial(0));
}


TEST_CASE(
    "WaveformPartials removes partials",
    "[Synth][WaveformPartials]"
) {
    WaveformPartials partials;

    partials.addPartial({1, 1.0f, 0.0});
    partials.addPartial({3, 0.5f, 0.0});

    REQUIRE(partials.removePartial(0));
    REQUIRE(partials.size() == 1);
    REQUIRE(partials.partialAt(0)->harmonic_number_ == 3);
}


TEST_CASE(
    "WaveformPartials clears all partials",
    "[Synth][WaveformPartials]"
) {
    WaveformPartials partials;

    partials.addPartial({1, 1.0f, 0.0});
    partials.addPartial({3, 0.5f, 0.0});

    partials.clear();

    REQUIRE(partials.empty());
    REQUIRE(partials.size() == 0);
}


TEST_CASE(
    "WaveformPartials reports highest harmonic number",
    "[Synth][WaveformPartials]"
) {
    WaveformPartials partials;

    REQUIRE(partials.highestHarmonicNumber() == 0);

    partials.addPartial({1, 1.0f, 0.0});
    partials.addPartial({7, 0.25f, 0.0});
    partials.addPartial({3, 0.5f, 0.0});

    REQUIRE(partials.highestHarmonicNumber() == 7);
}