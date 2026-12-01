#include <grain/Synth/WaveOscillator.hpp>
#include <grain/Synth/WaveGenerator.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <limits>
#include <utility>

using namespace Grain::Synth;

TEST_CASE("WaveOscillator advances phase", "[Synth][WaveOscillator]")
{
    WaveOscillator oscillator(WaveGenerator::generateSine(128, 48000.0), 48000.0);

    REQUIRE(oscillator.setFrequency(480.0));

    oscillator.nextSample();

    REQUIRE(oscillator.phase() == Catch::Approx(0.01));
}


TEST_CASE("WaveOscillator resets phase", "[Synth][WaveOscillator]")
{
    WaveOscillator oscillator(WaveGenerator::generateSine(128, 48000.0), 48000.0);

    oscillator.reset(1.25);

    REQUIRE(oscillator.phase() == Catch::Approx(0.25));
}


TEST_CASE("WaveOscillator produces sine samples", "[Synth][WaveOscillator]")
{
    WaveOscillator oscillator(WaveGenerator::generateSine(128, 48000.0), 48000.0);

    REQUIRE(oscillator.setFrequency(1000.0));

    oscillator.reset(0.25);

    REQUIRE(oscillator.nextSample() == Catch::Approx(1.0f));
}


TEST_CASE(
    "WaveOscillator updates its frequency selection",
    "[Synth][WaveOscillator]"
) {
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSawtooth(256, 48000.0), 48000.0);

    REQUIRE(oscillator.setFrequency(440.0));
    REQUIRE(oscillator.frequency() == 440.0);

    REQUIRE(oscillator.setFrequency(880.0));
    REQUIRE(oscillator.frequency() == 880.0);
}


TEST_CASE(
    "WaveOscillator rejects invalid frequencies",
    "[Synth][WaveOscillator]"
) {
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(256, 48000.0), 48000.0);

    REQUIRE_FALSE(oscillator.setFrequency(0.0));
    REQUIRE_FALSE(oscillator.setFrequency(-440.0));
    REQUIRE_FALSE(oscillator.setFrequency(
        std::numeric_limits<double>::infinity()));

    REQUIRE(oscillator.frequency() == 440.0);
}


TEST_CASE(
    "WaveOscillator rejects frequencies above its supported range",
    "[Synth][WaveOscillator]"
) {
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(256, 48000.0), 48000.0);

    REQUIRE(oscillator.setFrequency(440.0));
    REQUIRE_FALSE(oscillator.setFrequency(24000.0));
    REQUIRE(oscillator.frequency() == 440.0);
}


TEST_CASE("WaveOscillator stores its sample rate", "[Synth][WaveOscillator]")
{
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(128, 44100.0),
        44100.0);

    REQUIRE(oscillator.sampleRate() == 44100.0);
}


TEST_CASE("WaveOscillator sets its phase", "[Synth][WaveOscillator]")
{
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(128, 48000.0),
        48000.0);

    REQUIRE(oscillator.setPhase(1.25));
    REQUIRE(oscillator.phase() == Catch::Approx(0.25));

    REQUIRE_FALSE(oscillator.setPhase(
        std::numeric_limits<double>::infinity()));

    REQUIRE(oscillator.phase() == Catch::Approx(0.25));
}


TEST_CASE(
    "WaveOscillator sets frequency and phase together",
    "[Synth][WaveOscillator]"
) {
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSawtooth(256, 48000.0),
        48000.0);

    REQUIRE(oscillator.setFrequencyAndPhase(880.0, 0.25));
    REQUIRE(oscillator.frequency() == 880.0);
    REQUIRE(oscillator.phase() == Catch::Approx(0.25));

    REQUIRE_FALSE(oscillator.setFrequencyAndPhase(0.0, 0.5));
    REQUIRE(oscillator.frequency() == 880.0);
    REQUIRE(oscillator.phase() == Catch::Approx(0.25));
}


TEST_CASE("WaveOscillator applies amplitude", "[Synth][WaveOscillator]")
{
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(128, 48000.0),
        48000.0);

    REQUIRE(oscillator.setAmplitude(0.5f));
    REQUIRE(oscillator.amplitude() == 0.5f);

    REQUIRE(oscillator.setPhase(0.25));
    REQUIRE(oscillator.nextSample() == Catch::Approx(0.5f));
}


TEST_CASE(
    "WaveOscillator checks supported frequencies",
    "[Synth][WaveOscillator]"
) {
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSawtooth(256, 48000.0),
        48000.0);

    REQUIRE(oscillator.supportsFrequency(440.0));
    REQUIRE_FALSE(oscillator.supportsFrequency(0.0));
    REQUIRE_FALSE(oscillator.supportsFrequency(-440.0));
    REQUIRE_FALSE(oscillator.supportsFrequency(24000.0));
}


TEST_CASE(
    "WaveOscillator preserves phase when changing frequency",
    "[Synth][WaveOscillator]"
) {
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSawtooth(256, 48000.0),
        48000.0);

    REQUIRE(oscillator.setPhase(0.375));
    REQUIRE(oscillator.setFrequency(880.0));

    REQUIRE(oscillator.phase() == Catch::Approx(0.375));
    REQUIRE(oscillator.frequency() == 880.0);
}


TEST_CASE(
    "WaveOscillator replaces its wave frequency set",
    "[Synth][WaveOscillator]"
) {
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSawtooth(256, 48000.0),
        48000.0);

    const double frequency = 440.0;
    REQUIRE(oscillator.setFrequency(frequency));

    REQUIRE(oscillator.setWaveFrequencySet(
        Grain::Synth::WaveGenerator::generateSquare(256, 48000.0)));

    REQUIRE(oscillator.frequency() == frequency);
}


TEST_CASE(
    "WaveOscillator renders a block of samples",
    "[Synth][WaveOscillator]"
) {
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(128, 48000.0),
        48000.0);

    REQUIRE(oscillator.setFrequency(1000.0));
    REQUIRE(oscillator.setPhase(0.0));

    std::array<float, 48> output{};
    oscillator.render(output);

    REQUIRE(output[0] == Catch::Approx(0.0f));
    REQUIRE(output[12] == Catch::Approx(1.0f));
    REQUIRE(oscillator.phase() == Catch::Approx(0.0).margin(1.0e-12));
}


TEST_CASE(
    "WaveOscillator renders additively into a buffer",
    "[Synth][WaveOscillator]"
) {
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(128, 48000.0),
        48000.0);

    REQUIRE(oscillator.setFrequency(1000.0));
    REQUIRE(oscillator.setPhase(0.0));

    std::array<float, 48> output{};
    output.fill(0.25f);

    oscillator.renderAdditive(output);

    REQUIRE(output[0] == Catch::Approx(0.25f));
    REQUIRE(output[12] == Catch::Approx(1.25f));
}


TEST_CASE(
    "WaveOscillator renders into a buffer range",
    "[Synth][WaveOscillator]"
) {
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(128, 48000.0),
        48000.0);

    REQUIRE(oscillator.setFrequency(1000.0));

    std::array<float, 64> output{};
    output.fill(0.25f);

    REQUIRE(oscillator.render(output, 8, 48));

    REQUIRE(output[7] == Catch::Approx(0.25f));
    REQUIRE(output[8] == Catch::Approx(0.0f));
    REQUIRE(output[20] == Catch::Approx(1.0f));
    REQUIRE(output[56] == Catch::Approx(0.25f));

    REQUIRE_FALSE(oscillator.render(output, 40, 32));
}


TEST_CASE(
    "WaveOscillator renders additively into a buffer range",
    "[Synth][WaveOscillator]"
) {
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(128, 48000.0),
        48000.0);

    REQUIRE(oscillator.setFrequency(1000.0));

    std::array<float, 64> output{};
    output.fill(0.25f);

    REQUIRE(oscillator.renderAdditive(output, 8, 48));

    REQUIRE(output[7] == Catch::Approx(0.25f));
    REQUIRE(output[8] == Catch::Approx(0.25f));
    REQUIRE(output[20] == Catch::Approx(1.25f));
    REQUIRE(output[56] == Catch::Approx(0.25f));

    REQUIRE_FALSE(oscillator.renderAdditive(output, 40, 32));
}


TEST_CASE("WaveOscillator reports its playback state", "[Synth][WaveOscillator]")
{
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(128, 48000.0),
        48000.0);

    REQUIRE(oscillator.isPlaying());

    oscillator.setMuted(true);
    REQUIRE_FALSE(oscillator.isPlaying());

    oscillator.setMuted(false);
    REQUIRE(oscillator.isPlaying());
}


TEST_CASE("WaveOscillator stops playback", "[Synth][WaveOscillator]")
{
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(128, 48000.0),
        48000.0);

    REQUIRE(oscillator.setFrequency(880.0));
    REQUIRE(oscillator.setAmplitude(0.5f));
    REQUIRE(oscillator.setPhase(0.375));

    oscillator.stop();

    REQUIRE(oscillator.phase() == 0.0);
    REQUIRE_FALSE(oscillator.isPlaying());
    REQUIRE_FALSE(oscillator.isMuted());
    REQUIRE(oscillator.frequency() == 880.0);
    REQUIRE(oscillator.amplitude() == 0.5f);
}


TEST_CASE(
    "WaveOscillator does not advance phase when stopped",
    "[Synth][WaveOscillator]"
) {
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(128, 48000.0),
        48000.0);

    REQUIRE(oscillator.setPhase(0.375));

    oscillator.stop();

    REQUIRE(oscillator.phase() == 0.0);

    oscillator.nextSample();

    REQUIRE(oscillator.phase() == 0.0);
    REQUIRE_FALSE(oscillator.isPlaying());
}


TEST_CASE("WaveOscillator resumes after stopping", "[Synth][WaveOscillator]")
{
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(128, 48000.0),
        48000.0);

    REQUIRE(oscillator.setFrequency(1000.0));

    oscillator.stop();
    oscillator.start();

    REQUIRE(oscillator.isPlaying());

    oscillator.nextSample();

    REQUIRE(oscillator.phase() == Catch::Approx(1000.0 / 48000.0));
}


TEST_CASE(
    "WaveOscillator rejects invalid sample rates for playback",
    "[Synth][WaveOscillator]"
) {
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(128, 48000.0),
        0.0);

    REQUIRE_FALSE(oscillator.isPlaying());
    REQUIRE(oscillator.nextSample() == 0.0f);
}


TEST_CASE(
    "WaveOscillator reset preserves playback state",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator oscillator(
        WaveGenerator::generateSine(64, 48000.0), 48000.0
    );

    SECTION("reset while playing") {
        oscillator.setPhase(0.5);
        oscillator.reset();

        REQUIRE(oscillator.phase() == 0.0);
        REQUIRE(oscillator.isPlaying());
    }

    SECTION("reset while stopped") {
        oscillator.stop();
        oscillator.setPhase(0.5);
        oscillator.reset();

        REQUIRE(oscillator.phase() == 0.0);
        REQUIRE_FALSE(oscillator.isPlaying());
    }
}


TEST_CASE(
    "WaveOscillator frequency change preserves phase",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator oscillator(
        WaveGenerator::generateSawtooth(64, 48000.0), 48000.0
    );

    REQUIRE(oscillator.setPhase(0.375));
    REQUIRE(oscillator.setFrequency(880.0));

    REQUIRE(oscillator.frequency() == 880.0);
    REQUIRE(oscillator.phase() == 0.375);
}


TEST_CASE(
    "WaveOscillator rejects invalid frequency without changing state",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator oscillator(WaveGenerator::generateSawtooth(64, 48000.0), 48000.0);

    REQUIRE(oscillator.setFrequency(880.0));
    REQUIRE(oscillator.setPhase(0.375));

    REQUIRE_FALSE(oscillator.setFrequency(0.0));
    REQUIRE(oscillator.frequency() == 880.0);
    REQUIRE(oscillator.phase() == 0.375);

    REQUIRE_FALSE(oscillator.setFrequency(-440.0));
    REQUIRE(oscillator.frequency() == 880.0);

    REQUIRE_FALSE(oscillator.setFrequency(std::numeric_limits<double>::infinity()));
    REQUIRE(oscillator.frequency() == 880.0);
}


TEST_CASE(
    "WaveOscillator rejects unsupported frequency without changing state",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator oscillator(WaveGenerator::generateSawtooth(64, 48000.0), 48000.0);

    REQUIRE(oscillator.setFrequency(440.0));
    REQUIRE(oscillator.setPhase(0.25));

    const double unsupported_frequency = 24000.0;

    REQUIRE_FALSE(oscillator.setFrequency(unsupported_frequency));
    REQUIRE(oscillator.frequency() == 440.0);
    REQUIRE(oscillator.phase() == 0.25);
}


TEST_CASE(
    "WaveOscillator rejects invalid amplitude without changing state",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator oscillator(WaveGenerator::generateSine(64, 48000.0), 48000.0);

    REQUIRE(oscillator.setAmplitude(0.5f));
    REQUIRE(oscillator.setAmplitude(0.0f));
    REQUIRE(oscillator.amplitude() == 0.0f);

    REQUIRE_FALSE(oscillator.setAmplitude(std::numeric_limits<float>::infinity()));
    REQUIRE(oscillator.amplitude() == 0.0f);

    REQUIRE_FALSE(oscillator.setAmplitude(std::numeric_limits<float>::quiet_NaN()));
    REQUIRE(oscillator.amplitude() == 0.0f);
}


TEST_CASE(
    "WaveOscillator amplitude change preserves phase",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator oscillator(WaveGenerator::generateSine(64, 48000.0), 48000.0);

    REQUIRE(oscillator.setPhase(0.375));
    REQUIRE(oscillator.setAmplitude(0.25f));

    REQUIRE(oscillator.phase() == 0.375);
    REQUIRE(oscillator.amplitude() == 0.25f);
}


TEST_CASE(
    "WaveOscillator accepts negative amplitude",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator oscillator(WaveGenerator::generateSine(64, 48000.0), 48000.0);

    REQUIRE(oscillator.setAmplitude(-0.5f));
    REQUIRE(oscillator.amplitude() == -0.5f);
}


TEST_CASE(
    "WaveOscillator advances phase while muted",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator oscillator(WaveGenerator::generateSine(64, 48000.0), 48000.0);

    REQUIRE(oscillator.setFrequency(480.0));
    oscillator.setMuted(true);
    REQUIRE(oscillator.isMuted());

    const double initial_phase = oscillator.phase();

    const float sample = oscillator.nextSample();

    REQUIRE(sample == 0.0f);
    REQUIRE(oscillator.phase() > initial_phase);
    REQUIRE(oscillator.isMuted());
}


TEST_CASE(
    "WaveOscillator resumes output after unmuting",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator oscillator(WaveGenerator::generateSine(64, 48000.0), 48000.0);

    oscillator.setMuted(true);
    oscillator.nextSample();

    const double phase_before_unmuting = oscillator.phase();

    oscillator.setMuted(false);

    REQUIRE_FALSE(oscillator.isMuted());
    REQUIRE(oscillator.phase() == phase_before_unmuting);
    REQUIRE(oscillator.nextSample() != 0.0f);
}


TEST_CASE(
    "WaveOscillator normalizes phase",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator oscillator(WaveGenerator::generateSine(64, 48000.0), 48000.0);

    REQUIRE(oscillator.setPhase(1.25));
    REQUIRE(oscillator.phase() == Catch::Approx(0.25));

    REQUIRE(oscillator.setPhase(-0.25));
    REQUIRE(oscillator.phase() == Catch::Approx(0.75));

    REQUIRE(oscillator.setPhase(2.0));
    REQUIRE(oscillator.phase() == Catch::Approx(0.0));
}


TEST_CASE(
    "WaveOscillator rejects invalid phase without changing state",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator oscillator(WaveGenerator::generateSine(64, 48000.0), 48000.0);

    REQUIRE(oscillator.setPhase(0.375));

    REQUIRE_FALSE(oscillator.setPhase(std::numeric_limits<double>::infinity()));
    REQUIRE(oscillator.phase() == 0.375);

    REQUIRE_FALSE(oscillator.setPhase(-std::numeric_limits<double>::infinity()));
    REQUIRE(oscillator.phase() == 0.375);

    REQUIRE_FALSE(oscillator.setPhase(std::numeric_limits<double>::quiet_NaN()));
    REQUIRE(oscillator.phase() == 0.375);
}


TEST_CASE(
    "WaveOscillator updates frequency and phase atomically",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator oscillator(WaveGenerator::generateSawtooth(64, 48000.0), 48000.0);

    REQUIRE(oscillator.setFrequencyAndPhase(880.0, 0.25));
    REQUIRE(oscillator.frequency() == 880.0);
    REQUIRE(oscillator.phase() == 0.25);

    REQUIRE_FALSE(oscillator.setFrequencyAndPhase(1200.0, std::numeric_limits<double>::quiet_NaN()));
    REQUIRE(oscillator.frequency() == 880.0);
    REQUIRE(oscillator.phase() == 0.25);

    REQUIRE_FALSE(oscillator.setFrequencyAndPhase(24000.0, 0.5));
    REQUIRE(oscillator.frequency() == 880.0);
    REQUIRE(oscillator.phase() == 0.25);
}


TEST_CASE(
    "WaveOscillator replaces wave frequency set",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator oscillator(WaveGenerator::generateSawtooth(64, 48000.0), 48000.0);

    REQUIRE(oscillator.setFrequency(440.0));
    REQUIRE(oscillator.setPhase(0.375));

    WaveFrequencySet replacement = WaveGenerator::generateSquare(64, 48000.0);

    REQUIRE(oscillator.setWaveFrequencySet(std::move(replacement)));

    REQUIRE(oscillator.frequency() == 440.0);
    REQUIRE(oscillator.phase() == 0.375);
    REQUIRE(oscillator.isPlaying());
}


TEST_CASE(
    "WaveOscillator rejects empty wave frequency set",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator oscillator(WaveGenerator::generateSawtooth(64, 48000.0), 48000.0);

    REQUIRE(oscillator.setFrequency(440.0));
    REQUIRE(oscillator.setPhase(0.375));

    WaveFrequencySet empty_frequency_set;

    REQUIRE_FALSE(oscillator.setWaveFrequencySet(std::move(empty_frequency_set)));

    REQUIRE(oscillator.frequency() == 440.0);
    REQUIRE(oscillator.phase() == 0.375);
    REQUIRE(oscillator.isPlaying());
}


TEST_CASE(
    "WaveOscillator block rendering matches individual samples",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator block_oscillator(WaveGenerator::generateSawtooth(64, 48000.0), 48000.0);
    WaveOscillator sample_oscillator(WaveGenerator::generateSawtooth(64, 48000.0), 48000.0);

    REQUIRE(block_oscillator.setFrequency(440.0));
    REQUIRE(sample_oscillator.setFrequency(440.0));

    std::array<float, 128> block_samples{};
    block_oscillator.render(block_samples);

    for (std::size_t sample_index = 0; sample_index < block_samples.size(); ++sample_index) {
        REQUIRE(block_samples[sample_index] == Catch::Approx(sample_oscillator.nextSample()));
    }
}


TEST_CASE(
    "WaveOscillator additive rendering preserves existing samples",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator additive_oscillator(
        WaveGenerator::generateSine(64, 48000.0),
        48000.0
    );
    WaveOscillator reference_oscillator(
        WaveGenerator::generateSine(64, 48000.0),
        48000.0
    );

    REQUIRE(additive_oscillator.setFrequency(440.0));
    REQUIRE(reference_oscillator.setFrequency(440.0));

    std::array<float, 64> additive_samples{};
    std::array<float, 64> reference_samples{};

    additive_samples.fill(0.25f);

    reference_oscillator.render(reference_samples);
    additive_oscillator.renderAdditive(additive_samples);

    for (std::size_t sample_index = 0;
         sample_index < additive_samples.size();
         ++sample_index
    ) {
        REQUIRE(
            additive_samples[sample_index] ==
            Catch::Approx(0.25f + reference_samples[sample_index])
        );
    }
}


TEST_CASE(
    "WaveOscillator consecutive blocks preserve phase continuity",
    "[Synth][WaveOscillator]"
) {
    WaveOscillator block_oscillator(WaveGenerator::generateSine(64, 48000.0), 48000.0);
    WaveOscillator continuous_oscillator(WaveGenerator::generateSine(64, 48000.0), 48000.0);

    REQUIRE(block_oscillator.setFrequency(440.0));
    REQUIRE(continuous_oscillator.setFrequency(440.0));

    std::array<float, 64> first_block{};
    std::array<float, 64> second_block{};
    std::array<float, 128> continuous_block{};

    block_oscillator.render(first_block);
    block_oscillator.render(second_block);
    continuous_oscillator.render(continuous_block);

    for (std::size_t sample_index = 0; sample_index < first_block.size(); ++sample_index) {
        REQUIRE(first_block[sample_index] == Catch::Approx(continuous_block[sample_index]));
        REQUIRE(second_block[sample_index] == Catch::Approx(continuous_block[sample_index + 64]));
    }

    REQUIRE(block_oscillator.phase() == Catch::Approx(continuous_oscillator.phase()));
}
