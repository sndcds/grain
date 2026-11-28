
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/FirstOrderFilter.hpp>

#include <cmath>

namespace Grain::DSPTests {

using Grain::DSP::FirstOrderFilter;
using Grain::Result;

TEST_CASE("FirstOrderFilter configures a low-pass filter", "[DSP][FirstOrderFilter]")
{
    FirstOrderFilter filter;

    REQUIRE(filter.configure(
        FirstOrderFilter::Type::LowPass,
        48000.0f,
        1000.0f
    ) == Result::Success);

    const float output = filter.process(1.0f);

    REQUIRE(std::isfinite(output));
    REQUIRE(output > 0.0f);
    REQUIRE(output < 1.0f);
}


TEST_CASE("FirstOrderFilter configures a high-pass filter", "[DSP][FirstOrderFilter]")
{
    FirstOrderFilter filter;

    REQUIRE(filter.configure(
        FirstOrderFilter::Type::HighPass,
        48000.0f,
        1000.0f
    ) == Result::Success);

    const float output = filter.process(1.0f);

    REQUIRE(std::isfinite(output));
    REQUIRE(output > 0.0f);
    REQUIRE(output < 1.0f);
}


TEST_CASE("FirstOrderFilter low-pass has -3 dB gain at cutoff", "[DSP][FirstOrderFilter]")
{
    FirstOrderFilter filter;

    constexpr float sampleRate = 48000.0f;
    constexpr float frequency = 1000.0f;
    constexpr float pi = 3.14159265358979323846f;

    REQUIRE(filter.configure(
        FirstOrderFilter::Type::LowPass,
        sampleRate,
        frequency
    ) == Result::Success);

    double inputEnergy = 0.0;
    double outputEnergy = 0.0;

    for (int i = 0; i < 48000; ++i) {
        const float input = std::sin(
            2.0f * pi * frequency * static_cast<float>(i) / sampleRate
        );

        const float output = filter.process(input);

        if (i >= 24000) {
            inputEnergy += static_cast<double>(input) * input;
            outputEnergy += static_cast<double>(output) * output;
        }
    }

    const float gain = static_cast<float>(
        std::sqrt(outputEnergy / inputEnergy)
    );

    REQUIRE(gain == Catch::Approx(0.70710678f).margin(0.01f));
}


TEST_CASE("FirstOrderFilter high-pass has -3 dB gain at cutoff", "[DSP][FirstOrderFilter]")
{
    FirstOrderFilter filter;

    constexpr float sampleRate = 48000.0f;
    constexpr float frequency = 1000.0f;
    constexpr float pi = 3.14159265358979323846f;

    REQUIRE(filter.configure(
        FirstOrderFilter::Type::HighPass,
        sampleRate,
        frequency
    ) == Result::Success);

    double inputEnergy = 0.0;
    double outputEnergy = 0.0;

    for (int i = 0; i < 48000; ++i) {
        const float input = std::sin(
            2.0f * pi * frequency * static_cast<float>(i) / sampleRate
        );

        const float output = filter.process(input);

        if (i >= 24000) {
            inputEnergy += static_cast<double>(input) * input;
            outputEnergy += static_cast<double>(output) * output;
        }
    }

    const float gain = static_cast<float>(
        std::sqrt(outputEnergy / inputEnergy)
    );

    REQUIRE(gain == Catch::Approx(0.70710678f).margin(0.01f));
}


TEST_CASE("FirstOrderFilter reset clears filter state", "[DSP][FirstOrderFilter]")
{
    FirstOrderFilter filter;
    FirstOrderFilter reference;

    REQUIRE(filter.configure(
        FirstOrderFilter::Type::LowPass, 48000.0f, 1000.0f
    ) == Result::Success);

    REQUIRE(reference.configure(
        FirstOrderFilter::Type::LowPass, 48000.0f, 1000.0f
    ) == Result::Success);

    for (int i = 0; i < 32; ++i) {
        static_cast<void>(filter.process(1.0f));
    }

    filter.reset();

    REQUIRE(filter.process(1.0f) == Catch::Approx(reference.process(1.0f)));
}


TEST_CASE("FirstOrderFilter frequency changes preserve finite operation", "[DSP][FirstOrderFilter]")
{
    FirstOrderFilter filter;

    REQUIRE(filter.configure(
        FirstOrderFilter::Type::LowPass, 48000.0f, 1000.0f
    ) == Result::Success);

    for (int i = 0; i < 32; ++i) {
        static_cast<void>(filter.process(1.0f));
    }

    REQUIRE(filter.setFrequency(5000.0f) == Result::Success);

    for (int i = 0; i < 32; ++i) {
        REQUIRE(std::isfinite(filter.process(0.5f)));
    }
}


TEST_CASE("FirstOrderFilter rejects invalid configuration", "[DSP][FirstOrderFilter]")
{
    FirstOrderFilter filter;

    REQUIRE(filter.configure(
        FirstOrderFilter::Type::LowPass, 0.0f, 1000.0f
    ) == Result::InvalidArgument);

    REQUIRE(filter.configure(
        FirstOrderFilter::Type::LowPass, 48000.0f, 0.0f
    ) == Result::InvalidArgument);

    REQUIRE(filter.configure(
        FirstOrderFilter::Type::LowPass, 48000.0f, 24000.0f
    ) == Result::InvalidArgument);

    REQUIRE(filter.configure(
        static_cast<FirstOrderFilter::Type>(255), 48000.0f, 1000.0f
    ) == Result::InvalidArgument);
}


TEST_CASE("FirstOrderFilter rejects invalid frequency changes", "[DSP][FirstOrderFilter]")
{
    FirstOrderFilter filter;

    REQUIRE(filter.configure(
        FirstOrderFilter::Type::LowPass, 48000.0f, 1000.0f
    ) == Result::Success);

    REQUIRE(filter.setFrequency(0.0f) == Result::InvalidArgument);
    REQUIRE(filter.setFrequency(24000.0f) == Result::InvalidArgument);
    REQUIRE(filter.setFrequency(NAN) == Result::InvalidArgument);
}

} // namespace Grain::DSPTests
