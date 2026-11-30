
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/Signal/SignalFilter.hpp>
#include <grain/DSP/FormantFilter.hpp>

#include <array>
#include <cstdint>

namespace Grain::SignalFilterTests {

class GainFilter final : public DSP::Filter {
public:
    [[nodiscard]]
    auto process(float input) noexcept -> float override
    {
        return input * 2.0f;
    }

    void reset() noexcept override
    {
    }
};


TEST_CASE("SignalFilter processes a selected channel range", "[Signal][SignalFilter]")
{
    Signal input;
    REQUIRE(input.configure(2, 48000, 8, SignalSampleType::Float32) == 0);

    constexpr std::array<float, 8> channel0 {
        10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f
    };

    constexpr std::array<float, 8> channel1 {
        0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.8f
    };

    REQUIRE(input.writeChannel(0, 0, channel0) == Result::Success);
    REQUIRE(input.writeChannel(1, 0, channel1) == Result::Success);

    GainFilter filter;
    Signal output;

    const Result result = SignalFilter::apply(
        input,
        1,
        2,
        4,
        filter,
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

    REQUIRE(output_samples[0] == Catch::Approx(0.6f).margin(0.0001f));
    REQUIRE(output_samples[1] == Catch::Approx(0.8f).margin(0.0001f));
    REQUIRE(output_samples[2] == Catch::Approx(1.0f).margin(0.0001f));
    REQUIRE(output_samples[3] == Catch::Approx(1.2f).margin(0.0001f));

    std::array<float, 8> original_samples {};
    REQUIRE(input.readChannel(1, 0, original_samples) == Result::Success);
    REQUIRE(original_samples == channel1);
}


TEST_CASE("SignalFilter rejects invalid channel and range", "[Signal][SignalFilter]")
{
    Signal input;
    REQUIRE(input.configure(1, 48000, 8, SignalSampleType::Float32) == 0);

    GainFilter filter;
    Signal output;

    REQUIRE(
        SignalFilter::apply(input, 1, 0, 4, filter, output) ==
        Result::InvalidArgument
    );

    REQUIRE(
        SignalFilter::apply(input, 0, -1, 4, filter, output) ==
        Result::InvalidArgument
    );

    REQUIRE(
        SignalFilter::apply(input, 0, 6, 4, filter, output) ==
        Result::InvalidArgument
    );

    REQUIRE(
        SignalFilter::apply(input, 0, 0, 0, filter, output) ==
        Result::InvalidArgument
    );
}


TEST_CASE("SignalFilter preserves existing output on failure", "[Signal][SignalFilter]")
{
    Signal input;
    REQUIRE(input.configure(1, 48000, 8, SignalSampleType::Float32) == 0);

    Signal output;
    REQUIRE(output.configure(1, 44100, 2, SignalSampleType::Float32) == 0);

    constexpr std::array<float, 2> original_output { 0.25f, 0.75f };
    REQUIRE(output.writeChannel(0, 0, original_output) == Result::Success);

    GainFilter filter;

    const Result result = SignalFilter::apply(
        input,
        4,
        0,
        4,
        filter,
        output
    );

    REQUIRE(result == Result::InvalidArgument);
    REQUIRE(output.sampleRate() == 44100);
    REQUIRE(output.sampleCount() == 2);

    std::array<float, 2> actual_output {};
    REQUIRE(output.readChannel(0, 0, actual_output) == Result::Success);
    REQUIRE(actual_output == original_output);
}


TEST_CASE("SignalFilter processes a Signal through FormantFilter", "[Signal][SignalFilter][FormantFilter]")
{
    Signal input;
    REQUIRE(input.configure(2, 48000, 256, SignalSampleType::Float32) == 0);

    std::array<float, 256> channel0 {};
    std::array<float, 256> channel1 {};

    for (std::size_t index = 0; index < channel0.size(); ++index) {
        channel0[index] = 0.8f;
        channel1[index] = std::sin(static_cast<float>(index) * 0.1f);
    }

    REQUIRE(input.writeChannel(0, 0, channel0) == Result::Success);
    REQUIRE(input.writeChannel(1, 0, channel1) == Result::Success);

    const std::array<DSP::Formant, 2> formants = {{
        {500.0f, 200.0f, 0.0f},
        {1500.0f, 250.0f, -3.0f}
    }};

    DSP::FormantFilter filter;
    REQUIRE(filter.configure(48000.0f, formants) == Result::Success);

    Signal output;

    REQUIRE(
        SignalFilter::apply(input, 1, 32, 128, filter, output) ==
        Result::Success
    );

    REQUIRE(output.isConfigured());
    REQUIRE(output.channelCount() == 1);
    REQUIRE(output.sampleCount() == 128);
    REQUIRE(output.sampleRate() == 48000);
    REQUIRE(output.sampleType() == SignalSampleType::Float32);

    std::array<float, 128> actual_output {};
    REQUIRE(output.readChannel(0, 0, actual_output) == Result::Success);

    DSP::FormantFilter reference_filter;
    REQUIRE(reference_filter.configure(48000.0f, formants) == Result::Success);

    for (std::size_t index = 0; index < actual_output.size(); ++index) {
        const float expected = reference_filter.process(channel1[index + 32]);

        REQUIRE(std::isfinite(actual_output[index]));
        REQUIRE(actual_output[index] == expected);
    }

    // The original input must remain unchanged.
    std::array<float, 256> unchanged_channel {};
    REQUIRE(input.readChannel(1, 0, unchanged_channel) == Result::Success);
    REQUIRE(unchanged_channel == channel1);
}

} // namespace Grain::SignalFilterTests
