#include <grain/Synth/WaveOscillator.hpp>
#include <grain/Synth/WaveGenerator.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>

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


TEST_CASE("WaveOscillator stores its sample rate", "[WaveOscillator]")
{
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(128, 44100.0),
        44100.0);

    REQUIRE(oscillator.sampleRate() == 44100.0);
}


TEST_CASE("WaveOscillator sets its phase", "[WaveOscillator]")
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
    "[WaveOscillator]"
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


TEST_CASE("WaveOscillator applies amplitude", "[WaveOscillator]")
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
    "[WaveOscillator]"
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
    "[WaveOscillator]"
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
    "[WaveOscillator]"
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
    "[WaveOscillator]"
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
    REQUIRE(oscillator.phase() == Catch::Approx(0.0));
}


TEST_CASE(
    "WaveOscillator renders additively into a buffer",
    "[WaveOscillator]"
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
    "[WaveOscillator]"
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
    "[WaveOscillator]"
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


TEST_CASE("WaveOscillator reports its playback state", "[WaveOscillator]")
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


TEST_CASE("WaveOscillator stops playback", "[WaveOscillator]")
{
    Grain::Synth::WaveOscillator oscillator(
        Grain::Synth::WaveGenerator::generateSine(128, 48000.0),
        48000.0);

    REQUIRE(oscillator.setFrequency(880.0));
    REQUIRE(oscillator.setAmplitude(0.5f));
    REQUIRE(oscillator.setPhase(0.375));

    oscillator.stop();

    REQUIRE(oscillator.phase() == 0.0);
    REQUIRE(oscillator.isMuted());
    REQUIRE(oscillator.frequency() == 880.0);
    REQUIRE(oscillator.amplitude() == 0.5f);
}


TEST_CASE(
    "WaveOscillator does not advance phase when stopped",
    "[WaveOscillator]"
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


TEST_CASE("WaveOscillator resumes after stopping", "[WaveOscillator]")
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