
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/Signal/SignalConvolution.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace Grain::SignalTests {

TEST_CASE("SignalConvolution processes selected channel ranges", "[Signal][Convolution]")
{
    Signal input;
    Signal impulseResponse;
    Signal output;

    REQUIRE(input.configure(2, 48000, 6, SignalSampleType::Float32) == SignalData::kErrNone);
    REQUIRE(impulseResponse.configure(2, 48000, 5, SignalSampleType::Float32) == SignalData::kErrNone);

    // Input channel 1: the selected range is {1, 2, 3}.
    const std::array<float, 6> inputSamples = {
        99.0f, 1.0f, 2.0f, 3.0f, 88.0f, 77.0f
    };

    // Impulse channel 0: the selected range is {1, 1}.
    const std::array<float, 5> impulseSamples = {
        9.0f, 1.0f, 1.0f, 9.0f, 9.0f
    };

    REQUIRE(input.writeChannel(1, 0, inputSamples) == Result::Success);
    REQUIRE(impulseResponse.writeChannel(0, 0, impulseSamples) == Result::Success);

    REQUIRE(
        SignalConvolution::process(
            input,
            1,
            1,
            3,
            impulseResponse,
            0,
            1,
            2,
            output
        ) == Result::Success
    );

    REQUIRE(output.isConfigured());
    REQUIRE(output.hasData());
    REQUIRE(output.isMono());
    REQUIRE(output.sampleRate() == 48000);
    REQUIRE(output.sampleType() == SignalSampleType::Float32);
    REQUIRE(output.sampleCount() == 4);

    const std::array<float, 4> expected = {
        1.0f, 3.0f, 5.0f, 3.0f
    };

    for (std::size_t i = 0; i < expected.size(); ++i) {
        REQUIRE(output.readFloat(0, static_cast<int64_t>(i)) == Catch::Approx(expected[i]));
    }
}


TEST_CASE("SignalConvolution supports output aliasing an input", "[Signal][Convolution]")
{
    Signal input;
    Signal impulseResponse;

    REQUIRE(input.configure(1, 48000, 3, SignalSampleType::Float32) == SignalData::kErrNone);
    REQUIRE(impulseResponse.configure(1, 48000, 2, SignalSampleType::Float32) == SignalData::kErrNone);

    const std::array<float, 3> inputSamples = {1.0f, 2.0f, 3.0f};
    const std::array<float, 2> impulseSamples = {1.0f, 1.0f};

    REQUIRE(input.writeChannel(0, 0, inputSamples) == Result::Success);
    REQUIRE(impulseResponse.writeChannel(0, 0, impulseSamples) == Result::Success);

    // The output replaces the input only after its samples have been read.
    REQUIRE(
        SignalConvolution::process(
            input,
            0,
            0,
            3,
            impulseResponse,
            0,
            0,
            2,
            input
        ) == Result::Success
    );

    REQUIRE(input.sampleCount() == 4);

    const std::array<float, 4> expected = {
        1.0f, 3.0f, 5.0f, 3.0f
    };

    for (std::size_t i = 0; i < expected.size(); ++i) {
        REQUIRE(input.readFloat(0, static_cast<int64_t>(i)) == Catch::Approx(expected[i]));
    }
}


TEST_CASE("SignalConvolution validates its input", "[Signal][Convolution]")
{
    Signal input;
    Signal impulseResponse;
    Signal output;

    REQUIRE(input.configure(1, 48000, 3, SignalSampleType::Float32) == SignalData::kErrNone);
    REQUIRE(impulseResponse.configure(1, 48000, 2, SignalSampleType::Float32) == SignalData::kErrNone);

    const std::array<float, 3> inputSamples = {1.0f, 2.0f, 3.0f};
    const std::array<float, 2> impulseSamples = {1.0f, 1.0f};

    REQUIRE(input.writeChannel(0, 0, inputSamples) == Result::Success);
    REQUIRE(impulseResponse.writeChannel(0, 0, impulseSamples) == Result::Success);

    SECTION("rejects an invalid input channel")
    {
        REQUIRE(
            SignalConvolution::process(
                input, 1, 0, 3,
                impulseResponse, 0, 0, 2,
                output
            ) == Result::InvalidArgument
        );
    }

    SECTION("rejects an invalid impulse response channel")
    {
        REQUIRE(
            SignalConvolution::process(
                input, 0, 0, 3,
                impulseResponse, -1, 0, 2,
                output
            ) == Result::InvalidArgument
        );
    }

    SECTION("rejects ranges outside the signals")
    {
        REQUIRE(
            SignalConvolution::process(
                input, 0, 2, 3,
                impulseResponse, 0, 0, 2,
                output
            ) == Result::InvalidArgument
        );
    }

    SECTION("rejects empty ranges")
    {
        REQUIRE(
            SignalConvolution::process(
                input, 0, 0, 0,
                impulseResponse, 0, 0, 2,
                output
            ) == Result::InvalidArgument
        );
    }

    SECTION("rejects different sample rates")
    {
        Signal differentRate;

        REQUIRE(differentRate.configure(1, 44100, 2, SignalSampleType::Float32) == SignalData::kErrNone);
        REQUIRE(differentRate.writeChannel(0, 0, impulseSamples) == Result::Success);

        REQUIRE(
            SignalConvolution::process(
                input, 0, 0, 3,
                differentRate, 0, 0, 2,
                output
            ) == Result::InvalidArgument
        );
    }
}


TEST_CASE("SignalConvolution preserves output on failure", "[Signal][Convolution]")
{
    Signal input;
    Signal impulseResponse;
    Signal output;

    REQUIRE(input.configure(1, 48000, 3, SignalSampleType::Float32) == SignalData::kErrNone);
    REQUIRE(impulseResponse.configure(1, 44100, 2, SignalSampleType::Float32) == SignalData::kErrNone);
    REQUIRE(output.configure(1, 48000, 2, SignalSampleType::Float32) == SignalData::kErrNone);

    const std::array<float, 3> inputSamples = {1.0f, 2.0f, 3.0f};
    const std::array<float, 2> impulseSamples = {1.0f, 1.0f};
    const std::array<float, 2> originalOutput = {7.0f, 8.0f};

    REQUIRE(input.writeChannel(0, 0, inputSamples) == Result::Success);
    REQUIRE(impulseResponse.writeChannel(0, 0, impulseSamples) == Result::Success);
    REQUIRE(output.writeChannel(0, 0, originalOutput) == Result::Success);

    REQUIRE(
        SignalConvolution::process(
            input, 0, 0, 3,
            impulseResponse, 0, 0, 2,
            output
        ) == Result::InvalidArgument
    );

    // The original output must remain untouched.
    REQUIRE(output.sampleCount() == 2);
    REQUIRE(output.readFloat(0, 0) == 7.0f);
    REQUIRE(output.readFloat(0, 1) == 8.0f);
}



TEST_CASE("SignalConvolution converts integer sample formats", "[Signal][Convolution]")
{
    Signal input;
    Signal impulseResponse;
    Signal output;

    REQUIRE(input.configure(1, 48000, 2, SignalSampleType::Int16) == SignalData::kErrNone);
    REQUIRE(impulseResponse.configure(1, 48000, 2, SignalSampleType::Int16) == SignalData::kErrNone);

    // Normalized input: {0.5, 0.0}.
    input.writeInt16(0, 0, 16384);
    input.writeInt16(0, 1, 0);

    // Normalized impulse response: {0.5, 0.5}.
    impulseResponse.writeInt16(0, 0, 16384);
    impulseResponse.writeInt16(0, 1, 16384);

    REQUIRE(
        SignalConvolution::process(
            input,
            0,
            0,
            2,
            impulseResponse,
            0,
            0,
            2,
            output
        ) == Result::Success
    );

    REQUIRE(output.sampleType() == SignalSampleType::Float32);
    REQUIRE(output.sampleCount() == 3);

    std::array<float, 3> actual{};
    REQUIRE(output.readChannel(0, 0, actual) == Result::Success);

    const std::array<float, 3> expected = {
        0.25f, 0.25f, 0.0f
    };

    for (std::size_t i = 0; i < expected.size(); ++i) {
        REQUIRE(actual[i] == Catch::Approx(expected[i]).margin(1.0e-6f));
    }
}


} // namespace Grain::SignalTests
