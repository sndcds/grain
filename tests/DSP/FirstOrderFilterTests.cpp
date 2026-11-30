
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/FirstOrderFilter.hpp>

#include <cmath>
#include <array>
#include <cstddef>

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

    constexpr float sample_rate = 48000.0f;
    constexpr float frequency = 1000.0f;
    constexpr float pi = 3.14159265358979323846f;

    REQUIRE(filter.configure(
        FirstOrderFilter::Type::LowPass,
        sample_rate,
        frequency
    ) == Result::Success);

    double input_energy = 0.0;
    double output_energy = 0.0;

    for (int i = 0; i < 48000; ++i) {
        const float input = std::sin(
            2.0f * pi * frequency * static_cast<float>(i) / sample_rate
        );

        const float output = filter.process(input);

        if (i >= 24000) {
            input_energy += static_cast<double>(input) * input;
            output_energy += static_cast<double>(output) * output;
        }
    }

    const float gain = static_cast<float>(
        std::sqrt(output_energy / input_energy)
    );

    REQUIRE(gain == Catch::Approx(0.70710678f).margin(0.01f));
}


TEST_CASE("FirstOrderFilter high-pass has -3 dB gain at cutoff", "[DSP][FirstOrderFilter]")
{
    FirstOrderFilter filter;

    constexpr float sample_rate = 48000.0f;
    constexpr float frequency = 1000.0f;
    constexpr float pi = 3.14159265358979323846f;

    REQUIRE(filter.configure(
        FirstOrderFilter::Type::HighPass,
        sample_rate,
        frequency
    ) == Result::Success);

    double input_energy = 0.0;
    double output_energy = 0.0;

    for (int i = 0; i < 48000; ++i) {
        const float input = std::sin(
            2.0f * pi * frequency * static_cast<float>(i) / sample_rate
        );

        const float output = filter.process(input);

        if (i >= 24000) {
            input_energy += static_cast<double>(input) * input;
            output_energy += static_cast<double>(output) * output;
        }
    }

    const float gain = static_cast<float>(
        std::sqrt(output_energy / input_energy)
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



TEST_CASE("FirstOrderFilter block processing matches scalar processing", "[DSP][FirstOrderFilter]")
{
    FirstOrderFilter scalar_filter;
    FirstOrderFilter block_filter;

    REQUIRE(scalar_filter.configure(
        FirstOrderFilter::Type::LowPass, 48000.0f, 2000.0f
    ) == Result::Success);

    REQUIRE(block_filter.configure(
        FirstOrderFilter::Type::LowPass, 48000.0f, 2000.0f
    ) == Result::Success);

    const std::array<float, 8> input = {
        1.0f, 0.5f, -0.5f, 0.25f, 0.0f, -1.0f, 0.75f, 0.0f
    };

    std::array<float, 8> scalar_output{};
    std::array<float, 8> block_output{};

    for (std::size_t i = 0; i < input.size(); ++i) {
        scalar_output[i] = scalar_filter.process(input[i]);
    }

    REQUIRE(block_filter.process(input, block_output) == Result::Success);

    for (std::size_t i = 0; i < input.size(); ++i) {
        REQUIRE(block_output[i] == Catch::Approx(scalar_output[i]));
    }
}


TEST_CASE("FirstOrderFilter supports in-place block processing", "[DSP][FirstOrderFilter]")
{
    FirstOrderFilter scalar_filter;
    FirstOrderFilter in_place_filter;

    REQUIRE(scalar_filter.configure(
        FirstOrderFilter::Type::HighPass, 48000.0f, 2000.0f
    ) == Result::Success);

    REQUIRE(in_place_filter.configure(
        FirstOrderFilter::Type::HighPass, 48000.0f, 2000.0f
    ) == Result::Success);

    std::array<float, 6> samples = {
        1.0f, 0.5f, -0.5f, 0.25f, 0.0f, -1.0f
    };

    std::array<float, 6> expected{};

    for (std::size_t i = 0; i < samples.size(); ++i) {
        expected[i] = scalar_filter.process(samples[i]);
    }

    REQUIRE(in_place_filter.process(samples, samples) == Result::Success);

    for (std::size_t i = 0; i < samples.size(); ++i) {
        REQUIRE(samples[i] == Catch::Approx(expected[i]));
    }
}


TEST_CASE("FirstOrderFilter rejects invalid frequency changes transactionally", "[DSP][FirstOrderFilter]")
{
    FirstOrderFilter filter;
    FirstOrderFilter reference;

    REQUIRE(filter.configure(
        FirstOrderFilter::Type::LowPass, 48000.0f, 1000.0f
    ) == Result::Success);

    REQUIRE(reference.configure(
        FirstOrderFilter::Type::LowPass, 48000.0f, 1000.0f
    ) == Result::Success);

    for (int i = 0; i < 16; ++i) {
        const float input = (i % 2 == 0) ? 1.0f : -0.5f;

        REQUIRE(filter.process(input) == Catch::Approx(reference.process(input)));
    }

    REQUIRE(filter.setFrequency(0.0f) == Result::InvalidArgument);
    REQUIRE(filter.setFrequency(24000.0f) == Result::InvalidArgument);
    REQUIRE(filter.setFrequency(NAN) == Result::InvalidArgument);

    for (int i = 0; i < 16; ++i) {
        const float input = (i % 2 == 0) ? 0.75f : -0.25f;

        REQUIRE(filter.process(input) == Catch::Approx(reference.process(input)));
    }
}


} // namespace Grain::DSPTests
