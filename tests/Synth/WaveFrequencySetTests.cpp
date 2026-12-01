#include <grain/Synth/WaveFrequencySet.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <utility>

using namespace Grain::Synth;

TEST_CASE(
    "WaveFrequencySet stores waves",
    "[Synth][WaveFrequencySet]"
) {
    WaveFrequencySet frequency_set;

    Wave first_wave(64);
    Wave second_wave(64);

    REQUIRE(frequency_set.addWave(std::move(first_wave), 1000.0));
    REQUIRE(frequency_set.addWave(std::move(second_wave), 4000.0));

    REQUIRE(frequency_set.size() == 2);
    REQUIRE_FALSE(frequency_set.empty());
}


TEST_CASE(
    "WaveFrequencySet rejects invalid waves and frequencies",
    "[Synth][WaveFrequencySet]"
) {
    WaveFrequencySet frequency_set;

    REQUIRE_FALSE(frequency_set.addWave(Wave(), 1000.0));
    REQUIRE_FALSE(frequency_set.addWave(Wave(64), 0.0));
    REQUIRE_FALSE(frequency_set.addWave(Wave(64), -100.0));
    REQUIRE_FALSE(frequency_set.addWave(
        Wave(64),
        std::numeric_limits<double>::infinity()
    ));

    REQUIRE(frequency_set.empty());
}


TEST_CASE(
    "WaveFrequencySet rejects duplicate frequency limits",
    "[Synth][WaveFrequencySet]"
) {
    WaveFrequencySet frequency_set;

    REQUIRE(frequency_set.addWave(Wave(64), 1000.0));
    REQUIRE_FALSE(frequency_set.addWave(Wave(64), 1000.0));

    REQUIRE(frequency_set.size() == 1);
}


TEST_CASE(
    "WaveFrequencySet provides wave access",
    "[Synth][WaveFrequencySet]"
) {
    WaveFrequencySet frequency_set;

    Wave wave(64);
    REQUIRE(wave.setSample(0, 0.75f));

    REQUIRE(frequency_set.addWave(std::move(wave), 1000.0));

    REQUIRE(frequency_set.waveAt(0) != nullptr);
    REQUIRE(frequency_set.waveAt(0)->samples()[0] == 0.75f);
    REQUIRE(frequency_set.waveAt(1) == nullptr);
    REQUIRE(frequency_set.maximumFrequencyAt(0) == 1000.0);
    REQUIRE(frequency_set.maximumFrequencyAt(1) == 0.0);
}


TEST_CASE(
    "WaveFrequencySet reports its frequency range",
    "[Synth][WaveFrequencySet]"
) {
    WaveFrequencySet frequency_set;

    REQUIRE(frequency_set.addWave(Wave(64), 4000.0));
    REQUIRE(frequency_set.addWave(Wave(64), 1000.0));
    REQUIRE(frequency_set.addWave(Wave(64), 2000.0));

    REQUIRE(frequency_set.lowestMaximumFrequency() == 1000.0);
    REQUIRE(frequency_set.highestMaximumFrequency() == 4000.0);
}


TEST_CASE(
    "WaveFrequencySet selects neighboring waves logarithmically",
    "[Synth][WaveFrequencySet]"
) {
    WaveFrequencySet frequency_set;

    REQUIRE(frequency_set.addWave(Wave(64), 1000.0));
    REQUIRE(frequency_set.addWave(Wave(64), 2000.0));
    REQUIRE(frequency_set.addWave(Wave(64), 4000.0));

    const WaveFrequencySelection selection =
        frequency_set.selectWaves(2000.0);

    REQUIRE(selection.lower_wave_ == frequency_set.waveAt(1));
    REQUIRE(selection.upper_wave_ == frequency_set.waveAt(1));
    REQUIRE(selection.interpolation_ == Catch::Approx(0.0));

    const WaveFrequencySelection midpoint =
        frequency_set.selectWaves(std::sqrt(2000.0 * 4000.0));

    REQUIRE(midpoint.lower_wave_ == frequency_set.waveAt(1));
    REQUIRE(midpoint.upper_wave_ == frequency_set.waveAt(2));
    REQUIRE(midpoint.interpolation_ == Catch::Approx(0.5));
}


TEST_CASE(
    "WaveFrequencySet selects an exact frequency limit",
    "[Synth][WaveFrequencySet]"
) {
    WaveFrequencySet frequency_set;

    REQUIRE(frequency_set.addWave(Wave(64), 1000.0));
    REQUIRE(frequency_set.addWave(Wave(64), 2000.0));

    const WaveFrequencySelection selection =
        frequency_set.selectWaves(2000.0);

    REQUIRE(selection.lower_wave_ == frequency_set.waveAt(1));
    REQUIRE(selection.upper_wave_ == frequency_set.waveAt(1));
    REQUIRE(selection.interpolation_ == 0.0);
}


TEST_CASE(
    "WaveFrequencySet clamps selection below its lowest limit",
    "[Synth][WaveFrequencySet]"
) {
    WaveFrequencySet frequency_set;

    REQUIRE(frequency_set.addWave(Wave(64), 1000.0));
    REQUIRE(frequency_set.addWave(Wave(64), 2000.0));

    const WaveFrequencySelection selection =
        frequency_set.selectWaves(500.0);

    REQUIRE(selection.lower_wave_ == frequency_set.waveAt(0));
    REQUIRE(selection.upper_wave_ == frequency_set.waveAt(0));
}


TEST_CASE(
    "WaveFrequencySet rejects frequencies above its highest limit",
    "[Synth][WaveFrequencySet]"
) {
    WaveFrequencySet frequency_set;

    REQUIRE(frequency_set.addWave(Wave(64), 1000.0));
    REQUIRE(frequency_set.addWave(Wave(64), 2000.0));

    REQUIRE_FALSE(frequency_set.supportsFrequency(2001.0));
    REQUIRE_FALSE(frequency_set.supportsFrequency(0.0));
    REQUIRE_FALSE(frequency_set.supportsFrequency(-100.0));
    REQUIRE_FALSE(frequency_set.supportsFrequency(
        std::numeric_limits<double>::infinity()
    ));

    const WaveFrequencySelection selection =
        frequency_set.selectWaves(2001.0);

    REQUIRE(selection.lower_wave_ == nullptr);
    REQUIRE(selection.upper_wave_ == nullptr);
}


TEST_CASE(
    "WaveFrequencySet interpolates between wave samples",
    "[Synth][WaveFrequencySet]"
) {
    WaveFrequencySet frequency_set;

    Wave first_wave(4);
    Wave second_wave(4);

    REQUIRE(first_wave.setSample(1, 1.0f));
    REQUIRE(second_wave.setSample(1, 0.0f));

    REQUIRE(frequency_set.addWave(std::move(first_wave), 1000.0));
    REQUIRE(frequency_set.addWave(std::move(second_wave), 2000.0));

    REQUIRE(frequency_set.sampleAt(0.25, 1500.0) ==
            Catch::Approx(0.4150375f));
}


TEST_CASE(
    "WaveFrequencySet clears all waves",
    "[Synth][WaveFrequencySet]"
) {
    WaveFrequencySet frequency_set;

    REQUIRE(frequency_set.addWave(Wave(64), 1000.0));

    frequency_set.clear();

    REQUIRE(frequency_set.empty());
    REQUIRE(frequency_set.size() == 0);
    REQUIRE(frequency_set.highestMaximumFrequency() == 0.0);
}


TEST_CASE(
    "WaveFrequencySet exposes its entries",
    "[Synth][WaveFrequencySet]"
) {
    WaveFrequencySet frequency_set;

    frequency_set.addWave(Wave(128), 1000.0);
    frequency_set.addWave(Wave(128), 2000.0);

    REQUIRE(frequency_set.waves().size() == 2);
    REQUIRE(frequency_set.waves()[0].maximum_frequency_ == 1000.0);
    REQUIRE(frequency_set.waves()[1].maximum_frequency_ == 2000.0);
}


TEST_CASE(
    "WaveFrequencySet samples using a precomputed selection",
    "[Synth][WaveFrequencySet]"
) {
    WaveFrequencySet frequency_set;

    Wave lower_wave(4);
    lower_wave.setSample(1, 1.0f);

    Wave upper_wave(4);
    upper_wave.setSample(1, 0.0f);

    frequency_set.addWave(std::move(lower_wave), 1000.0);
    frequency_set.addWave(std::move(upper_wave), 2000.0);

    const WaveFrequencySelection selection =
        frequency_set.selectWaves(std::sqrt(1000.0 * 2000.0));

    REQUIRE(
        frequency_set.sampleAt(0.25, selection) ==
        Catch::Approx(0.5f)
    );
}