#include <grain/Synth/Wave.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>

using namespace Grain::Synth;

TEST_CASE(
    "Wave stores a fixed number of samples",
    "[Synth][Wave]"
) {
    Wave wave(64);

    REQUIRE(wave.size() == 64);
    REQUIRE_FALSE(wave.empty());
}


TEST_CASE(
    "Wave initializes samples to zero",
    "[Synth][Wave]"
) {
    Wave wave(8);

    for (float sample : wave.samples()) {
        REQUIRE(sample == 0.0f);
    }
}


TEST_CASE(
    "Wave sets and retrieves samples",
    "[Synth][Wave]"
) {
    Wave wave(8);

    REQUIRE(wave.setSample(3, 0.75f));
    REQUIRE(wave.samples()[3] == Catch::Approx(0.75f));
}


TEST_CASE(
    "Wave rejects invalid sample indices",
    "[Synth][Wave]"
) {
    Wave wave(8);

    REQUIRE_FALSE(wave.setSample(8, 0.5f));
}


TEST_CASE(
    "Wave rejects non-finite sample values",
    "[Synth][Wave]"
) {
    Wave wave(8);

    REQUIRE_FALSE(wave.setSample(
        0,
        std::numeric_limits<float>::infinity()
    ));

    REQUIRE_FALSE(wave.setSample(
        0,
        std::numeric_limits<float>::quiet_NaN()
    ));
}


TEST_CASE(
    "Wave interpolates between samples",
    "[Synth][Wave]"
) {
    Wave wave(4);

    REQUIRE(wave.setSample(0, 0.0f));
    REQUIRE(wave.setSample(1, 1.0f));
    REQUIRE(wave.setSample(2, 0.0f));
    REQUIRE(wave.setSample(3, -1.0f));

    REQUIRE(wave.sampleAt(0.0) == Catch::Approx(0.0f));
    REQUIRE(wave.sampleAt(0.125) == Catch::Approx(0.5f));
    REQUIRE(wave.sampleAt(0.25) == Catch::Approx(1.0f));
}


TEST_CASE(
    "Wave wraps phase outside the unit interval",
    "[Synth][Wave]"
) {
    Wave wave(4);

    REQUIRE(wave.setSample(0, 0.0f));
    REQUIRE(wave.setSample(1, 1.0f));
    REQUIRE(wave.setSample(2, 0.0f));
    REQUIRE(wave.setSample(3, -1.0f));

    REQUIRE(wave.sampleAt(0.25) == Catch::Approx(wave.sampleAt(1.25)));
    REQUIRE(wave.sampleAt(-0.25) == Catch::Approx(wave.sampleAt(0.75)));
}


TEST_CASE(
    "Wave handles invalid phase values",
    "[Synth][Wave]"
) {
    Wave wave(8);

    REQUIRE(wave.sampleAt(std::numeric_limits<double>::infinity()) == 0.0f);
    REQUIRE(wave.sampleAt(std::numeric_limits<double>::quiet_NaN()) == 0.0f);
}


TEST_CASE(
    "Wave clears all samples",
    "[Synth][Wave]"
) {
    Wave wave(8);

    REQUIRE(wave.setSample(0, 1.0f));
    REQUIRE(wave.setSample(1, -1.0f));

    wave.clear();

    for (float sample : wave.samples()) {
        REQUIRE(sample == 0.0f);
    }
}