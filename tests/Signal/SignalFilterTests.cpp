
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/Signal/SignalFilter.hpp>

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

    std::array<float, 4> outputSamples {};
    REQUIRE(output.readChannel(0, 0, outputSamples) == Result::Success);

    REQUIRE(outputSamples[0] == Catch::Approx(0.6f).margin(0.0001f));
    REQUIRE(outputSamples[1] == Catch::Approx(0.8f).margin(0.0001f));
    REQUIRE(outputSamples[2] == Catch::Approx(1.0f).margin(0.0001f));
    REQUIRE(outputSamples[3] == Catch::Approx(1.2f).margin(0.0001f));

    std::array<float, 8> originalSamples {};
    REQUIRE(input.readChannel(1, 0, originalSamples) == Result::Success);
    REQUIRE(originalSamples == channel1);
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

    constexpr std::array<float, 2> originalOutput { 0.25f, 0.75f };
    REQUIRE(output.writeChannel(0, 0, originalOutput) == Result::Success);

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

    std::array<float, 2> actualOutput {};
    REQUIRE(output.readChannel(0, 0, actualOutput) == Result::Success);
    REQUIRE(actualOutput == originalOutput);
}

} // namespace Grain::SignalFilterTests
