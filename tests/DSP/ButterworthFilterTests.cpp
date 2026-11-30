
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/ButterworthFilter.hpp>

#include <array>
#include <cmath>
#include <cstdint>

namespace Grain::DSPTests {

using Grain::DSP::ButterworthFilter;
using Grain::Result;

TEST_CASE("ButterworthFilter configures supported orders", "[DSP][ButterworthFilter]")
{
    ButterworthFilter filter;

    for (uint32_t order = 1; order <= 8; ++order) {
        REQUIRE(filter.configure(
            ButterworthFilter::Type::LowPass,
            48000.0f,
            1000.0f,
            order
        ) == Result::Success);

        REQUIRE(filter.order() == order);
        REQUIRE(std::isfinite(filter.process(1.0f)));
        filter.reset();
    }
}


TEST_CASE("ButterworthFilter low-pass has -3 dB gain at cutoff", "[DSP][ButterworthFilter]")
{
    constexpr float sample_rate = 48000.0f;
    constexpr float frequency = 1000.0f;
    constexpr float pi = 3.14159265358979323846f;

    for (uint32_t order = 1; order <= 8; ++order) {
        ButterworthFilter filter;

        REQUIRE(filter.configure(
            ButterworthFilter::Type::LowPass,
            sample_rate,
            frequency,
            order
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

        INFO("Order: " << order);
        REQUIRE(gain == Catch::Approx(0.70710678f).margin(0.015f));
    }
}


TEST_CASE("ButterworthFilter high-pass has -3 dB gain at cutoff", "[DSP][ButterworthFilter]")
{
    constexpr float sample_rate = 48000.0f;
    constexpr float frequency = 1000.0f;
    constexpr float pi = 3.14159265358979323846f;

    for (uint32_t order = 1; order <= 8; ++order) {
        ButterworthFilter filter;

        REQUIRE(filter.configure(
            ButterworthFilter::Type::HighPass,
            sample_rate,
            frequency,
            order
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

        INFO("Order: " << order);
        REQUIRE(gain == Catch::Approx(0.70710678f).margin(0.015f));
    }
}


TEST_CASE("ButterworthFilter low-pass attenuates high frequencies", "[DSP][ButterworthFilter]")
{
    ButterworthFilter filter;

    REQUIRE(filter.configure(
        ButterworthFilter::Type::LowPass, 48000.0f, 1000.0f, 4
    ) == Result::Success);

    double output_energy = 0.0;

    for (int i = 0; i < 48000; ++i) {
        const float input = std::sin(
            2.0f * 3.14159265358979323846f *
            10000.0f * static_cast<float>(i) / 48000.0f
        );

        const float output = filter.process(input);

        if (i >= 24000) {
            output_energy += static_cast<double>(output) * output;
        }
    }

    REQUIRE(output_energy < 1.0);
}


TEST_CASE("ButterworthFilter high-pass attenuates low frequencies", "[DSP][ButterworthFilter]")
{
    ButterworthFilter filter;

    REQUIRE(filter.configure(
        ButterworthFilter::Type::HighPass, 48000.0f, 1000.0f, 4
    ) == Result::Success);

    double output_energy = 0.0;

    for (int i = 0; i < 48000; ++i) {
        const float input = std::sin(
            2.0f * 3.14159265358979323846f *
            100.0f * static_cast<float>(i) / 48000.0f
        );

        const float output = filter.process(input);

        if (i >= 24000) {
            output_energy += static_cast<double>(output) * output;
        }
    }

    REQUIRE(output_energy < 1.0);
}


TEST_CASE("ButterworthFilter reset clears filter state", "[DSP][ButterworthFilter]")
{
    ButterworthFilter filter;
    ButterworthFilter reference;

    REQUIRE(filter.configure(
        ButterworthFilter::Type::LowPass, 48000.0f, 1000.0f, 4
    ) == Result::Success);

    REQUIRE(reference.configure(
        ButterworthFilter::Type::LowPass, 48000.0f, 1000.0f, 4
    ) == Result::Success);

    for (int i = 0; i < 32; ++i) {
        static_cast<void>(filter.process(1.0f));
    }

    filter.reset();

    REQUIRE(filter.process(1.0f) == Catch::Approx(reference.process(1.0f)));
}


TEST_CASE("ButterworthFilter frequency changes preserve finite operation", "[DSP][ButterworthFilter]")
{
    ButterworthFilter filter;

    REQUIRE(filter.configure(
        ButterworthFilter::Type::LowPass, 48000.0f, 1000.0f, 4
    ) == Result::Success);

    for (int i = 0; i < 32; ++i) {
        static_cast<void>(filter.process(1.0f));
    }

    REQUIRE(filter.setFrequency(5000.0f) == Result::Success);

    for (int i = 0; i < 32; ++i) {
        REQUIRE(std::isfinite(filter.process(0.5f)));
    }
}


TEST_CASE("ButterworthFilter rejects invalid configuration", "[DSP][ButterworthFilter]")
{
    ButterworthFilter filter;

    REQUIRE(filter.configure(
        ButterworthFilter::Type::LowPass, 48000.0f, 1000.0f, 0
    ) == Result::InvalidArgument);

    REQUIRE(filter.configure(
        ButterworthFilter::Type::LowPass, 48000.0f, 1000.0f, 17
    ) == Result::InvalidArgument);

    REQUIRE(filter.configure(
        ButterworthFilter::Type::LowPass, 0.0f, 1000.0f, 4
    ) == Result::InvalidArgument);

    REQUIRE(filter.configure(
        ButterworthFilter::Type::LowPass, 48000.0f, 24000.0f, 4
    ) == Result::InvalidArgument);

    REQUIRE(filter.configure(
        static_cast<ButterworthFilter::Type>(255),
        48000.0f,
        1000.0f,
        4
    ) == Result::InvalidArgument);
}


TEST_CASE("ButterworthFilter rejects invalid frequency changes", "[DSP][ButterworthFilter]")
{
    ButterworthFilter filter;

    REQUIRE(filter.configure(
        ButterworthFilter::Type::LowPass, 48000.0f, 1000.0f, 4
    ) == Result::Success);

    REQUIRE(filter.setFrequency(0.0f) == Result::InvalidArgument);
    REQUIRE(filter.setFrequency(24000.0f) == Result::InvalidArgument);
    REQUIRE(filter.setFrequency(NAN) == Result::InvalidArgument);
}


TEST_CASE("ButterworthFilter block processing matches scalar processing", "[DSP][ButterworthFilter]")
{
    ButterworthFilter scalar_filter;
    ButterworthFilter block_filter;

    REQUIRE(scalar_filter.configure(
        ButterworthFilter::Type::LowPass, 48000.0f, 2000.0f, 5
    ) == Result::Success);

    REQUIRE(block_filter.configure(
        ButterworthFilter::Type::LowPass, 48000.0f, 2000.0f, 5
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


TEST_CASE("ButterworthFilter supports in-place block processing", "[DSP][ButterworthFilter]")
{
    ButterworthFilter scalar_filter;
    ButterworthFilter in_place_filter;

    REQUIRE(scalar_filter.configure(
        ButterworthFilter::Type::HighPass, 48000.0f, 2000.0f, 4
    ) == Result::Success);

    REQUIRE(in_place_filter.configure(
        ButterworthFilter::Type::HighPass, 48000.0f, 2000.0f, 4
    ) == Result::Success);

    std::array<float, 8> samples = {
        1.0f, 0.5f, -0.5f, 0.25f, 0.0f, -1.0f, 0.75f, 0.0f
    };

    std::array<float, 8> expected{};

    for (std::size_t i = 0; i < samples.size(); ++i) {
        expected[i] = scalar_filter.process(samples[i]);
    }

    REQUIRE(in_place_filter.process(samples, samples) == Result::Success);

    for (std::size_t i = 0; i < samples.size(); ++i) {
        REQUIRE(samples[i] == Catch::Approx(expected[i]));
    }
}


TEST_CASE("ButterworthFilter rejects mismatched block sizes", "[DSP][ButterworthFilter]")
{
    ButterworthFilter filter;

    REQUIRE(filter.configure(
        ButterworthFilter::Type::LowPass, 48000.0f, 1000.0f, 4
    ) == Result::Success);

    const std::array<float, 3> input = {1.0f, 0.5f, -0.5f};
    std::array<float, 2> output{};

    REQUIRE(filter.process(input, output) == Result::InvalidArgument);
}


} // namespace Grain::DSPTests
