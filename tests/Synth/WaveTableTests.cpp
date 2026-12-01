
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/Synth/WaveTable.hpp>

using namespace Grain::Synth;

TEST_CASE("WaveTable stores and retrieves samples", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    REQUIRE(wave_table.size() == 4);
    REQUIRE(wave_table.setSample(0, 0.0f));
    REQUIRE(wave_table.setSample(1, 1.0f));
    REQUIRE(wave_table.setSample(2, 0.0f));
    REQUIRE(wave_table.setSample(3, -1.0f));

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(0.0f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(0.0f));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(-1.0f));
}


TEST_CASE("WaveTable interpolates between samples", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.setSample(0, 0.0f);
    wave_table.setSample(1, 1.0f);
    wave_table.setSample(2, 0.0f);
    wave_table.setSample(3, -1.0f);

    REQUIRE(wave_table.sampleAt(0.125) == Catch::Approx(0.5f));
}


TEST_CASE("WaveTable wraps phase", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.setSample(0, 0.0f);
    wave_table.setSample(1, 1.0f);
    wave_table.setSample(2, 0.0f);
    wave_table.setSample(3, -1.0f);

    REQUIRE(wave_table.sampleAt(1.25) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(-0.75) == Catch::Approx(1.0f));
}


TEST_CASE("WaveTable handles empty and invalid access", "[Synth][WaveTable]") {
    WaveTable empty_wave_table;

    REQUIRE(empty_wave_table.empty());
    REQUIRE(empty_wave_table.sampleAt(0.5) == 0.0f);
    REQUIRE_FALSE(empty_wave_table.setSample(0, 1.0f));

    WaveTable wave_table(4);

    REQUIRE_FALSE(wave_table.setSample(4, 1.0f));
}


TEST_CASE("WaveTable clears its samples",  "[Synth][WaveTable]") {
    WaveTable wave_table(4);

    wave_table.setSample(0, 1.0f);
    wave_table.setSample(1, -1.0f);

    wave_table.clear();

    REQUIRE(wave_table.sampleAt(0.0) == 0.0f);
    REQUIRE(wave_table.sampleAt(0.25) == 0.0f);
}


TEST_CASE("WaveTable generates a sine wave", "[Synth][WaveTable]") {
    WaveTable wave_table(4);

    wave_table.generateSine();

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(0.0f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(0.0f).margin(1e-6));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(-1.0f));
}