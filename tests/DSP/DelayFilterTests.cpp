
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/DelayFilter.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <span>

namespace Grain::DSP::DelayFilterTests {

constexpr float kSampleRate = 1000.0f;


TEST_CASE("DelayFilter configures successfully", "[DSP][DelayFilter]")
{
    DelayFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.003f) == Result::Success);

    REQUIRE(filter.delaySamples() == 3);
    REQUIRE(filter.delayTime() == Catch::Approx(0.003f));
}


TEST_CASE("DelayFilter produces the expected delayed signal", "[DSP][DelayFilter]")
{
    DelayFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.003f) == Result::Success);

    constexpr std::array<float, 10> input {
        1.0f, 0.5f, -0.25f, 0.75f, -1.0f,
        0.0f, 0.25f, -0.5f, 0.125f, 0.0f
    };

    constexpr std::array<float, 10> expected {
        0.0f, 0.0f, 0.0f, 1.0f, 0.5f,
        -0.25f, 0.75f, -1.0f, 0.0f, 0.25f
    };

    for (std::size_t index = 0; index < input.size(); ++index) {
        REQUIRE(
            filter.process(input[index]) ==
            Catch::Approx(expected[index]).margin(0.000001f)
        );
    }
}


TEST_CASE("DelayFilter supports a one-sample delay", "[DSP][DelayFilter]")
{
    DelayFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.001f) == Result::Success);

    REQUIRE(filter.process(1.0f) == Catch::Approx(0.0f));
    REQUIRE(filter.process(0.5f) == Catch::Approx(1.0f));
    REQUIRE(filter.process(-0.25f) == Catch::Approx(0.5f));
}


TEST_CASE("DelayFilter resets its delay line", "[DSP][DelayFilter]")
{
    DelayFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.002f) == Result::Success);

    static_cast<void>(filter.process(1.0f));
    static_cast<void>(filter.process(0.5f));

    filter.reset();

    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
}


TEST_CASE("DelayFilter updates its delay time", "[DSP][DelayFilter]")
{
    DelayFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.002f) == Result::Success);

    REQUIRE(filter.setDelayTime(0.005f) == Result::Success);

    REQUIRE(filter.delaySamples() == 5);
    REQUIRE(filter.delayTime() == Catch::Approx(0.005f));

    REQUIRE(filter.process(1.0f) == Catch::Approx(0.0f));

    for (int index = 0; index < 4; ++index) {
        REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
    }

    REQUIRE(filter.process(0.0f) == Catch::Approx(1.0f));
}


TEST_CASE("DelayFilter rounds delay time to the nearest sample", "[DSP][DelayFilter]")
{
    DelayFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.0026f) == Result::Success);

    REQUIRE(filter.delaySamples() == 3);
    REQUIRE(filter.delayTime() == Catch::Approx(0.003f));
}


TEST_CASE("DelayFilter rejects invalid configuration", "[DSP][DelayFilter]")
{
    DelayFilter filter;

    REQUIRE(filter.configure(0.0f, 0.002f) == Result::InvalidArgument);
    REQUIRE(filter.configure(kSampleRate, 0.0f) == Result::InvalidArgument);
    REQUIRE(filter.configure(kSampleRate, -0.002f) == Result::InvalidArgument);
    REQUIRE(filter.configure(kSampleRate, NAN) == Result::InvalidArgument);
    REQUIRE(filter.configure(kSampleRate, INFINITY) == Result::InvalidArgument);

    REQUIRE(filter.configure(kSampleRate, 0.002f) == Result::Success);

    REQUIRE(filter.setDelayTime(0.0f) == Result::InvalidArgument);
    REQUIRE(filter.setDelayTime(-0.001f) == Result::InvalidArgument);
    REQUIRE(filter.setDelayTime(NAN) == Result::InvalidArgument);

    REQUIRE(filter.delaySamples() == 2);
}


TEST_CASE("DelayFilter preserves configuration after invalid updates", "[DSP][DelayFilter]")
{
    DelayFilter filter;

    REQUIRE(filter.configure(kSampleRate, 0.004f) == Result::Success);

    REQUIRE(filter.setDelayTime(0.0f) == Result::InvalidArgument);
    REQUIRE(filter.setDelayTime(INFINITY) == Result::InvalidArgument);

    REQUIRE(filter.delaySamples() == 4);
    REQUIRE(filter.delayTime() == Catch::Approx(0.004f));
}


TEST_CASE("DelayFilter supports block processing", "[DSP][DelayFilter]")
{
    DelayFilter scalar_filter;
    DelayFilter block_filter;

    REQUIRE(scalar_filter.configure(kSampleRate, 0.003f) == Result::Success);
    REQUIRE(block_filter.configure(kSampleRate, 0.003f) == Result::Success);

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

    DelayFilter in_place_filter;
    REQUIRE(in_place_filter.configure(kSampleRate, 0.003f) == Result::Success);

    auto in_place = input;

    REQUIRE(in_place_filter.process(in_place, in_place) == Result::Success);

    for (std::size_t index = 0; index < input.size(); ++index) {
        REQUIRE(in_place[index] == Catch::Approx(expected[index]).margin(0.000001f));
    }

    REQUIRE(
        block_filter.process(
            std::span<const float>(input.data(), 4),
            std::span<float>(actual.data(), 3)
        ) == Result::InvalidArgument
    );
}

} // namespace Grain::DSP::DelayFilterTests
