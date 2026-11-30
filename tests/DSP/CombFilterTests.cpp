
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/CombFilter.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>

namespace Grain::DSP::CombFilterTests {

constexpr float kSampleRate = 1000.0f;


TEST_CASE("CombFilter configures successfully", "[DSP][CombFilter]")
{
    CombFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.003f, 0.5f) == Result::Success);

    REQUIRE(filter.delaySamples() == 3);
    REQUIRE(filter.delayTime() == Catch::Approx(0.003f));
    REQUIRE(filter.feedback() == Catch::Approx(0.5f));
}


TEST_CASE("CombFilter produces the expected feedback response", "[DSP][CombFilter]")
{
    CombFilter filter;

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
        0.25f, 0.0f, 0.0f,
        0.125f
    };

    for (std::size_t index = 0; index < input.size(); ++index) {
        REQUIRE(
            filter.process(input[index]) ==
            Catch::Approx(expected[index]).margin(0.000001f)
        );
    }
}


TEST_CASE("CombFilter supports negative feedback", "[DSP][CombFilter]")
{
    CombFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.002f, -0.5f) == Result::Success);

    REQUIRE(filter.process(1.0f) == Catch::Approx(1.0f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(-0.5f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.25f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(-0.125f));
}


TEST_CASE("CombFilter resets its delay line", "[DSP][CombFilter]")
{
    CombFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.002f, 0.75f) == Result::Success);

    static_cast<void>(filter.process(1.0f));
    static_cast<void>(filter.process(0.0f));

    filter.reset();

    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
}


TEST_CASE("CombFilter updates its parameters", "[DSP][CombFilter]")
{
    CombFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.002f, 0.25f) == Result::Success);

    REQUIRE(filter.setFeedback(0.75f) == Result::Success);
    REQUIRE(filter.feedback() == Catch::Approx(0.75f));

    REQUIRE(filter.setDelayTime(0.005f) == Result::Success);
    REQUIRE(filter.delaySamples() == 5);
    REQUIRE(filter.delayTime() == Catch::Approx(0.005f));
}


TEST_CASE("CombFilter rounds delay time to the nearest sample", "[DSP][CombFilter]")
{
    CombFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.0026f, 0.5f) == Result::Success);

    REQUIRE(filter.delaySamples() == 3);
    REQUIRE(filter.delayTime() == Catch::Approx(0.003f));
}


TEST_CASE("CombFilter rejects invalid configuration", "[DSP][CombFilter]")
{
    CombFilter filter;

    REQUIRE(filter.configure(0.0f, 0.002f, 0.5f) == Result::InvalidArgument);
    REQUIRE(filter.configure(kSampleRate, 0.0f, 0.5f) == Result::InvalidArgument);
    REQUIRE(filter.configure(kSampleRate, -0.002f, 0.5f) == Result::InvalidArgument);
    REQUIRE(filter.configure(kSampleRate, 0.002f, 1.0f) == Result::InvalidArgument);
    REQUIRE(filter.configure(kSampleRate, 0.002f, -1.0f) == Result::InvalidArgument);
    REQUIRE(filter.configure(kSampleRate, 0.002f, NAN) == Result::InvalidArgument);
    REQUIRE(filter.configure(kSampleRate, INFINITY, 0.5f) == Result::InvalidArgument);

    REQUIRE(filter.configure(kSampleRate, 0.002f, 0.5f) == Result::Success);

    REQUIRE(filter.setDelayTime(0.0f) == Result::InvalidArgument);
    REQUIRE(filter.setDelayTime(-0.001f) == Result::InvalidArgument);
    REQUIRE(filter.setDelayTime(NAN) == Result::InvalidArgument);

    REQUIRE(filter.setFeedback(1.0f) == Result::InvalidArgument);
    REQUIRE(filter.setFeedback(-1.0f) == Result::InvalidArgument);
    REQUIRE(filter.setFeedback(NAN) == Result::InvalidArgument);

    REQUIRE(filter.delaySamples() == 2);
    REQUIRE(filter.feedback() == Catch::Approx(0.5f));
}


TEST_CASE("CombFilter preserves configuration after invalid updates", "[DSP][CombFilter]")
{
    CombFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.004f, 0.5f) == Result::Success);

    REQUIRE(filter.setDelayTime(0.0f) == Result::InvalidArgument);
    REQUIRE(filter.setFeedback(1.0f) == Result::InvalidArgument);

    REQUIRE(filter.delaySamples() == 4);
    REQUIRE(filter.feedback() == Catch::Approx(0.5f));
}


TEST_CASE("CombFilter supports block processing", "[DSP][CombFilter]")
{
    CombFilter scalar_filter;
    CombFilter block_filter;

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

    CombFilter in_place_filter;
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

} // namespace Grain::DSP::CombFilterTests
