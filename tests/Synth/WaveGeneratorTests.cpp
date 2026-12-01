#include <grain/Synth/WaveGenerator.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <numbers>

using namespace Grain::Synth;

TEST_CASE(
    "WaveGenerator generates a frequency set from partials",
    "[Synth][WaveGenerator]"
) {
    WaveformPartials partials;
    partials.addPartial({1, 1.0f, 0.0});

    WaveGenerator generator;

    const WaveFrequencySet frequency_set =
        generator.generate(partials, 128, 48000.0, 8);

    REQUIRE_FALSE(frequency_set.empty());
    REQUIRE(frequency_set.highestMaximumFrequency() <= 24000.0);
}


TEST_CASE(
    "WaveGenerator generates multiple waves per octave",
    "[Synth][WaveGenerator]"
) {
    WaveformPartials partials;
    partials.addPartial({1, 1.0f, 0.0});
    partials.addPartial({2, 0.5f, 0.0});
    partials.addPartial({4, 0.25f, 0.0});
    partials.addPartial({8, 0.125f, 0.0});
    partials.addPartial({16, 0.0625f, 0.0});

    WaveGenerator generator;

    const WaveFrequencySet frequency_set =
        generator.generate(partials, 128, 48000.0, 8);

    REQUIRE(frequency_set.size() > 8);
}


TEST_CASE(
    "WaveGenerator creates band-limited waves",
    "[Synth][WaveGenerator]"
) {
    WaveformPartials partials;
    partials.addPartial({1, 1.0f, 0.0});
    partials.addPartial({2, 0.5f, 0.0});
    partials.addPartial({3, 0.25f, 0.0});

    WaveGenerator generator;

    const WaveFrequencySet frequency_set =
        generator.generate(partials, 128, 48000.0, 8);

    REQUIRE_FALSE(frequency_set.empty());

    const double highest_frequency =
        frequency_set.highestMaximumFrequency();

    const WaveFrequencySelection selection =
        frequency_set.selectWaves(highest_frequency);

    REQUIRE(selection.lower_wave_ != nullptr);
    REQUIRE(selection.upper_wave_ != nullptr);

    const float sample = selection.lower_wave_->sampleAt(0.25);

    REQUIRE(sample == Catch::Approx(1.0f).margin(0.01));
}


TEST_CASE(
    "WaveGenerator rejects invalid input",
    "[Synth][WaveGenerator]"
) {
    WaveGenerator generator;

    WaveformPartials partials;
    partials.addPartial({1, 1.0f, 0.0});

    REQUIRE(generator.generate(partials, 0, 48000.0).empty());
    REQUIRE(generator.generate(partials, 128, 0.0).empty());
    REQUIRE(generator.generate(partials, 128, 48000.0, 0).empty());

    WaveformPartials empty_partials;

    REQUIRE(generator.generate(empty_partials, 128, 48000.0).empty());
}


TEST_CASE(
    "WaveGenerator generates a sine frequency set",
    "[Synth][WaveGenerator]"
) {
    const WaveFrequencySet frequency_set =
        WaveGenerator::generateSine(128, 48000.0);

    REQUIRE_FALSE(frequency_set.empty());
    REQUIRE(frequency_set.size() == 1);

    const WaveFrequencySelection selection =
        frequency_set.selectWaves(440.0);

    REQUIRE(selection.lower_wave_ != nullptr);
    REQUIRE(selection.upper_wave_ != nullptr);

    REQUIRE(
        selection.lower_wave_->sampleAt(0.25) ==
        Catch::Approx(1.0f).margin(0.001)
    );
}


TEST_CASE(
    "WaveGenerator removes harmonics above Nyquist",
    "[Synth][WaveGenerator]"
) {
    WaveformPartials partials;
    partials.addPartial({1, 1.0f, 0.0});
    partials.addPartial({2, 0.5f, 0.0});
    partials.addPartial({4, 0.25f, 0.0});

    const WaveFrequencySet frequency_set =
        WaveGenerator().generate(partials, 128, 48000.0, 8);

    REQUIRE_FALSE(frequency_set.empty());

    const double highest_frequency =
        frequency_set.highestMaximumFrequency();

    const WaveFrequencySelection selection =
        frequency_set.selectWaves(highest_frequency);

    REQUIRE(selection.lower_wave_ != nullptr);

    // At this frequency, only the fundamental should remain.
    REQUIRE(
        selection.lower_wave_->sampleAt(0.25) ==
        Catch::Approx(1.0f).margin(0.001)
    );
}


TEST_CASE(
    "WaveGenerator generates standard waveform frequency sets",
    "[Synth][WaveGenerator]"
) {
    REQUIRE_FALSE(WaveGenerator::generateSawtooth(128, 48000.0).empty());
    REQUIRE_FALSE(WaveGenerator::generateSquare(128, 48000.0).empty());
    REQUIRE_FALSE(WaveGenerator::generateTriangle(128, 48000.0).empty());
}


TEST_CASE(
    "WaveGenerator rejects invalid partials",
    "[Synth][WaveGenerator]"
) {
    WaveGenerator generator;

    WaveformPartials partials;
    partials.addPartial({0, 1.0f, 0.0});

    REQUIRE(generator.generate(partials, 128, 48000.0).empty());
}


TEST_CASE(
    "WaveGenerator frequency set selects neighboring waves",
    "[Synth][WaveGenerator]"
) {
    const WaveFrequencySet frequency_set =
        WaveGenerator::generateSawtooth(128, 48000.0, 16, 8);

    REQUIRE(frequency_set.size() > 1);

    const double lower_frequency =
        frequency_set.maximumFrequencyAt(0);

    const double upper_frequency =
        frequency_set.maximumFrequencyAt(1);

    const double test_frequency =
        std::sqrt(lower_frequency * upper_frequency);

    const WaveFrequencySelection selection =
        frequency_set.selectWaves(test_frequency);

    REQUIRE(selection.lower_wave_ != nullptr);
    REQUIRE(selection.upper_wave_ != nullptr);
    REQUIRE(selection.interpolation_ == Catch::Approx(0.5).margin(0.000001));
}