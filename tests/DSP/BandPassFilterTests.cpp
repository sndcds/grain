
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/BandPassFilter.hpp>

#include <cmath>
#include <numbers>
#include <vector>

using Grain::DSP::BandPassFilter;
using Grain::Result;

namespace Grain::DSPTests {

namespace {

auto measureGain(
    BandPassFilter& filter,
    float sampleRate,
    float frequency
) -> float {

    constexpr int32_t sampleCount = 48000;
    constexpr int32_t skipCount = 12000;

    filter.reset();

    float inputEnergy = 0.0f;
    float outputEnergy = 0.0f;

    const float angularFrequency =
        2.0f * std::numbers::pi_v<float> * frequency / sampleRate;

    for (int32_t index = 0; index < sampleCount; ++index) {
        const float input = std::sin(angularFrequency * static_cast<float>(index));
        const float output = filter.process(input);

        if (index >= skipCount) {
            inputEnergy += input * input;
            outputEnergy += output * output;
        }
    }

    return std::sqrt(outputEnergy / inputEnergy);
}

} // namespace


TEST_CASE("BandPassFilter configures a frequency range", "[DSP][BandPassFilter]") {
    BandPassFilter filter;

    REQUIRE(filter.configure(48000.0f, 500.0f, 2000.0f) == Result::Success);

    REQUIRE(filter.lowFrequency() == Catch::Approx(500.0f));
    REQUIRE(filter.highFrequency() == Catch::Approx(2000.0f));
    REQUIRE(filter.centerFrequency() == Catch::Approx(1000.0f));
    REQUIRE(filter.q() == Catch::Approx(1000.0f / 1500.0f));
}


TEST_CASE("BandPassFilter passes frequencies near its center", "[DSP][BandPassFilter]") {
    BandPassFilter filter;

    REQUIRE(filter.configure(48000.0f, 500.0f, 2000.0f) == Result::Success);

    const float gain = measureGain(filter, 48000.0f, 1000.0f);

    REQUIRE(gain > 0.99f);
}


TEST_CASE("BandPassFilter attenuates frequencies outside its range", "[DSP][BandPassFilter]") {
    BandPassFilter filter;

    REQUIRE(filter.configure(48000.0f, 500.0f, 2000.0f) == Result::Success);

    const float lowGain = measureGain(filter, 48000.0f, 100.0f);
    const float highGain = measureGain(filter, 48000.0f, 10000.0f);

    REQUIRE(lowGain < 0.3f);
    REQUIRE(highGain < 0.3f);
}


TEST_CASE("BandPassFilter resets its internal state", "[DSP][BandPassFilter]") {
    BandPassFilter filter;

    REQUIRE(filter.configure(48000.0f, 500.0f, 2000.0f) == Result::Success);

    for (int32_t index = 0; index < 1000; ++index) {
        (void)filter.process(1.0f);
    }

    filter.reset();

    const float output = filter.process(0.0f);

    REQUIRE(output == Catch::Approx(0.0f).margin(1.0e-7f));
}


TEST_CASE("BandPassFilter updates its frequency range", "[DSP][BandPassFilter]") {
    BandPassFilter filter;

    REQUIRE(filter.configure(48000.0f, 500.0f, 2000.0f) == Result::Success);

    REQUIRE(filter.setFrequencyRange(1000.0f, 4000.0f) == Result::Success);

    REQUIRE(filter.lowFrequency() == Catch::Approx(1000.0f));
    REQUIRE(filter.highFrequency() == Catch::Approx(4000.0f));
    REQUIRE(filter.centerFrequency() == Catch::Approx(2000.0f));
    REQUIRE(filter.q() == Catch::Approx(2000.0f / 3000.0f));
}


TEST_CASE("BandPassFilter rejects invalid configuration", "[DSP][BandPassFilter]") {
    BandPassFilter filter;

    REQUIRE(filter.configure(48000.0f, 500.0f, 2000.0f) == Result::Success);

    REQUIRE(filter.configure(0.0f, 500.0f, 2000.0f) == Result::InvalidArgument);
    REQUIRE(filter.configure(48000.0f, 0.0f, 2000.0f) == Result::InvalidArgument);
    REQUIRE(filter.configure(48000.0f, 2000.0f, 500.0f) == Result::InvalidArgument);
    REQUIRE(filter.configure(48000.0f, 500.0f, 24000.0f) == Result::InvalidArgument);

    REQUIRE(filter.lowFrequency() == Catch::Approx(500.0f));
    REQUIRE(filter.highFrequency() == Catch::Approx(2000.0f));
}


TEST_CASE("BandPassFilter rejects invalid frequency range updates", "[DSP][BandPassFilter]") {
    BandPassFilter filter;

    REQUIRE(filter.configure(48000.0f, 500.0f, 2000.0f) == Result::Success);

    REQUIRE(filter.setFrequencyRange(0.0f, 2000.0f) == Result::InvalidArgument);
    REQUIRE(filter.setFrequencyRange(2000.0f, 500.0f) == Result::InvalidArgument);
    REQUIRE(filter.setFrequencyRange(500.0f, 24000.0f) == Result::InvalidArgument);

    REQUIRE(filter.lowFrequency() == Catch::Approx(500.0f));
    REQUIRE(filter.highFrequency() == Catch::Approx(2000.0f));
}


TEST_CASE("BandPassFilter supports block processing", "[DSP][BandPassFilter]") {
    constexpr std::size_t sampleCount = 256;

    BandPassFilter scalarFilter;
    BandPassFilter blockFilter;

    REQUIRE(scalarFilter.configure(48000.0f, 500.0f, 2000.0f) == Result::Success);
    REQUIRE(blockFilter.configure(48000.0f, 500.0f, 2000.0f) == Result::Success);

    std::vector<float> input(sampleCount);
    std::vector<float> scalarOutput(sampleCount);
    std::vector<float> blockOutput(sampleCount);

    for (std::size_t index = 0; index < sampleCount; ++index) {
        input[index] = std::sin(
            2.0f * std::numbers::pi_v<float> * 1000.0f *
            static_cast<float>(index) / 48000.0f
        );

        scalarOutput[index] = scalarFilter.process(input[index]);
    }

    REQUIRE(
        blockFilter.process(input, blockOutput) == Result::Success
    );

    for (std::size_t index = 0; index < sampleCount; ++index) {
        REQUIRE(blockOutput[index] == Catch::Approx(scalarOutput[index]).margin(1.0e-6f));
    }

    REQUIRE(blockFilter.process(input, input) == Result::Success);
}


TEST_CASE("BandPassFilter rejects mismatched block sizes", "[DSP][BandPassFilter]") {
    BandPassFilter filter;

    REQUIRE(filter.configure(48000.0f, 500.0f, 2000.0f) == Result::Success);

    std::vector<float> input(16, 1.0f);
    std::vector<float> output(8, 0.0f);

    REQUIRE(filter.process(input, output) == Result::InvalidArgument);
}

} // namespace Grain::DSPTests
