
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/FeedforwardCombFilter.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <span>

namespace Grain::DSP::FeedforwardCombFilterTests {

constexpr float kSampleRate = 1000.0f;


TEST_CASE("FeedforwardCombFilter configures successfully", "[DSP][FeedforwardCombFilter]")
{
    FeedforwardCombFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.003f, 0.5f) == Result::Success);

    REQUIRE(filter.delaySamples() == 3);
    REQUIRE(filter.delayTime() == Catch::Approx(0.003f));
    REQUIRE(filter.gain() == Catch::Approx(0.5f));
}


TEST_CASE("FeedforwardCombFilter produces the expected impulse response", "[DSP][FeedforwardCombFilter]")
{
    FeedforwardCombFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.003f, 0.5f) == Result::Success);

    constexpr std::array<float, 10> input {
        1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f,
        0.0f
    };

    constexpr std::array<float, 10> expected {
        1.0f, 0.0f, 0.0f,
        0.5f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f,
        0.0f
    };

    for (std::size_t index = 0; index < input.size(); ++index) {
        REQUIRE(
            filter.process(input[index]) ==
            Catch::Approx(expected[index]).margin(0.000001f)
        );
    }
}


TEST_CASE("FeedforwardCombFilter supports negative gain", "[DSP][FeedforwardCombFilter]")
{
    FeedforwardCombFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.002f, -0.5f) == Result::Success);

    REQUIRE(filter.process(1.0f) == Catch::Approx(1.0f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(-0.5f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
}


TEST_CASE("FeedforwardCombFilter supports gain values outside the feedback range", "[DSP][FeedforwardCombFilter]")
{
    FeedforwardCombFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.002f, 1.5f) == Result::Success);

    REQUIRE(filter.gain() == Catch::Approx(1.5f));

    REQUIRE(filter.process(1.0f) == Catch::Approx(1.0f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(1.5f));
}


TEST_CASE("FeedforwardCombFilter resets its delay line", "[DSP][FeedforwardCombFilter]")
{
    FeedforwardCombFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.002f, 0.75f) == Result::Success);

    static_cast<void>(filter.process(1.0f));
    static_cast<void>(filter.process(0.0f));

    filter.reset();

    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
}


TEST_CASE("FeedforwardCombFilter updates its parameters", "[DSP][FeedforwardCombFilter]")
{
    FeedforwardCombFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.002f, 0.25f) == Result::Success);

    REQUIRE(filter.setGain(1.5f) == Result::Success);
    REQUIRE(filter.gain() == Catch::Approx(1.5f));

    REQUIRE(filter.setDelayTime(0.005f) == Result::Success);
    REQUIRE(filter.delaySamples() == 5);
    REQUIRE(filter.delayTime() == Catch::Approx(0.005f));
}


TEST_CASE("FeedforwardCombFilter rounds delay time to the nearest sample", "[DSP][FeedforwardCombFilter]")
{
    FeedforwardCombFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.0026f, 0.5f) == Result::Success);

    REQUIRE(filter.delaySamples() == 3);
    REQUIRE(filter.delayTime() == Catch::Approx(0.003f));
}


TEST_CASE("FeedforwardCombFilter rejects invalid configuration", "[DSP][FeedforwardCombFilter]")
{
    FeedforwardCombFilter filter;

    REQUIRE(filter.configure(0.0f, 0.002f, 0.5f) == Result::InvalidArgument);
    REQUIRE(filter.configure(kSampleRate, 0.0f, 0.5f) == Result::InvalidArgument);
    REQUIRE(filter.configure(kSampleRate, -0.002f, 0.5f) == Result::InvalidArgument);
    REQUIRE(filter.configure(kSampleRate, 0.002f, NAN) == Result::InvalidArgument);
    REQUIRE(filter.configure(kSampleRate, 0.002f, INFINITY) == Result::InvalidArgument);

    REQUIRE(filter.configure(kSampleRate, 0.002f, 0.5f) == Result::Success);

    REQUIRE(filter.setDelayTime(0.0f) == Result::InvalidArgument);
    REQUIRE(filter.setDelayTime(-0.001f) == Result::InvalidArgument);
    REQUIRE(filter.setDelayTime(NAN) == Result::InvalidArgument);

    REQUIRE(filter.setGain(NAN) == Result::InvalidArgument);
    REQUIRE(filter.setGain(INFINITY) == Result::InvalidArgument);

    REQUIRE(filter.delaySamples() == 2);
    REQUIRE(filter.gain() == Catch::Approx(0.5f));
}


TEST_CASE("FeedforwardCombFilter preserves configuration after invalid updates", "[DSP][FeedforwardCombFilter]")
{
    FeedforwardCombFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.004f, 0.5f) == Result::Success);

    REQUIRE(filter.setDelayTime(0.0f) == Result::InvalidArgument);
    REQUIRE(filter.setGain(INFINITY) == Result::InvalidArgument);

    REQUIRE(filter.delaySamples() == 4);
    REQUIRE(filter.gain() == Catch::Approx(0.5f));
}


TEST_CASE("FeedforwardCombFilter supports block processing", "[DSP][FeedforwardCombFilter]")
{
    FeedforwardCombFilter scalar_filter;
    FeedforwardCombFilter block_filter;

    REQUIRE(scalar_filter.configure(kSampleRate, 0.003f, 0.6f) == Result::Success);
    REQUIRE(block_filter.configure(kSampleRate, 0.003f, 0.6f) == Result::Success);

    constexpr std::array<float, 8> input {
        1.0f, 0.5f, -0.25f, 0.75f,
        -1.0f, 0.0f, 0.25f, -0.5f
    };

    std::array<float, 8> expected {};
    std::array<float, 8> actual {};

    for (std::size_t index = 0; index < input.size(); ++index) {
        expected[index] = scalar_filter.process(input[index]);
    }

    REQUIRE(block_filter.process(input, actual) == Result::Success);

    for (std::size_t index = 0; index < input.size(); ++index) {
        REQUIRE(actual[index] == Catch::Approx(expected[index]).margin(0.000001f));
    }

    FeedforwardCombFilter in_place_filter;
    REQUIRE(in_place_filter.configure(kSampleRate, 0.003f, 0.6f) == Result::Success);

    auto inPlace = input;

    REQUIRE(in_place_filter.process(inPlace, inPlace) == Result::Success);

    for (std::size_t index = 0; index < input.size(); ++index) {
        REQUIRE(inPlace[index] == Catch::Approx(expected[index]).margin(0.000001f));
    }

    REQUIRE(
        block_filter.process(
            std::span<const float>(input.data(), 4),
            std::span<float>(actual.data(), 3)
        ) == Result::InvalidArgument
    );
}

} // namespace Grain::DSP::FeedforwardCombFilterTests
