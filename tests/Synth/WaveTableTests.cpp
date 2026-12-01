
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/Synth/WaveTable.hpp>
#include <grain/Synth/WaveTableBank.hpp>

#include <utility>
#include <limits>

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


TEST_CASE("WaveTable handles empty and invalid access", "[Synth][WaveTable]")
{
    WaveTable empty_wave_table;

    REQUIRE(empty_wave_table.empty());
    REQUIRE(empty_wave_table.sampleAt(0.5) == 0.0f);
    REQUIRE_FALSE(empty_wave_table.setSample(0, 1.0f));

    WaveTable wave_table(4);

    REQUIRE_FALSE(wave_table.setSample(4, 1.0f));
}


TEST_CASE("WaveTable clears its samples",  "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.setSample(0, 1.0f);
    wave_table.setSample(1, -1.0f);

    wave_table.clear();

    REQUIRE(wave_table.sampleAt(0.0) == 0.0f);
    REQUIRE(wave_table.sampleAt(0.25) == 0.0f);
}


TEST_CASE("WaveTable generates a sine wave", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.generateSine();

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(0.0f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(0.0f).margin(1e-6));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(-1.0f));
}


TEST_CASE("WaveTable generates a triangle wave", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.generateTriangle();

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(-1.0f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(0.0f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(0.0f));
}


TEST_CASE("WaveTable generates a sawtooth wave", "[Synth][WaveTable]") {
    WaveTable wave_table(4);

    wave_table.generateSaw();

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(-1.0f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(-0.5f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(0.0f));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(0.5f));
}


TEST_CASE("WaveTable generates a square wave", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.generateSquare();

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(-1.0f));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(-1.0f));
}


TEST_CASE("WaveTable generates a pulse wave", "[Synth][WaveTable]")
{
    WaveTable wave_table(100);

    REQUIRE(wave_table.generatePulse(0.25));

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.20) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.30) == Catch::Approx(-1.0f));
}


TEST_CASE("WaveTable rejects invalid pulse widths", "[Synth][WaveTable]")
{
    WaveTable wave_table(100);

    REQUIRE_FALSE(wave_table.generatePulse(0.0));
    REQUIRE_FALSE(wave_table.generatePulse(1.0));
    REQUIRE_FALSE(wave_table.generatePulse(-0.1));
    REQUIRE_FALSE(wave_table.generatePulse(1.1));
    REQUIRE_FALSE(wave_table.generatePulse(
        std::numeric_limits<double>::quiet_NaN()
    ));
}


TEST_CASE("WaveTable inverts its samples", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.setSample(0, 1.0f);
    wave_table.setSample(1, 0.5f);
    wave_table.setSample(2, 0.0f);
    wave_table.setSample(3, -1.0f);

    wave_table.invert();

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(-1.0f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(-0.5f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(0.0f));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(1.0f));
}


TEST_CASE("WaveTable normalizes its amplitude", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.setSample(0, 0.5f);
    wave_table.setSample(1, 1.0f);
    wave_table.setSample(2, -2.0f);
    wave_table.setSample(3, 0.5f);

    wave_table.normalize();

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(0.25f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(0.5f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(-1.0f));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(0.25f));
}


TEST_CASE("WaveTable scales its amplitude", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.setSample(0, 1.0f);
    wave_table.setSample(1, 0.5f);
    wave_table.setSample(2, -0.5f);
    wave_table.setSample(3, -1.0f);

    wave_table.scale(0.5f);

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(0.5f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(0.25f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(-0.25f));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(-0.5f));
}


TEST_CASE("WaveTable generates a rectified sine wave", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.generateRectifiedSine();

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(0.0f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(0.0f).margin(1e-6));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(0.0f));
}


TEST_CASE("WaveTable generates an absolute sine wave", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.generateAbsoluteSine();

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(0.0f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(0.0f).margin(1e-6));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(1.0f));
}


TEST_CASE("WaveTable generates an alternating sine wave", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.generateAlternatingSine();

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(0.0f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(0.0f).margin(1e-6));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(-1.0f));
}


TEST_CASE("WaveTable generates a camel sine wave", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.generateCamelSine();

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(0.0f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(0.0f).margin(1e-6));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(-1.0f));
}


TEST_CASE("WaveTable applies a power transformation", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.setSample(0, 1.0f);
    wave_table.setSample(1, 0.5f);
    wave_table.setSample(2, -0.5f);
    wave_table.setSample(3, -1.0f);

    REQUIRE(wave_table.applyPower(2.0));

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(0.25f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(-0.25f));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(-1.0f));
}


TEST_CASE("WaveTable rejects invalid power exponents", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    REQUIRE_FALSE(wave_table.applyPower(0.0));
    REQUIRE_FALSE(wave_table.applyPower(-1.0));
    REQUIRE_FALSE(wave_table.applyPower(
        std::numeric_limits<double>::quiet_NaN()
    ));
}


TEST_CASE("WaveTable offsets its samples", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.setSample(0, -1.0f);
    wave_table.setSample(1, -0.5f);
    wave_table.setSample(2, 0.5f);
    wave_table.setSample(3, 1.0f);

    wave_table.offset(0.25f);

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(-0.75f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(-0.25f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(0.75f));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(1.25f));
}


TEST_CASE("WaveTable generates a nucleus wave", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.generateNucleus();

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(0.0f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(0.0f).margin(1e-6));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(-1.0f));
}


TEST_CASE("WaveTable generates a Fibonacci harmonic wave", "[Synth][WaveTable]")
{
    WaveTable wave_table(1024);

    wave_table.generateFibonacci();

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(0.0f).margin(1e-6));
    REQUIRE(wave_table.sampleAt(0.25) > 0.0f);
    REQUIRE(wave_table.sampleAt(0.75) < 0.0f);

    float maximum = 0.0f;

    for (std::size_t index = 0; index < wave_table.size(); ++index) {
        maximum = std::max(maximum, std::abs(wave_table.sampleAt(
            static_cast<double>(index) / wave_table.size()
        )));
    }

    REQUIRE(maximum <= 1.0f);
}


TEST_CASE("WaveTable generates waveforms by type", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    REQUIRE(wave_table.generate(WaveformType::Sine));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(1.0f));

    REQUIRE(wave_table.generate(WaveformType::Square));
    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(1.0f));

    REQUIRE(wave_table.generate(WaveformType::Triangle));
    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(-1.0f));
}


TEST_CASE(
    "WaveTable generates pulse waveforms with custom width",
    "[Synth][WaveTable]"
) {
    WaveTable wave_table(100);

    REQUIRE(wave_table.generate(WaveformType::Pulse, 0.25));

    REQUIRE(wave_table.sampleAt(0.10) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.30) == Catch::Approx(-1.0f));
}


TEST_CASE("WaveTable reports its peak amplitude", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.setSample(0, 0.25f);
    wave_table.setSample(1, -0.75f);
    wave_table.setSample(2, 0.5f);
    wave_table.setSample(3, -0.25f);

    REQUIRE(wave_table.peakAmplitude() == Catch::Approx(0.75f));
}


TEST_CASE("WaveTable calculates its mean value", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.setSample(0, -1.0f);
    wave_table.setSample(1, -0.5f);
    wave_table.setSample(2, 0.5f);
    wave_table.setSample(3, 1.0f);

    REQUIRE(wave_table.mean() == Catch::Approx(0.0f));

    wave_table.offset(0.25f);

    REQUIRE(wave_table.mean() == Catch::Approx(0.25f));
}


TEST_CASE("WaveTable detects silence", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    REQUIRE(wave_table.isSilent());

    wave_table.setSample(0, 0.5f);

    REQUIRE_FALSE(wave_table.isSilent());

    wave_table.clear();

    REQUIRE(wave_table.isSilent());
}


TEST_CASE("WaveTable removes its DC offset", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.setSample(0, -0.5f);
    wave_table.setSample(1, 0.5f);
    wave_table.setSample(2, 1.0f);
    wave_table.setSample(3, 1.0f);

    REQUIRE(wave_table.mean() == Catch::Approx(0.5f));

    wave_table.removeDC();

    REQUIRE(wave_table.mean() == Catch::Approx(0.0f));
    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(-1.0f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(0.0f));
}


TEST_CASE("WaveTable normalizes to a target amplitude", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.setSample(0, 0.5f);
    wave_table.setSample(1, -1.0f);
    wave_table.setSample(2, 0.25f);
    wave_table.setSample(3, -0.5f);

    REQUIRE(wave_table.normalizeTo(0.5f));
    REQUIRE(wave_table.peakAmplitude() == Catch::Approx(0.5f));

    REQUIRE_FALSE(wave_table.normalizeTo(-1.0f));
    REQUIRE_FALSE(wave_table.normalizeTo(
        std::numeric_limits<float>::quiet_NaN()
    ));
}


TEST_CASE("WaveTable reverses its samples", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.setSample(0, 0.25f);
    wave_table.setSample(1, 0.5f);
    wave_table.setSample(2, 0.75f);
    wave_table.setSample(3, 1.0f);

    wave_table.reverse();

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(1.0f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(0.75f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(0.5f));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(0.25f));
}


TEST_CASE("WaveTable rotates its samples", "[Synth][WaveTable]")
{
    WaveTable wave_table(4);

    wave_table.setSample(0, 0.0f);
    wave_table.setSample(1, 0.25f);
    wave_table.setSample(2, 0.5f);
    wave_table.setSample(3, 0.75f);

    wave_table.rotate(1);

    REQUIRE(wave_table.sampleAt(0.0) == Catch::Approx(0.25f));
    REQUIRE(wave_table.sampleAt(0.25) == Catch::Approx(0.5f));
    REQUIRE(wave_table.sampleAt(0.5) == Catch::Approx(0.75f));
    REQUIRE(wave_table.sampleAt(0.75) == Catch::Approx(0.0f));
}


TEST_CASE("WaveTable validates its samples", "[Synth][WaveTable]")
{
    WaveTable empty_wave_table;

    REQUIRE_FALSE(empty_wave_table.isValid());

    WaveTable wave_table(4);

    wave_table.setSample(0, 0.0f);
    wave_table.setSample(1, 0.5f);
    wave_table.setSample(2, -0.5f);
    wave_table.setSample(3, 1.0f);

    REQUIRE(wave_table.isValid());

    wave_table.setSample(2, std::numeric_limits<float>::quiet_NaN());

    REQUIRE_FALSE(wave_table.isValid());
}


TEST_CASE("WaveTableBank stores and provides wave tables", "[Synth][WaveTable]")
{
    WaveTableBank bank;

    REQUIRE(bank.empty());
    REQUIRE(bank.size() == 0);

    WaveTable first_table(4);
    first_table.generateSine();

    WaveTable second_table(8);
    second_table.generateSaw();

    REQUIRE(bank.addTable(std::move(first_table), 20.0));
    REQUIRE(bank.addTable(std::move(second_table), 40.0));

    REQUIRE(bank.size() == 2);
    REQUIRE_FALSE(bank.empty());

    REQUIRE(bank.tableAt(0) != nullptr);
    REQUIRE(bank.tableAt(1) != nullptr);
    REQUIRE(bank.tableAt(2) == nullptr);

    REQUIRE(bank.tableAt(0)->size() == 4);
    REQUIRE(bank.tableAt(1)->size() == 8);
}


TEST_CASE(
    "WaveTableBank provides const access to wave tables",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    WaveTable wave_table(4);
    wave_table.generateSine();

    REQUIRE(bank.addTable(std::move(wave_table), 20.0));

    const WaveTableBank& const_bank = bank;

    REQUIRE(const_bank.tableAt(0) != nullptr);
    REQUIRE(const_bank.tableAt(0)->size() == 4);
    REQUIRE(const_bank.tableAt(1) == nullptr);
}


TEST_CASE("WaveTableBank clears its wave tables", "[Synth][WaveTable]")
{
    WaveTableBank bank;

    REQUIRE(bank.addTable(WaveTable(4), 20.0));
    REQUIRE(bank.addTable(WaveTable(8), 40.0));

    bank.clear();

    REQUIRE(bank.empty());
    REQUIRE(bank.size() == 0);
    REQUIRE(bank.tableAt(0) == nullptr);
}


TEST_CASE(
    "WaveTableBank stores tables with base frequencies",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.empty());
    REQUIRE(bank.size() == 0);

    WaveTable first_table(4);
    first_table.generateSine();

    WaveTable second_table(8);
    second_table.generateSaw();

    REQUIRE(bank.addTable(std::move(first_table), 20.0));
    REQUIRE(bank.addTable(std::move(second_table), 40.0));

    REQUIRE(bank.size() == 2);
    REQUIRE_FALSE(bank.empty());

    REQUIRE(bank.tableAt(0) != nullptr);
    REQUIRE(bank.tableAt(1) != nullptr);
    REQUIRE(bank.tableAt(2) == nullptr);

    REQUIRE(bank.tableAt(0)->size() == 4);
    REQUIRE(bank.tableAt(1)->size() == 8);

    REQUIRE(bank.baseFrequencyAt(0) == Catch::Approx(20.0));
    REQUIRE(bank.baseFrequencyAt(1) == Catch::Approx(40.0));
    REQUIRE(bank.baseFrequencyAt(2) == Catch::Approx(0.0));
}


TEST_CASE(
    "WaveTableBank provides const access to tables",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    WaveTable wave_table(4);
    wave_table.generateSine();

    REQUIRE(bank.addTable(std::move(wave_table), 20.0));

    const WaveTableBank& const_bank = bank;

    REQUIRE(const_bank.tableAt(0) != nullptr);
    REQUIRE(const_bank.tableAt(0)->size() == 4);
    REQUIRE(const_bank.tableAt(1) == nullptr);

    REQUIRE(const_bank.baseFrequencyAt(0) == Catch::Approx(20.0));
}


TEST_CASE(
    "WaveTableBank clears its tables",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.addTable(WaveTable(4), 20.0));
    REQUIRE(bank.addTable(WaveTable(8), 40.0));

    bank.clear();

    REQUIRE(bank.empty());
    REQUIRE(bank.size() == 0);
    REQUIRE(bank.tableAt(0) == nullptr);
    REQUIRE(bank.baseFrequencyAt(0) == Catch::Approx(0.0));
}


TEST_CASE(
    "WaveTableBank selects tables by frequency",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.addTable(WaveTable(4), 20.0));
    REQUIRE(bank.addTable(WaveTable(8), 40.0));
    REQUIRE(bank.addTable(WaveTable(16), 80.0));

    REQUIRE(bank.tableForFrequency(10.0)->size() == 4);
    REQUIRE(bank.tableForFrequency(20.0)->size() == 4);
    REQUIRE(bank.tableForFrequency(30.0)->size() == 4);
    REQUIRE(bank.tableForFrequency(40.0)->size() == 8);
    REQUIRE(bank.tableForFrequency(60.0)->size() == 8);
    REQUIRE(bank.tableForFrequency(80.0)->size() == 16);
    REQUIRE(bank.tableForFrequency(100.0)->size() == 16);
}


TEST_CASE(
    "WaveTableBank selects the correct table when entries are unordered",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.addTable(WaveTable(16), 80.0));
    REQUIRE(bank.addTable(WaveTable(4), 20.0));
    REQUIRE(bank.addTable(WaveTable(8), 40.0));

    REQUIRE(bank.tableForFrequency(30.0)->size() == 4);
    REQUIRE(bank.tableForFrequency(60.0)->size() == 8);
    REQUIRE(bank.tableForFrequency(100.0)->size() == 16);
}


TEST_CASE(
    "WaveTableBank returns null for frequency selection when empty",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.tableForFrequency(440.0) == nullptr);
}


TEST_CASE(
    "WaveTableBank rejects invalid base frequencies",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE_FALSE(bank.addTable(WaveTable(4), 0.0));
    REQUIRE_FALSE(bank.addTable(WaveTable(4), -20.0));
    REQUIRE_FALSE(bank.addTable(
        WaveTable(4),
        std::numeric_limits<double>::infinity()
    ));
    REQUIRE_FALSE(bank.addTable(
        WaveTable(4),
        -std::numeric_limits<double>::infinity()
    ));
    REQUIRE_FALSE(bank.addTable(
        WaveTable(4),
        std::numeric_limits<double>::quiet_NaN()
    ));

    REQUIRE(bank.empty());
    REQUIRE(bank.size() == 0);
}


TEST_CASE(
    "WaveTableBank accepts valid base frequencies",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.addTable(WaveTable(4), 20.0));
    REQUIRE(bank.addTable(WaveTable(8), 440.0));

    REQUIRE(bank.size() == 2);
    REQUIRE(bank.baseFrequencyAt(0) == Catch::Approx(20.0));
    REQUIRE(bank.baseFrequencyAt(1) == Catch::Approx(440.0));
}


TEST_CASE(
    "WaveTableBank rejects duplicate base frequencies",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.addTable(WaveTable(4), 20.0));
    REQUIRE_FALSE(bank.addTable(WaveTable(8), 20.0));

    REQUIRE(bank.size() == 1);
    REQUIRE(bank.baseFrequencyAt(0) == Catch::Approx(20.0));
}


TEST_CASE(
    "WaveTableBank returns lowest base frequency",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.lowestBaseFrequency() == Catch::Approx(0.0));

    REQUIRE(bank.addTable(WaveTable(4), 80.0));
    REQUIRE(bank.addTable(WaveTable(8), 20.0));
    REQUIRE(bank.addTable(WaveTable(16), 40.0));

    REQUIRE(bank.lowestBaseFrequency() == Catch::Approx(20.0));
}


TEST_CASE(
    "WaveTableBank returns highest base frequency",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.highestBaseFrequency() == Catch::Approx(0.0));

    REQUIRE(bank.addTable(WaveTable(4), 80.0));
    REQUIRE(bank.addTable(WaveTable(8), 20.0));
    REQUIRE(bank.addTable(WaveTable(16), 40.0));

    REQUIRE(bank.highestBaseFrequency() == Catch::Approx(80.0));
}


TEST_CASE(
    "WaveTableBank updates frequency range after clearing",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.addTable(WaveTable(4), 20.0));
    REQUIRE(bank.addTable(WaveTable(8), 80.0));

    bank.clear();

    REQUIRE(bank.lowestBaseFrequency() == Catch::Approx(0.0));
    REQUIRE(bank.highestBaseFrequency() == Catch::Approx(0.0));
}


TEST_CASE(
    "WaveTableBank selects neighboring tables for a frequency",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.addTable(WaveTable(4), 20.0));
    REQUIRE(bank.addTable(WaveTable(8), 40.0));
    REQUIRE(bank.addTable(WaveTable(16), 80.0));

    const WaveTableSelection selection =
        bank.selectTablesForFrequency(60.0);

    REQUIRE(selection.lower_table_ != nullptr);
    REQUIRE(selection.upper_table_ != nullptr);
    REQUIRE(selection.lower_table_->size() == 8);
    REQUIRE(selection.upper_table_->size() == 16);
    REQUIRE(selection.interpolation_ == Catch::Approx(0.5));
}


TEST_CASE(
    "WaveTableBank selects the same table for an exact frequency",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.addTable(WaveTable(4), 20.0));
    REQUIRE(bank.addTable(WaveTable(8), 40.0));
    REQUIRE(bank.addTable(WaveTable(16), 80.0));

    const WaveTableSelection selection =
        bank.selectTablesForFrequency(40.0);

    REQUIRE(selection.lower_table_ != nullptr);
    REQUIRE(selection.upper_table_ != nullptr);
    REQUIRE(selection.lower_table_ == selection.upper_table_);
    REQUIRE(selection.interpolation_ == Catch::Approx(0.0));
}


TEST_CASE(
    "WaveTableBank clamps selection outside its frequency range",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.addTable(WaveTable(4), 20.0));
    REQUIRE(bank.addTable(WaveTable(8), 40.0));
    REQUIRE(bank.addTable(WaveTable(16), 80.0));

    const WaveTableSelection below =
        bank.selectTablesForFrequency(10.0);

    REQUIRE(below.lower_table_ == below.upper_table_);
    REQUIRE(below.lower_table_->size() == 4);

    const WaveTableSelection above =
        bank.selectTablesForFrequency(100.0);

    REQUIRE(above.lower_table_ == above.upper_table_);
    REQUIRE(above.lower_table_->size() == 16);
}


TEST_CASE(
    "WaveTableBank rejects invalid frequency selection",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.addTable(WaveTable(4), 20.0));

    REQUIRE(bank.selectTablesForFrequency(0.0).lower_table_ == nullptr);
    REQUIRE(bank.selectTablesForFrequency(-10.0).lower_table_ == nullptr);
    REQUIRE(
        bank.selectTablesForFrequency(
            std::numeric_limits<double>::quiet_NaN()
        ).lower_table_ == nullptr
    );
}


TEST_CASE(
    "WaveTableBank samples from the selected table",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    WaveTable lower_table(4);
    lower_table.generate(WaveformType::Square);
    lower_table.scale(0.25f);

    WaveTable upper_table(4);
    upper_table.generate(WaveformType::Square);
    upper_table.scale(0.75f);

    REQUIRE(bank.addTable(std::move(lower_table), 20.0));
    REQUIRE(bank.addTable(std::move(upper_table), 40.0));

    REQUIRE(bank.sampleAt(0.125, 20.0) == Catch::Approx(0.25f));
    REQUIRE(bank.sampleAt(0.125, 40.0) == Catch::Approx(0.75f));
}


TEST_CASE(
    "WaveTableBank blends samples between neighboring tables",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    WaveTable lower_table(4);
    lower_table.generate(WaveformType::Square);
    lower_table.scale(0.2f);

    WaveTable upper_table(4);
    upper_table.generate(WaveformType::Square);
    upper_table.scale(0.8f);

    REQUIRE(bank.addTable(std::move(lower_table), 20.0));
    REQUIRE(bank.addTable(std::move(upper_table), 40.0));

    REQUIRE(bank.sampleAt(0.125, 30.0) == Catch::Approx(0.5f));
}


TEST_CASE(
    "WaveTableBank clamps sample selection outside its frequency range",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    WaveTable lower_table(4);
    lower_table.generate(WaveformType::Square);
    lower_table.scale(0.2f);

    WaveTable upper_table(4);
    upper_table.generate(WaveformType::Square);
    upper_table.scale(0.8f);

    REQUIRE(bank.addTable(std::move(lower_table), 20.0));
    REQUIRE(bank.addTable(std::move(upper_table), 40.0));

    REQUIRE(bank.sampleAt(0.125, 10.0) == Catch::Approx(0.2f));
    REQUIRE(bank.sampleAt(0.125, 80.0) == Catch::Approx(0.8f));
}


TEST_CASE(
    "WaveTableBank returns silence for invalid sample frequency",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    WaveTable wave_table(4);
    wave_table.generate(WaveformType::Square);

    REQUIRE(bank.addTable(std::move(wave_table), 20.0));

    REQUIRE(bank.sampleAt(0.125, 0.0) == Catch::Approx(0.0f));
    REQUIRE(bank.sampleAt(0.125, -10.0) == Catch::Approx(0.0f));
}


TEST_CASE(
    "WaveTableBank reports lower base frequency for selection",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.addTable(WaveTable(4), 20.0));
    REQUIRE(bank.addTable(WaveTable(8), 40.0));
    REQUIRE(bank.addTable(WaveTable(16), 80.0));

    REQUIRE(bank.lowerBaseFrequencyFor(60.0) == Catch::Approx(40.0));
    REQUIRE(bank.lowerBaseFrequencyFor(20.0) == Catch::Approx(20.0));
    REQUIRE(bank.lowerBaseFrequencyFor(10.0) == Catch::Approx(20.0));
}


TEST_CASE(
    "WaveTableBank reports upper base frequency for selection",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.addTable(WaveTable(4), 20.0));
    REQUIRE(bank.addTable(WaveTable(8), 40.0));
    REQUIRE(bank.addTable(WaveTable(16), 80.0));

    REQUIRE(bank.upperBaseFrequencyFor(60.0) == Catch::Approx(80.0));
    REQUIRE(bank.upperBaseFrequencyFor(40.0) == Catch::Approx(40.0));
    REQUIRE(bank.upperBaseFrequencyFor(100.0) == Catch::Approx(80.0));
}


TEST_CASE(
    "WaveTableBank returns zero base frequencies for invalid selection",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE(bank.lowerBaseFrequencyFor(100.0) == Catch::Approx(0.0));
    REQUIRE(bank.upperBaseFrequencyFor(100.0) == Catch::Approx(0.0));

    REQUIRE(bank.addTable(WaveTable(4), 20.0));

    REQUIRE(bank.lowerBaseFrequencyFor(0.0) == Catch::Approx(0.0));
    REQUIRE(bank.upperBaseFrequencyFor(0.0) == Catch::Approx(0.0));
}


TEST_CASE(
    "WaveTableBank rejects empty wave tables",
    "[Synth][WaveTable]"
) {
    WaveTableBank bank;

    REQUIRE_FALSE(bank.addTable(WaveTable(), 20.0));
    REQUIRE(bank.empty());
    REQUIRE(bank.size() == 0);

    REQUIRE(bank.addTable(WaveTable(4), 20.0));
    REQUIRE(bank.size() == 1);
}