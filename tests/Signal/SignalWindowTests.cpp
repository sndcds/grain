
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/Signal/SignalWindow.hpp>

#include <array>
#include <cstdint>

namespace Grain::SignalWindowTests {

TEST_CASE("SignalWindow applies a Hanning window to a selected range", "[Signal][SignalWindow]")
{
    Signal input;
    REQUIRE(input.configure(2, 48000, 8, SignalSampleType::Float32) == 0);

    constexpr std::array<float, 8> channel0 {
        10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f
    };

    constexpr std::array<float, 8> channel1 {
        1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f
    };

    REQUIRE(input.writeChannel(0, 0, channel0) == Result::Success);
    REQUIRE(input.writeChannel(1, 0, channel1) == Result::Success);

    Signal output;

    const Result result = SignalWindow::apply(
        input,
        1,
        2,
        4,
        output
    );

    REQUIRE(result == Result::Success);

    REQUIRE(output.isConfigured());
    REQUIRE(output.channelCount() == 1);
    REQUIRE(output.sampleCount() == 4);
    REQUIRE(output.sampleRate() == 48000);
    REQUIRE(output.sampleType() == SignalSampleType::Float32);

    std::array<float, 4> output_samples {};
    REQUIRE(output.readChannel(0, 0, output_samples) == Result::Success);

    REQUIRE(output_samples[0] == Catch::Approx(0.0f).margin(0.0001f));
    REQUIRE(output_samples[1] == Catch::Approx(3.0f).margin(0.0001f));
    REQUIRE(output_samples[2] == Catch::Approx(3.75f).margin(0.0001f));
    REQUIRE(output_samples[3] == Catch::Approx(0.0f).margin(0.0001f));

    std::array<float, 8> original_samples {};
    REQUIRE(input.readChannel(1, 0, original_samples) == Result::Success);
    REQUIRE(original_samples == channel1);
}


TEST_CASE("SignalWindow rejects invalid channel and range", "[Signal][SignalWindow]")
{
    Signal input;
    REQUIRE(input.configure(1, 48000, 8, SignalSampleType::Float32) == 0);

    Signal output;

    REQUIRE(
        SignalWindow::apply(input, 1, 0, 4, output) ==
        Result::InvalidArgument
    );

    REQUIRE(
        SignalWindow::apply(input, 0, -1, 4, output) ==
        Result::InvalidArgument
    );

    REQUIRE(
        SignalWindow::apply(input, 0, 6, 4, output) ==
        Result::InvalidArgument
    );

    REQUIRE(
        SignalWindow::apply(input, 0, 0, 1, output) ==
        Result::InvalidArgument
    );
}


TEST_CASE("SignalWindow preserves existing output on failure", "[Signal][SignalWindow]")
{
    Signal input;
    REQUIRE(input.configure(1, 48000, 8, SignalSampleType::Float32) == 0);

    Signal output;
    REQUIRE(output.configure(1, 44100, 2, SignalSampleType::Float32) == 0);

    constexpr std::array<float, 2> original_output { 7.0f, 9.0f };
    REQUIRE(output.writeChannel(0, 0, original_output) == Result::Success);

    const Result result = SignalWindow::apply(
        input,
        4,
        0,
        4,
        output
    );

    REQUIRE(result == Result::InvalidArgument);
    REQUIRE(output.sampleRate() == 44100);
    REQUIRE(output.sampleCount() == 2);

    std::array<float, 2> actual_output {};
    REQUIRE(output.readChannel(0, 0, actual_output) == Result::Success);
    REQUIRE(actual_output == original_output);
}



TEST_CASE("SignalWindow supports unity gain", "[Signal][SignalWindow]")
{
    Signal input;
    REQUIRE(input.configure(1, 48000, 8, SignalSampleType::Float32) == 0);

    constexpr std::array<float, 8> input_samples {
        1.0f, 1.0f, 1.0f, 1.0f,
        1.0f, 1.0f, 1.0f, 1.0f
    };

    REQUIRE(input.writeChannel(0, 0, input_samples) == Result::Success);

    SignalWindowConfiguration configuration;
    configuration.window_type = DSPWindow::WindowType::Hanning;
    configuration.unity_gain = true;

    Signal output;

    REQUIRE(
        SignalWindow::apply(input, 0, 0, 8, output, configuration) ==
        Result::Success
    );

    std::array<float, 8> output_samples {};
    REQUIRE(output.readChannel(0, 0, output_samples) == Result::Success);

    float sum = 0.0f;

    for (const float sample : output_samples) {
        sum += sample;
    }

    REQUIRE(sum / static_cast<float>(output_samples.size()) ==
        Catch::Approx(1.0f).margin(0.0001f));
}



TEST_CASE("SignalWindow converts Int16 input to Float32 output", "[Signal][SignalWindow]")
{
    Signal input;
    REQUIRE(input.configure(1, 44100, 4, SignalSampleType::Int16) == 0);

    constexpr std::array<int16_t, 4> input_samples {
        8192, 16384, 24576, 32767
    };

    for (std::size_t index = 0; index < input_samples.size(); ++index) {
        input.writeInt16(
            0,
            static_cast<int64_t>(index),
            input_samples[index]
        );
    }

    Signal output;

    REQUIRE(
        SignalWindow::apply(input, 0, 0, 4, output) ==
        Result::Success
    );

    REQUIRE(output.sampleType() == SignalSampleType::Float32);
    REQUIRE(output.sampleRate() == 44100);

    std::array<float, 4> output_samples {};
    REQUIRE(output.readChannel(0, 0, output_samples) == Result::Success);

    REQUIRE(output_samples[0] == Catch::Approx(0.0f).margin(0.0001f));
    REQUIRE(output_samples[1] == Catch::Approx(0.375f).margin(0.0001f));
    REQUIRE(output_samples[2] == Catch::Approx(0.5625f).margin(0.0001f));
    REQUIRE(output_samples[3] == Catch::Approx(0.0f).margin(0.0001f));
}


} // namespace Grain::SignalWindowTests
