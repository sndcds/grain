
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/AllPassFilter.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace Grain::DSP::AllPassFilterTests {

constexpr float SampleRate = 48000.0f;


auto measureGain(
    AllPassFilter& filter,
    float frequency,
    float sampleRate
) -> float
{
    filter.reset();

    constexpr int32_t sampleCount = 48000;
    constexpr int32_t skipCount = 12000;

    const float omega =
        2.0f * std::numbers::pi_v<float> * frequency / sampleRate;

    float inputEnergy = 0.0f;
    float outputEnergy = 0.0f;

    for (int32_t index = 0; index < sampleCount; ++index) {
        const float input = std::sin(omega * static_cast<float>(index));
        const float output = filter.process(input);

        if (index >= skipCount) {
            inputEnergy += input * input;
            outputEnergy += output * output;
        }
    }

    return std::sqrt(outputEnergy / inputEnergy);
}


TEST_CASE("AllPassFilter configures successfully", "[DSP][AllPassFilter]")
{
    AllPassFilter filter;

    REQUIRE(
        filter.configure(SampleRate, 1000.0f) ==
        Result::Success
    );

    REQUIRE(filter.frequency() == Catch::Approx(1000.0f));
    REQUIRE(filter.q() == Catch::Approx(0.70710678f));

    REQUIRE(
        filter.configure(SampleRate, 5000.0f, 2.0f) ==
        Result::Success
    );

    REQUIRE(filter.frequency() == Catch::Approx(5000.0f));
    REQUIRE(filter.q() == Catch::Approx(2.0f));
}


TEST_CASE("AllPassFilter preserves magnitude response", "[DSP][AllPassFilter]")
{
    AllPassFilter filter;

    REQUIRE(filter.configure(SampleRate, 2000.0f, 0.70710678f) == Result::Success);

    constexpr std::array<float, 8> frequencies {
        50.0f,
        100.0f,
        250.0f,
        500.0f,
        1000.0f,
        2000.0f,
        5000.0f,
        10000.0f
    };

    for (const float frequency : frequencies) {
        const float gain = measureGain(filter, frequency, SampleRate);

        REQUIRE(gain == Catch::Approx(1.0f).margin(0.002f));
    }
}



TEST_CASE("AllPassFilter changes phase around its center frequency", "[DSP][AllPassFilter]")
{
    AllPassFilter filter;

    REQUIRE(filter.configure(SampleRate, 2000.0f, 0.70710678f) == Result::Success);

    constexpr int32_t sampleCount = 48000;
    constexpr int32_t skipCount = 12000;

    const float omega =
        2.0f * std::numbers::pi_v<float> * 2000.0f / SampleRate;

    float correlation = 0.0f;
    float inputEnergy = 0.0f;
    float outputEnergy = 0.0f;

    for (int32_t index = 0; index < sampleCount; ++index) {
        const float input = std::sin(omega * static_cast<float>(index));
        const float output = filter.process(input);

        if (index >= skipCount) {
            correlation += input * output;
            inputEnergy += input * input;
            outputEnergy += output * output;
        }
    }

    const float normalizedCorrelation =
        correlation / std::sqrt(inputEnergy * outputEnergy);

    REQUIRE(normalizedCorrelation < -0.99f);
}


TEST_CASE("AllPassFilter reset clears its state", "[DSP][AllPassFilter]")
{
    AllPassFilter filter;

    REQUIRE(filter.configure(SampleRate, 1000.0f) == Result::Success);

    for (int32_t index = 0; index < 100; ++index) {
        static_cast<void>(filter.process(1.0f));
    }

    filter.reset();

    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f).margin(0.000001f));
}


TEST_CASE("AllPassFilter updates parameters", "[DSP][AllPassFilter]")
{
    AllPassFilter filter;

    REQUIRE(filter.configure(SampleRate, 1000.0f, 0.7f) == Result::Success);

    REQUIRE(filter.setFrequency(4000.0f) == Result::Success);
    REQUIRE(filter.frequency() == Catch::Approx(4000.0f));

    REQUIRE(filter.setQ(1.5f) == Result::Success);
    REQUIRE(filter.q() == Catch::Approx(1.5f));
}


TEST_CASE("AllPassFilter rejects invalid configuration", "[DSP][AllPassFilter]")
{
    AllPassFilter filter;

    REQUIRE(filter.configure(0.0f, 1000.0f) == Result::InvalidArgument);
    REQUIRE(filter.configure(SampleRate, 0.0f) == Result::InvalidArgument);
    REQUIRE(filter.configure(SampleRate, SampleRate * 0.5f) == Result::InvalidArgument);
    REQUIRE(filter.configure(SampleRate, 1000.0f, 0.0f) == Result::InvalidArgument);
    REQUIRE(filter.configure(SampleRate, 1000.0f, -1.0f) == Result::InvalidArgument);
    REQUIRE(filter.configure(SampleRate, 1000.0f, NAN) == Result::InvalidArgument);

    REQUIRE(filter.configure(SampleRate, 1000.0f) == Result::Success);

    REQUIRE(filter.setFrequency(0.0f) == Result::InvalidArgument);
    REQUIRE(filter.setFrequency(SampleRate * 0.5f) == Result::InvalidArgument);
    REQUIRE(filter.setQ(0.0f) == Result::InvalidArgument);
    REQUIRE(filter.setQ(NAN) == Result::InvalidArgument);

    REQUIRE(filter.frequency() == Catch::Approx(1000.0f));
    REQUIRE(filter.q() == Catch::Approx(0.70710678f));
}


TEST_CASE("AllPassFilter supports block processing", "[DSP][AllPassFilter]")
{
    AllPassFilter scalarFilter;
    AllPassFilter blockFilter;

    REQUIRE(scalarFilter.configure(SampleRate, 1200.0f, 0.8f) == Result::Success);
    REQUIRE(blockFilter.configure(SampleRate, 1200.0f, 0.8f) == Result::Success);

    constexpr std::array<float, 8> input {
        1.0f, 0.5f, -0.25f, 0.75f,
        -1.0f, 0.0f, 0.25f, -0.5f
    };

    std::array<float, 8> expected {};
    std::array<float, 8> actual {};

    for (std::size_t index = 0; index < input.size(); ++index) {
        expected[index] = scalarFilter.process(input[index]);
    }

    REQUIRE(blockFilter.process(input, actual) == Result::Success);

    for (std::size_t index = 0; index < input.size(); ++index) {
        REQUIRE(actual[index] == Catch::Approx(expected[index]).margin(0.000001f));
    }

    AllPassFilter inPlaceFilter;
    REQUIRE(inPlaceFilter.configure(SampleRate, 1200.0f, 0.8f) == Result::Success);

    auto inPlace = input;
    REQUIRE(inPlaceFilter.process(inPlace, inPlace) == Result::Success);

    for (std::size_t index = 0; index < input.size(); ++index) {
        REQUIRE(inPlace[index] == Catch::Approx(expected[index]).margin(0.000001f));
    }

    REQUIRE(blockFilter.process(
        std::span<const float>(input.data(), 4),
        std::span<float>(actual.data(), 3)
    ) == Result::InvalidArgument);
}

} // namespace Grain::DSP::AllPassFilterTests
