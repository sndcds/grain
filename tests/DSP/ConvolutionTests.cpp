
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/Convolution.hpp>

#include <array>
#include <cstddef>
#include <vector>
#include <cmath>
#include <random>

namespace Grain::DSP::Tests {

namespace {

auto directConvolution(
    const std::vector<float>& input,
    const std::vector<float>& impulse_response
) -> std::vector<float> {

    std::vector<float> output(
        input.size() + impulse_response.size() - 1,
        0.0f
    );

    for (std::size_t i = 0; i < input.size(); ++i) {
        for (std::size_t j = 0; j < impulse_response.size(); ++j) {
            output[i + j] += input[i] * impulse_response[j];
        }
    }

    return output;
}

auto verifyConvolution(
    const std::vector<float>& input,
    const std::vector<float>& impulse_response,
    std::size_t partition_size
) -> void {

    ConvolutionConfiguration configuration;
    configuration.partition_size = partition_size;
    configuration.backend = FFTBackendType::Portable;

    std::vector<float> actual;

    REQUIRE(
        Convolution::process(
            input,
            impulse_response,
            actual,
            configuration
        ) == Result::Success
    );

    const std::vector<float> expected =
        directConvolution(input, impulse_response);

    REQUIRE(actual.size() == expected.size());

    for (std::size_t i = 0; i < expected.size(); ++i) {
        INFO("Sample index: " << i);
        REQUIRE(actual[i] == Catch::Approx(expected[i]).margin(1.0e-4f));
    }
}

} // namespace


TEST_CASE("Convolution basic functionality", "[DSP][Convolution]")
{
    SECTION("convolves two short signals")
    {
        const std::vector<float> input = {1.0f, 2.0f, 3.0f};
        const std::vector<float> impulse_response = {1.0f, 1.0f, 1.0f};

        verifyConvolution(input, impulse_response, 2);
    }

    SECTION("supports an impulse response with one sample")
    {
        const std::vector<float> input = {1.0f, 2.0f, 3.0f};
        const std::vector<float> impulse_response = {2.0f};

        verifyConvolution(input, impulse_response, 2);
    }

    SECTION("supports a single-sample input")
    {
        const std::vector<float> input = {2.0f};
        const std::vector<float> impulse_response = {1.0f, 2.0f, 3.0f};

        verifyConvolution(input, impulse_response, 2);
    }

    SECTION("supports negative samples")
    {
        const std::vector<float> input = {1.0f, -2.0f, 3.0f};
        const std::vector<float> impulse_response = {-1.0f, 0.5f};

        verifyConvolution(input, impulse_response, 2);
    }
}


TEST_CASE("Convolution partition sizes", "[DSP][Convolution]")
{
    const std::vector<float> input = {
        0.25f, -0.5f, 0.75f, 1.0f,
        -0.25f, 0.5f, -0.75f, 0.125f,
        0.625f, -0.375f, 0.875f
    };

    const std::vector<float> impulse_response = {
        0.5f, 0.25f, -0.125f, 0.75f,
        -0.5f, 0.125f, 0.25f
    };

    constexpr std::array<std::size_t, 5> partition_sizes = {
        1, 2, 3, 4, 8
    };

    for (const std::size_t partition_size : partition_sizes) {
        DYNAMIC_SECTION("Partition size: " << partition_size) {
            verifyConvolution(input, impulse_response, partition_size);
        }
    }
}


TEST_CASE("Convolution validates arguments", "[DSP][Convolution]")
{
    const std::vector<float> input = {1.0f, 2.0f};
    const std::vector<float> impulse_response = {1.0f, 1.0f};

    ConvolutionConfiguration configuration;
    configuration.partition_size = 2;
    configuration.backend = FFTBackendType::Portable;

    std::vector<float> output = {99.0f};

    SECTION("rejects empty input")
    {
        REQUIRE(
            Convolution::process(
                {},
                impulse_response,
                output,
                configuration
            ) == Result::InvalidArgument
        );

        REQUIRE(output.empty());
    }

    SECTION("rejects empty impulse response")
    {
        REQUIRE(
            Convolution::process(
                input,
                {},
                output,
                configuration
            ) == Result::InvalidArgument
        );

        REQUIRE(output.empty());
    }

    SECTION("rejects a zero partition size")
    {
        configuration.partition_size = 0;

        REQUIRE(
            Convolution::process(
                input,
                impulse_response,
                output,
                configuration
            ) == Result::InvalidArgument
        );

        REQUIRE(output.empty());
    }
}


TEST_CASE("Convolution longer signals", "[DSP][Convolution]")
{
    std::vector<float> input(4096);
    std::vector<float> impulse_response(1024);

    for (std::size_t i = 0; i < input.size(); ++i) {
        input[i] = std::sin(static_cast<float>(i) * 0.13f);
    }

    for (std::size_t i = 0; i < impulse_response.size(); ++i) {
        impulse_response[i] =
            std::exp(-static_cast<float>(i) * 0.01f);
    }

    verifyConvolution(input, impulse_response, 256);
}


TEST_CASE("Convolution deterministic random signals", "[DSP][Convolution]")
{
    std::mt19937 generator(12345);
    std::uniform_real_distribution<float> distribution(-1.0f, 1.0f);

    std::vector<float> input(2048);
    std::vector<float> impulse_response(513);

    for (float& sample : input) {
        sample = distribution(generator);
    }

    for (float& sample : impulse_response) {
        sample = distribution(generator);
    }

    verifyConvolution(input, impulse_response, 128);
}


TEST_CASE("Convolution preserves impulse response alignment", "[DSP][Convolution]")
{
    const std::vector<float> input = {
        1.0f, 0.0f, 0.0f, 0.0f
    };

    const std::vector<float> impulse_response = {
        0.0f, 0.0f, 0.5f, 0.0f, 0.25f
    };

    const std::vector<float> expected = {
        0.0f, 0.0f, 0.5f, 0.0f, 0.25f, 0.0f, 0.0f, 0.0f
    };

    std::vector<float> actual;

    ConvolutionConfiguration configuration;
    configuration.partition_size = 2;
    configuration.backend = FFTBackendType::Portable;

    REQUIRE(
        Convolution::process(
            input,
            impulse_response,
            actual,
            configuration
        ) == Result::Success
    );

    REQUIRE(actual.size() == expected.size());

    for (std::size_t i = 0; i < expected.size(); ++i) {
        REQUIRE(actual[i] == Catch::Approx(expected[i]).margin(1.0e-5f));
    }
}

} // namespace Grain::DSP::Tests
