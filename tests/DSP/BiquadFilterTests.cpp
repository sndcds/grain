#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/BiquadFilter.hpp>

#include <array>
#include <cmath>

namespace Grain::DSPTests {

using Grain::DSP::BiquadFilter;
using Grain::Result;

TEST_CASE("BiquadFilter configures a low-pass filter", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;

    REQUIRE(filter.configure(BiquadFilter::Type::LowPass, 48000.0f, 1000.0f) ==
            Result::Success);

    REQUIRE(filter.process(1.0f) > 0.0f);
}


TEST_CASE("BiquadFilter low-pass attenuates high frequencies", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;

    REQUIRE(filter.configure(BiquadFilter::Type::LowPass, 48000.0f, 1000.0f) ==
            Result::Success);

    float output_energy = 0.0f;

    for (int i = 0; i < 48000; ++i) {
        const float input = std::sin(
            2.0f * 3.14159265358979323846f * 10000.0f *
            static_cast<float>(i) / 48000.0f
        );

        const float output = filter.process(input);
        output_energy += output * output;
    }

    REQUIRE(output_energy < 100.0f);
}


TEST_CASE("BiquadFilter high-pass attenuates low frequencies", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;

    REQUIRE(filter.configure(BiquadFilter::Type::HighPass, 48000.0f, 1000.0f) ==
            Result::Success);

    float output_energy = 0.0f;

    for (int i = 0; i < 48000; ++i) {
        const float input = std::sin(
            2.0f * 3.14159265358979323846f * 100.0f *
            static_cast<float>(i) / 48000.0f
        );

        const float output = filter.process(input);
        output_energy += output * output;
    }

    REQUIRE(output_energy < 100.0f);
}


TEST_CASE("BiquadFilter notch attenuates its center frequency", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;

    REQUIRE(filter.configure(BiquadFilter::Type::Notch, 48000.0f, 1000.0f) ==
            Result::Success);

    float input_energy = 0.0f;
    float output_energy = 0.0f;

    for (int i = 0; i < 48000; ++i) {
        const float input = std::sin(
            2.0f * 3.14159265358979323846f * 1000.0f *
            static_cast<float>(i) / 48000.0f
        );

        const float output = filter.process(input);

        input_energy += input * input;
        output_energy += output * output;
    }

    REQUIRE(output_energy < input_energy * 0.001f);
}


TEST_CASE("BiquadFilter reset clears its internal state", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;

    REQUIRE(filter.configure(BiquadFilter::Type::LowPass, 48000.0f, 1000.0f) ==
            Result::Success);

    for (int i = 0; i < 100; ++i) {
        static_cast<void>(filter.process(1.0f));
    }

    filter.reset();

    REQUIRE(filter.process(0.0f) == 0.0f);
}


TEST_CASE("BiquadFilter parameter changes preserve processing state", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;

    REQUIRE(filter.configure(BiquadFilter::Type::LowPass, 48000.0f, 1000.0f) ==
            Result::Success);

    for (int i = 0; i < 10; ++i) {
        static_cast<void>(filter.process(1.0f));
    }

    REQUIRE(filter.setFrequency(2000.0f) == Result::Success);
    REQUIRE(filter.setQ(1.0f) == Result::Success);
    REQUIRE(filter.setGainDB(3.0f) == Result::Success);

    REQUIRE(std::isfinite(filter.process(0.0f)));
}


TEST_CASE("BiquadFilter rejects invalid configuration", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;

    REQUIRE(filter.configure(BiquadFilter::Type::LowPass, 0.0f, 1000.0f) ==
            Result::InvalidArgument);

    REQUIRE(filter.configure(BiquadFilter::Type::LowPass, 48000.0f, 24000.0f) ==
            Result::InvalidArgument);

    REQUIRE(filter.configure(BiquadFilter::Type::LowPass, 48000.0f, 1000.0f, 0.0f) ==
            Result::InvalidArgument);

    REQUIRE(filter.configure(BiquadFilter::Type::LowPass, 48000.0f, 1000.0f, 1.0f, 61.0f) ==
            Result::InvalidArgument);
}


TEST_CASE("BiquadFilter rejects invalid parameter changes", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;

    REQUIRE(filter.configure(BiquadFilter::Type::LowPass, 48000.0f, 1000.0f) ==
            Result::Success);

    REQUIRE(filter.setFrequency(0.0f) == Result::InvalidArgument);
    REQUIRE(filter.setFrequency(24000.0f) == Result::InvalidArgument);
    REQUIRE(filter.setQ(0.0f) == Result::InvalidArgument);
    REQUIRE(filter.setGainDB(61.0f) == Result::InvalidArgument);
}


TEST_CASE("BiquadFilter band-pass passes its center frequency", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;

    REQUIRE(filter.configure(BiquadFilter::Type::BandPass, 48000.0f, 1000.0f) ==
            Result::Success);

    float input_energy = 0.0f;
    float output_energy = 0.0f;

    for (int i = 0; i < 48000; ++i) {
        const float input = std::sin(
            2.0f * 3.14159265358979323846f * 1000.0f *
            static_cast<float>(i) / 48000.0f
        );

        const float output = filter.process(input);

        input_energy += input * input;
        output_energy += output * output;
    }

    REQUIRE(output_energy > input_energy * 0.45f);
}


TEST_CASE("BiquadFilter peak filter applies gain", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;

    REQUIRE(filter.configure(
        BiquadFilter::Type::Peak, 48000.0f, 1000.0f, 1.0f, 6.0f
    ) == Result::Success);

    float output_energy = 0.0f;

    for (int i = 0; i < 48000; ++i) {
        const float input = std::sin(
            2.0f * 3.14159265358979323846f * 1000.0f *
            static_cast<float>(i) / 48000.0f
        );

        const float output = filter.process(input);
        output_energy += output * output;
    }

    REQUIRE(output_energy > 30000.0f);
}


TEST_CASE("BiquadFilter low shelf applies low-frequency gain", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;

    REQUIRE(filter.configure(
        BiquadFilter::Type::LowShelf, 48000.0f, 1000.0f, 0.70710678f, 6.0f
    ) == Result::Success);

    float output_energy = 0.0f;

    for (int i = 0; i < 48000; ++i) {
        const float input = std::sin(
            2.0f * 3.14159265358979323846f * 100.0f *
            static_cast<float>(i) / 48000.0f
        );

        const float output = filter.process(input);
        output_energy += output * output;
    }

    REQUIRE(output_energy > 30000.0f);
}


TEST_CASE("BiquadFilter high shelf applies high-frequency gain", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;

    REQUIRE(filter.configure(
        BiquadFilter::Type::HighShelf, 48000.0f, 1000.0f, 0.70710678f, 6.0f
    ) == Result::Success);

    float output_energy = 0.0f;

    for (int i = 0; i < 48000; ++i) {
        const float input = std::sin(
            2.0f * 3.14159265358979323846f * 10000.0f *
            static_cast<float>(i) / 48000.0f
        );

        const float output = filter.process(input);
        output_energy += output * output;
    }

    REQUIRE(output_energy > 30000.0f);
}


TEST_CASE("BiquadFilter rejects invalid shelf coefficients transactionally", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;
    BiquadFilter reference;

    REQUIRE(filter.configure(
        BiquadFilter::Type::LowShelf, 48000.0f, 1000.0f, 0.70710678f, 6.0f
    ) == Result::Success);

    REQUIRE(reference.configure(
        BiquadFilter::Type::LowShelf, 48000.0f, 1000.0f, 0.70710678f, 6.0f
    ) == Result::Success);

    REQUIRE(filter.setQ(100.0f) == Result::InvalidArgument);

    for (int i = 0; i < 32; ++i) {
        const float input = (i % 2 == 0) ? 1.0f : -0.5f;

        REQUIRE(filter.process(input) == reference.process(input));
    }
}


TEST_CASE("BiquadFilter preserves its configuration after failed reconfiguration", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;
    BiquadFilter reference;

    REQUIRE(filter.configure(
        BiquadFilter::Type::LowPass, 48000.0f, 1000.0f
    ) == Result::Success);

    REQUIRE(reference.configure(
        BiquadFilter::Type::LowPass, 48000.0f, 1000.0f
    ) == Result::Success);

    REQUIRE(filter.configure(
        BiquadFilter::Type::LowShelf, 48000.0f, 1000.0f, 100.0f, 6.0f
    ) == Result::InvalidArgument);

    for (int i = 0; i < 32; ++i) {
        const float input = (i % 2 == 0) ? 1.0f : -0.5f;

        REQUIRE(filter.process(input) == reference.process(input));
    }
}


TEST_CASE("BiquadFilter block processing matches scalar processing", "[DSP][BiquadFilter]")
{
    BiquadFilter scalar_filter;
    BiquadFilter block_filter;

    REQUIRE(scalar_filter.configure(
        BiquadFilter::Type::LowPass, 48000.0f, 2000.0f, 0.8f
    ) == Result::Success);

    REQUIRE(block_filter.configure(
        BiquadFilter::Type::LowPass, 48000.0f, 2000.0f, 0.8f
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


TEST_CASE("BiquadFilter supports in-place block processing", "[DSP][BiquadFilter]")
{
    BiquadFilter scalar_filter;
    BiquadFilter in_place_filter;

    REQUIRE(scalar_filter.configure(
        BiquadFilter::Type::LowPass, 48000.0f, 2000.0f
    ) == Result::Success);

    REQUIRE(in_place_filter.configure(
        BiquadFilter::Type::LowPass, 48000.0f, 2000.0f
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


TEST_CASE("BiquadFilter accepts empty blocks", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;

    REQUIRE(filter.configure(
        BiquadFilter::Type::LowPass, 48000.0f, 1000.0f
    ) == Result::Success);

    const std::span<const float> input;
    const std::span<float> output;

    REQUIRE(filter.process(input, output) == Result::Success);
}


TEST_CASE("BiquadFilter rejects mismatched block sizes", "[DSP][BiquadFilter]")
{
    BiquadFilter filter;

    REQUIRE(filter.configure(
        BiquadFilter::Type::LowPass, 48000.0f, 1000.0f
    ) == Result::Success);

    const std::array<float, 3> input = {1.0f, 0.5f, -0.5f};
    std::array<float, 2> output{};

    REQUIRE(filter.process(input, output) == Result::InvalidArgument);
}

} // namespace Grain::DSPTests