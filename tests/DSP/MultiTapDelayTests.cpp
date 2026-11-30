
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/MultiTapDelay.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <span>

namespace Grain::DSP::MultiTapDelayTests {

constexpr float kSampleRate = 1000.0f;


TEST_CASE("MultiTapDelay configures successfully", "[DSP][MultiTapDelay]")
{
    constexpr std::array<DelayTap, 3> taps {{
        {0.0f, 1.0f},
        {0.003f, 0.6f},
        {0.006f, 0.3f}
    }};

    MultiTapDelay filter;

    REQUIRE(filter.configure(kSampleRate, taps.data(), taps.size()) == Result::Success);

    REQUIRE(filter.tapCount() == 3);
    REQUIRE(filter.sampleRate() == Catch::Approx(kSampleRate));

    REQUIRE(filter.tap(0).delay_time == Catch::Approx(0.0f));
    REQUIRE(filter.tap(0).gain == Catch::Approx(1.0f));

    REQUIRE(filter.tap(1).delay_time == Catch::Approx(0.003f));
    REQUIRE(filter.tap(1).gain == Catch::Approx(0.6f));

    REQUIRE(filter.tap(2).delay_time == Catch::Approx(0.006f));
    REQUIRE(filter.tap(2).gain == Catch::Approx(0.3f));
}


TEST_CASE("MultiTapDelay sums delayed input samples", "[DSP][MultiTapDelay]")
{
    constexpr std::array<DelayTap, 3> taps {{
        {0.0f, 1.0f},
        {0.002f, 0.5f},
        {0.004f, 0.25f}
    }};

    MultiTapDelay filter;

    REQUIRE(filter.configure(kSampleRate, taps.data(), taps.size()) == Result::Success);

    constexpr std::array<float, 8> input {
        1.0f, 0.5f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f
    };

    constexpr std::array<float, 8> expected {
        1.0f, 0.5f, 0.5f, 0.25f,
        0.25f, 0.125f, 0.0f, 0.0f
    };

    for (std::size_t index = 0; index < input.size(); ++index) {
        REQUIRE(
            filter.process(input[index]) ==
            Catch::Approx(expected[index]).margin(0.000001f)
        );
    }
}


TEST_CASE("MultiTapDelay supports negative and greater-than-one gains", "[DSP][MultiTapDelay]")
{
    constexpr std::array<DelayTap, 2> taps {{
        {0.001f, -0.5f},
        {0.002f, 1.5f}
    }};

    MultiTapDelay filter;

    REQUIRE(filter.configure(kSampleRate, taps.data(), taps.size()) == Result::Success);

    REQUIRE(filter.process(1.0f) == Catch::Approx(0.0f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(-0.5f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(1.5f));
}


TEST_CASE("MultiTapDelay supports zero-delay taps", "[DSP][MultiTapDelay]")
{
    constexpr std::array<DelayTap, 2> taps {{
        {0.0f, 1.0f},
        {0.002f, 0.5f}
    }};

    MultiTapDelay filter;

    REQUIRE(filter.configure(kSampleRate, taps.data(), taps.size()) == Result::Success);

    REQUIRE(filter.process(1.0f) == Catch::Approx(1.0f));
    REQUIRE(filter.process(0.5f) == Catch::Approx(0.5f));
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.5f));
}


TEST_CASE("MultiTapDelay resets its delay line", "[DSP][MultiTapDelay]")
{
    constexpr std::array<DelayTap, 2> taps {{
        {0.002f, 1.0f},
        {0.004f, 0.5f}
    }};

    MultiTapDelay filter;

    REQUIRE(filter.configure(kSampleRate, taps.data(), taps.size()) == Result::Success);

    static_cast<void>(filter.process(1.0f));
    static_cast<void>(filter.process(0.5f));

    filter.reset();

    for (int index = 0; index < 6; ++index) {
        REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));
    }
}


TEST_CASE("MultiTapDelay updates an existing tap", "[DSP][MultiTapDelay]")
{
    constexpr std::array<DelayTap, 2> taps {{
        {0.002f, 0.5f},
        {0.004f, 0.25f}
    }};

    MultiTapDelay filter;

    REQUIRE(filter.configure(kSampleRate, taps.data(), taps.size()) == Result::Success);

    REQUIRE(filter.setTap(0, {0.003f, -0.75f}) == Result::Success);

    REQUIRE(filter.tap(0).delay_time == Catch::Approx(0.003f));
    REQUIRE(filter.tap(0).gain == Catch::Approx(-0.75f));

    REQUIRE(filter.process(1.0f) == Catch::Approx(0.0f));  // Sample 0
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));  // Sample 1
    REQUIRE(filter.process(0.0f) == Catch::Approx(0.0f));  // Sample 2
    REQUIRE(filter.process(0.0f) == Catch::Approx(-0.75f)); // Sample 3
}


TEST_CASE("MultiTapDelay rejects invalid tap updates", "[DSP][MultiTapDelay]")
{
    constexpr std::array<DelayTap, 2> taps {{
        {0.002f, 0.5f},
        {0.004f, 0.25f}
    }};

    MultiTapDelay filter;

    REQUIRE(filter.configure(kSampleRate, taps.data(), taps.size()) == Result::Success);

    REQUIRE(filter.setTap(2, {0.001f, 1.0f}) == Result::InvalidArgument);
    REQUIRE(filter.setTap(0, {-0.001f, 1.0f}) == Result::InvalidArgument);
    REQUIRE(filter.setTap(0, {0.001f, NAN}) == Result::InvalidArgument);
    REQUIRE(filter.setTap(0, {0.001f, INFINITY}) == Result::InvalidArgument);
    REQUIRE(filter.setTap(0, {0.005f, 1.0f}) == Result::InvalidArgument);

    REQUIRE(filter.tap(0).delay_time == Catch::Approx(0.002f));
    REQUIRE(filter.tap(0).gain == Catch::Approx(0.5f));
}


TEST_CASE("MultiTapDelay rejects invalid configuration", "[DSP][MultiTapDelay]")
{
    constexpr std::array<DelayTap, 1> valid_taps {{
        {0.002f, 0.5f}
    }};

    MultiTapDelay filter;

    REQUIRE(filter.configure(0.0f, valid_taps.data(), valid_taps.size()) ==
            Result::InvalidArgument);

    REQUIRE(filter.configure(kSampleRate, nullptr, 1) == Result::InvalidArgument);
    REQUIRE(filter.configure(kSampleRate, valid_taps.data(), 0) == Result::InvalidArgument);

    REQUIRE(
        filter.configure(
            kSampleRate,
            valid_taps.data(),
            MultiTapDelay::kMaxTapCount + 1
        ) == Result::InvalidArgument
    );

    constexpr std::array<DelayTap, 1> invalid_delay {{
        {-0.001f, 0.5f}
    }};

    REQUIRE(filter.configure(kSampleRate, invalid_delay.data(), invalid_delay.size()) ==
            Result::InvalidArgument);

    constexpr std::array<DelayTap, 1> invalid_gain {{
        {0.002f, NAN}
    }};

    REQUIRE(filter.configure(kSampleRate, invalid_gain.data(), invalid_gain.size()) ==
            Result::InvalidArgument);
}


TEST_CASE("MultiTapDelay preserves configuration after failed reconfiguration",
          "[DSP][MultiTapDelay]")
{
    constexpr std::array<DelayTap, 2> taps {{
        {0.002f, 0.5f},
        {0.004f, 0.25f}
    }};

    MultiTapDelay filter;

    REQUIRE(filter.configure(kSampleRate, taps.data(), taps.size()) == Result::Success);

    constexpr std::array<DelayTap, 1> invalid_taps {{
        {-0.001f, 1.0f}
    }};

    REQUIRE(filter.configure(kSampleRate, invalid_taps.data(), invalid_taps.size()) ==
            Result::InvalidArgument);

    REQUIRE(filter.tapCount() == 2);
    REQUIRE(filter.tap(0).delay_time == Catch::Approx(0.002f));
    REQUIRE(filter.tap(1).delay_time == Catch::Approx(0.004f));
}


TEST_CASE("MultiTapDelay supports block processing", "[DSP][MultiTapDelay]")
{
    constexpr std::array<DelayTap, 2> taps {{
        {0.002f, 0.5f},
        {0.004f, 0.25f}
    }};

    MultiTapDelay scalar_filter;
    MultiTapDelay block_filter;

    REQUIRE(scalar_filter.configure(kSampleRate, taps.data(), taps.size()) == Result::Success);
    REQUIRE(block_filter.configure(kSampleRate, taps.data(), taps.size()) == Result::Success);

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

    MultiTapDelay in_place_filter;
    REQUIRE(in_place_filter.configure(kSampleRate, taps.data(), taps.size()) == Result::Success);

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

} // namespace Grain::DSP::MultiTapDelayTests
