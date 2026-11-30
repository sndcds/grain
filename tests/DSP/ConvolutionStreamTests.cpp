
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/Convolution.hpp>
#include <grain/DSP/ConvolutionStream.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <random>
#include <vector>

namespace Grain::DSP::Tests {

namespace {

auto runStreamingConvolution(
    const std::vector<float>& input,
    const std::vector<float>& impulse_response,
    std::size_t partition_size
) -> std::vector<float> {

    ConvolutionStreamConfiguration configuration;
    configuration.partition_size = partition_size;
    configuration.backend = FFTBackendType::Portable;

    std::unique_ptr<ConvolutionStream> stream;

    REQUIRE(
        ConvolutionStream::create(configuration, stream) == Result::Success
    );

    REQUIRE(stream != nullptr);

    REQUIRE(
        stream->setImpulseResponse(impulse_response) == Result::Success
    );

    constexpr std::array<std::size_t, 4> input_block_sizes = {
        1, 13, 4, 29
    };

    std::array<float, 7> output_buffer {};
    std::vector<float> result;

    std::size_t input_offset = 0;
    std::size_t block_index = 0;

    // Feed the input in blocks of varying sizes.
    while (input_offset < input.size()) {
        const std::size_t block_size = std::min(
            input_block_sizes[block_index % input_block_sizes.size()],
            input.size() - input_offset
        );

        const std::size_t block_end = input_offset + block_size;

        while (input_offset < block_end) {
            std::size_t input_consumed = 0;
            std::size_t output_produced = 0;

            const Result process_result = stream->process(
                std::span<const float>(
                    input.data() + input_offset,
                    block_end - input_offset
                ),
                output_buffer,
                input_consumed,
                output_produced
            );

            REQUIRE(process_result == Result::Success);

            input_offset += input_consumed;

            result.insert(
                result.end(),
                output_buffer.begin(),
                output_buffer.begin() +
                    static_cast<std::ptrdiff_t>(output_produced)
            );

            REQUIRE((input_consumed > 0 || output_produced > 0));
        }

        ++block_index;
    }

    // Drain output that may still be pending after the final input block.
    while (true) {
        std::size_t input_consumed = 0;
        std::size_t output_produced = 0;

        REQUIRE(
            stream->process(
                {},
                output_buffer,
                input_consumed,
                output_produced
            ) == Result::Success
        );

        REQUIRE(input_consumed == 0);

        result.insert(
            result.end(),
            output_buffer.begin(),
            output_buffer.begin() +
                static_cast<std::ptrdiff_t>(output_produced)
        );

        if (output_produced == 0) {
            break;
        }
    }

    // Flush the remaining convolution tail.
    bool finished = false;

    while (!finished) {
        std::size_t output_produced = 0;

        REQUIRE(
            stream->finish(
                output_buffer,
                output_produced,
                finished
            ) == Result::Success
        );

        result.insert(
            result.end(),
            output_buffer.begin(),
            output_buffer.begin() +
                static_cast<std::ptrdiff_t>(output_produced)
        );
    }

    return result;
}


auto verifyStreamingConvolution(
    const std::vector<float>& input,
    const std::vector<float>& impulse_response,
    std::size_t partition_size
) -> void {

    ConvolutionConfiguration configuration;
    configuration.partition_size = partition_size;
    configuration.backend = FFTBackendType::Portable;

    std::vector<float> expected;

    REQUIRE(
        Convolution::process(
            input,
            impulse_response,
            expected,
            configuration
        ) == Result::Success
    );

    const std::vector<float> actual = runStreamingConvolution(
        input,
        impulse_response,
        partition_size
    );

    REQUIRE(actual.size() == expected.size());

    for (std::size_t i = 0; i < expected.size(); ++i) {
        INFO("Sample index: " << i);

        REQUIRE(
            actual[i] == Catch::Approx(expected[i]).margin(1.0e-4f)
        );
    }
}

} // namespace


TEST_CASE("ConvolutionStream basic functionality", "[DSP][ConvolutionStream]")
{
    SECTION("convolves short signals")
    {
        const std::vector<float> input = {
            1.0f, 2.0f, 3.0f, 4.0f
        };

        const std::vector<float> impulse_response = {
            1.0f, 0.5f, 0.25f
        };

        verifyStreamingConvolution(input, impulse_response, 2);
    }

    SECTION("supports a single-sample impulse response")
    {
        const std::vector<float> input = {
            0.25f, -0.5f, 0.75f, 1.0f, -0.25f
        };

        const std::vector<float> impulse_response = {
            2.0f
        };

        verifyStreamingConvolution(input, impulse_response, 4);
    }

    SECTION("supports an impulse response longer than the input")
    {
        const std::vector<float> input = {
            1.0f, 0.0f, -0.5f
        };

        const std::vector<float> impulse_response = {
            0.5f, 0.25f, 0.125f, 0.0625f,
            0.03125f, 0.015625f, 0.0078125f
        };

        verifyStreamingConvolution(input, impulse_response, 2);
    }
}


TEST_CASE("ConvolutionStream supports varying partition sizes",
          "[DSP][ConvolutionStream]")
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

    constexpr std::array<std::size_t, 4> partition_sizes = {
        1, 2, 7, 128
    };

    for (const std::size_t partition_size : partition_sizes) {
        DYNAMIC_SECTION("Partition size: " << partition_size) {
            verifyStreamingConvolution(
                input,
                impulse_response,
                partition_size
            );
        }
    }
}


TEST_CASE("ConvolutionStream preserves delayed impulse alignment",
          "[DSP][ConvolutionStream]")
{
    const std::vector<float> input = {
        1.0f, 0.0f, 0.0f, 0.0f
    };

    const std::vector<float> impulse_response = {
        0.0f, 0.0f, 0.5f, 0.0f, 0.25f
    };

    verifyStreamingConvolution(input, impulse_response, 2);
}


TEST_CASE("ConvolutionStream handles an empty input",
          "[DSP][ConvolutionStream]")
{
    const std::vector<float> impulse_response = {
        1.0f, 0.5f, 0.25f
    };

    ConvolutionStreamConfiguration configuration;
    configuration.partition_size = 4;
    configuration.backend = FFTBackendType::Portable;

    std::unique_ptr<ConvolutionStream> stream;

    REQUIRE(
        ConvolutionStream::create(configuration, stream) == Result::Success
    );

    REQUIRE(
        stream->setImpulseResponse(impulse_response) == Result::Success
    );

    std::array<float, 8> output {};
    std::size_t output_produced = 0;
    bool finished = false;

    REQUIRE(
        stream->finish(output, output_produced, finished) == Result::Success
    );

    REQUIRE(output_produced == 0);
    REQUIRE(finished);
}


TEST_CASE("ConvolutionStream reset clears processing history", "[DSP][ConvolutionStream]") {
    const std::vector<float> input = {
        1.0F, 0.5F, -0.25F, 0.75F, 0.2F, -0.4F, 0.8F, 0.1F
    };
    const std::vector<float> impulse_response = {
        0.5F, 0.25F, -0.1F
    };

    ConvolutionStreamConfiguration configuration;
    configuration.partition_size = 2;
    configuration.backend = FFTBackendType::Portable;

    std::unique_ptr<ConvolutionStream> stream;
    REQUIRE(ConvolutionStream::create(configuration, stream) == Result::Success);
    REQUIRE(stream != nullptr);
    REQUIRE(stream->setImpulseResponse(impulse_response) == Result::Success);

    const auto processInput = [&]() {
        std::vector<float> result;
        std::vector<float> output_buffer(64);

        std::size_t input_consumed = 0;
        std::size_t output_produced = 0;

        REQUIRE(stream->process(
            input,
            output_buffer,
            input_consumed,
            output_produced
        ) == Result::Success);

        REQUIRE(input_consumed == input.size());

        result.insert(
            result.end(),
            output_buffer.begin(),
            output_buffer.begin() + static_cast<std::ptrdiff_t>(output_produced)
        );

        bool finished = false;
        while (!finished) {
            REQUIRE(stream->finish(output_buffer, output_produced, finished) == Result::Success);

            result.insert(
                result.end(),
                output_buffer.begin(),
                output_buffer.begin() + static_cast<std::ptrdiff_t>(output_produced)
            );
        }

        return result;
    };

    std::vector<float> expected;
    REQUIRE(Convolution::process(input, impulse_response, expected) == Result::Success);

    const std::vector<float> first_result = processInput();

    REQUIRE(first_result.size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        REQUIRE(first_result[i] == Catch::Approx(expected[i]).margin(1.0e-4F));
    }

    stream->reset();

    const std::vector<float> second_result = processInput();

    REQUIRE(second_result.size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        REQUIRE(second_result[i] == Catch::Approx(expected[i]).margin(1.0e-4F));
    }
}


TEST_CASE("ConvolutionStream handles output buffers smaller than a partition",
          "[DSP][ConvolutionStream]")
{
    const std::vector<float> input = {
        0.1f, 0.2f, -0.3f, 0.4f, 0.5f,
        -0.6f, 0.7f, 0.8f, -0.9f, 1.0f,
        0.3f, -0.2f, 0.1f, 0.4f, -0.5f,
        0.6f, 0.7f, -0.8f, 0.9f
    };

    const std::vector<float> impulse_response = {
        0.5f, 0.25f, -0.125f, 0.0625f,
        0.03125f, -0.015625f, 0.01f, 0.02f,
        -0.03f, 0.04f, 0.05f
    };

    ConvolutionStreamConfiguration configuration;
    configuration.partition_size = 8;
    configuration.backend = FFTBackendType::Portable;

    std::unique_ptr<ConvolutionStream> stream;

    REQUIRE(ConvolutionStream::create(configuration, stream) == Result::Success);
    REQUIRE(stream->setImpulseResponse(impulse_response) == Result::Success);

    // Deliberately smaller than the partition size.
    std::array<float, 3> output_buffer {};
    std::vector<float> actual;

    std::size_t input_offset = 0;

    while (input_offset < input.size()) {
        std::size_t input_consumed = 0;
        std::size_t output_produced = 0;

        REQUIRE(stream->process(
            std::span<const float>(
                input.data() + input_offset,
                input.size() - input_offset
            ),
            output_buffer,
            input_consumed,
            output_produced
        ) == Result::Success);

        input_offset += input_consumed;

        actual.insert(
            actual.end(),
            output_buffer.begin(),
            output_buffer.begin() + static_cast<std::ptrdiff_t>(output_produced)
        );

        REQUIRE((input_consumed > 0 || output_produced > 0));
    }

    // Drain output pending after all input has been consumed.
    while (true) {
        std::size_t input_consumed = 0;
        std::size_t output_produced = 0;

        REQUIRE(stream->process(
            {},
            output_buffer,
            input_consumed,
            output_produced
        ) == Result::Success);

        REQUIRE(input_consumed == 0);

        actual.insert(
            actual.end(),
            output_buffer.begin(),
            output_buffer.begin() + static_cast<std::ptrdiff_t>(output_produced)
        );

        if (output_produced == 0) {
            break;
        }
    }

    bool finished = false;

    while (!finished) {
        std::size_t output_produced = 0;

        REQUIRE(stream->finish(
            output_buffer,
            output_produced,
            finished
        ) == Result::Success);

        actual.insert(
            actual.end(),
            output_buffer.begin(),
            output_buffer.begin() + static_cast<std::ptrdiff_t>(output_produced)
        );
    }

    std::vector<float> expected;

    REQUIRE(Convolution::process(
        input,
        impulse_response,
        expected,
        ConvolutionConfiguration{8, FFTBackendType::Portable}
    ) == Result::Success);

    REQUIRE(actual.size() == expected.size());

    for (std::size_t i = 0; i < expected.size(); ++i) {
        INFO("Sample index: " << i);
        REQUIRE(actual[i] == Catch::Approx(expected[i]).margin(1.0e-4f));
    }
}


TEST_CASE("ConvolutionStream handles repeated finish calls",
          "[DSP][ConvolutionStream]")
{
    const std::vector<float> input = {1.0f, 0.5f, -0.25f};
    const std::vector<float> impulse_response = {1.0f, 0.5f, 0.25f};

    ConvolutionStreamConfiguration configuration;
    configuration.partition_size = 2;
    configuration.backend = FFTBackendType::Portable;

    std::unique_ptr<ConvolutionStream> stream;

    REQUIRE(ConvolutionStream::create(configuration, stream) == Result::Success);
    REQUIRE(stream->setImpulseResponse(impulse_response) == Result::Success);

    std::array<float, 2> output_buffer {};
    std::vector<float> actual;

    // Feed all input, allowing process() to consume it in multiple calls.
    std::size_t input_offset = 0;

    while (input_offset < input.size()) {
        std::size_t input_consumed = 0;
        std::size_t output_produced = 0;

        REQUIRE(stream->process(
            std::span<const float>(
                input.data() + input_offset,
                input.size() - input_offset
            ),
            output_buffer,
            input_consumed,
            output_produced
        ) == Result::Success);

        input_offset += input_consumed;

        actual.insert(
            actual.end(),
            output_buffer.begin(),
            output_buffer.begin() + static_cast<std::ptrdiff_t>(output_produced)
        );

        REQUIRE((input_consumed > 0 || output_produced > 0));
    }

    REQUIRE(input_offset == input.size());

    // Once finish() begins, process() must reject further input.
    bool finished = false;
    std::size_t output_produced = 0;

    REQUIRE(stream->finish(
        output_buffer, output_produced, finished
    ) == Result::Success);

    actual.insert(
        actual.end(),
        output_buffer.begin(),
        output_buffer.begin() + static_cast<std::ptrdiff_t>(output_produced)
    );

    std::size_t input_consumed = 0;

    REQUIRE(stream->process(
        input, output_buffer, input_consumed, output_produced
    ) == Result::InvalidArgument);

    // Continue finishing until all convolution tail samples are delivered.
    while (!finished) {
        REQUIRE(stream->finish(
            output_buffer, output_produced, finished
        ) == Result::Success);

        actual.insert(
            actual.end(),
            output_buffer.begin(),
            output_buffer.begin() + static_cast<std::ptrdiff_t>(output_produced)
        );
    }

    // Calling finish() again after completion must be harmless.
    REQUIRE(stream->finish(
        output_buffer, output_produced, finished
    ) == Result::Success);

    REQUIRE(finished);
    REQUIRE(output_produced == 0);

    // Compare against the offline convolution reference.
    std::vector<float> expected;

    REQUIRE(Convolution::process(
        input,
        impulse_response,
        expected,
        ConvolutionConfiguration{2, FFTBackendType::Portable}
    ) == Result::Success);

    REQUIRE(actual.size() == expected.size());

    for (std::size_t i = 0; i < expected.size(); ++i) {
        INFO("Sample index: " << i);
        REQUIRE(actual[i] == Catch::Approx(expected[i]).margin(1.0e-4f));
    }
}


TEST_CASE("ConvolutionStream resets state when replacing impulse response",
          "[DSP][ConvolutionStream]")
{
    const std::vector<float> input = {
        1.0f, 0.5f, -0.25f, 0.75f,
        -0.5f, 0.25f, 0.125f, -0.75f
    };

    const std::vector<float> first_impulse_response = {
        1.0f, 0.5f, 0.25f, -0.125f
    };

    const std::vector<float> second_impulse_response = {
        0.25f, -0.5f, 0.75f
    };

    ConvolutionStreamConfiguration configuration;
    configuration.partition_size = 4;
    configuration.backend = FFTBackendType::Portable;

    std::unique_ptr<ConvolutionStream> stream;

    REQUIRE(ConvolutionStream::create(configuration, stream) == Result::Success);

    std::array<float, 5> output_buffer {};

    const auto processSignal = [&](std::span<const float> impulse_response) {
        REQUIRE(stream->setImpulseResponse(impulse_response) == Result::Success);

        std::vector<float> actual;
        std::size_t input_offset = 0;

        while (input_offset < input.size()) {
            std::size_t input_consumed = 0;
            std::size_t output_produced = 0;

            REQUIRE(stream->process(
                std::span<const float>(
                    input.data() + input_offset,
                    input.size() - input_offset
                ),
                output_buffer,
                input_consumed,
                output_produced
            ) == Result::Success);

            input_offset += input_consumed;

            actual.insert(
                actual.end(),
                output_buffer.begin(),
                output_buffer.begin() + static_cast<std::ptrdiff_t>(output_produced)
            );

            REQUIRE((input_consumed > 0 || output_produced > 0));
        }

        bool finished = false;

        while (!finished) {
            std::size_t output_produced = 0;

            REQUIRE(stream->finish(
                output_buffer,
                output_produced,
                finished
            ) == Result::Success);

            actual.insert(
                actual.end(),
                output_buffer.begin(),
                output_buffer.begin() + static_cast<std::ptrdiff_t>(output_produced)
            );
        }

        return actual;
    };

    // First convolution.
    const std::vector<float> first_actual = processSignal(first_impulse_response);

    // Replacing the impulse response must reset all previous stream state.
    const std::vector<float> second_actual = processSignal(second_impulse_response);

    // Verify both results against independent offline references.
    std::vector<float> first_expected;
    std::vector<float> second_expected;

    REQUIRE(Convolution::process(
        input,
        first_impulse_response,
        first_expected,
        ConvolutionConfiguration{4, FFTBackendType::Portable}
    ) == Result::Success);

    REQUIRE(Convolution::process(
        input,
        second_impulse_response,
        second_expected,
        ConvolutionConfiguration{4, FFTBackendType::Portable}
    ) == Result::Success);

    REQUIRE(first_actual.size() == first_expected.size());
    REQUIRE(second_actual.size() == second_expected.size());

    for (std::size_t i = 0; i < first_expected.size(); ++i) {
        INFO("First convolution sample index: " << i);
        REQUIRE(first_actual[i] == Catch::Approx(first_expected[i]).margin(1.0e-4f));
    }

    for (std::size_t i = 0; i < second_expected.size(); ++i) {
        INFO("Second convolution sample index: " << i);
        REQUIRE(second_actual[i] == Catch::Approx(second_expected[i]).margin(1.0e-4f));
    }
}


} // namespace Grain::DSP::Tests
