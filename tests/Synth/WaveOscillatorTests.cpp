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