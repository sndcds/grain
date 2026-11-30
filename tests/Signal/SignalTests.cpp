
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/Signal/Signal.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <limits>

namespace Grain::SignalTests {

TEST_CASE("Signal channel read and write", "[Signal][Channel]")
{
    Signal signal;

    REQUIRE(
        signal.configure(
            2,
            48000,
            5,
            SignalSampleType::Float32
        ) == SignalData::kErrNone
    );

    SECTION("writes and reads a complete channel")
    {
        const std::array<float, 5> left = {
            0.1f, 0.2f, 0.3f, 0.4f, 0.5f
        };

        REQUIRE(signal.writeChannel(0, 0, left) == Result::Success);

        std::array<float, 5> actual{};

        REQUIRE(signal.readChannel(0, 0, actual) == Result::Success);

        for (std::size_t i = 0; i < left.size(); ++i) {
            REQUIRE(actual[i] == Catch::Approx(left[i]));
        }
    }

    SECTION("does not modify other channels")
    {
        const std::array<float, 3> left = {
            1.0f, 2.0f, 3.0f
        };

        REQUIRE(signal.writeChannel(0, 1, left) == Result::Success);

        for (int64_t i = 0; i < signal.sampleCount(); ++i) {
            REQUIRE(signal.readFloat(1, i) == 0.0f);
        }
    }

    SECTION("reads a selected range")
    {
        const std::array<float, 5> samples = {
            1.0f, 2.0f, 3.0f, 4.0f, 5.0f
        };

        REQUIRE(signal.writeChannel(1, 0, samples) == Result::Success);

        std::array<float, 3> actual{};

        REQUIRE(signal.readChannel(1, 1, actual) == Result::Success);

        REQUIRE(actual[0] == 2.0f);
        REQUIRE(actual[1] == 3.0f);
        REQUIRE(actual[2] == 4.0f);
    }

    SECTION("writes a selected range")
    {
        const std::array<float, 2> samples = {
            7.0f, 8.0f
        };

        REQUIRE(signal.writeChannel(0, 2, samples) == Result::Success);

        REQUIRE(signal.readFloat(0, 0) == 0.0f);
        REQUIRE(signal.readFloat(0, 1) == 0.0f);
        REQUIRE(signal.readFloat(0, 2) == 7.0f);
        REQUIRE(signal.readFloat(0, 3) == 8.0f);
        REQUIRE(signal.readFloat(0, 4) == 0.0f);
    }

    SECTION("supports empty ranges at the end of a channel")
    {
        const std::span<float> empty_read;
        const std::span<const float> empty_write;

        REQUIRE(signal.readChannel(0, 5, empty_read) == Result::Success);
        REQUIRE(signal.writeChannel(0, 5, empty_write) == Result::Success);
    }
}


TEST_CASE("Signal channel access validates arguments", "[Signal][Channel]")
{
    Signal signal;

    REQUIRE(
        signal.configure(
            2,
            48000,
            5,
            SignalSampleType::Float32
        ) == SignalData::kErrNone
    );

    const std::array<float, 2> samples = {
        1.0f, 2.0f
    };

    SECTION("rejects an invalid channel")
    {
        REQUIRE(
            signal.readChannel(2, 0, std::span<float>{}) ==
            Result::InvalidArgument
        );

        REQUIRE(
            signal.writeChannel(-1, 0, samples) ==
            Result::InvalidArgument
        );
    }

    SECTION("rejects a negative start index")
    {
        REQUIRE(
            signal.readChannel(-1, -1, std::span<float>{}) ==
            Result::InvalidArgument
        );

        REQUIRE(
            signal.writeChannel(0, -1, samples) ==
            Result::InvalidArgument
        );
    }

    SECTION("rejects a range extending beyond the channel")
    {
        std::array<float, 2> output{};

        REQUIRE(
            signal.readChannel(
                0,
                4,
                std::span<float>{output}
            ) == Result::InvalidArgument
        );

        REQUIRE(
            signal.writeChannel(0, 4, samples) ==
            Result::InvalidArgument
        );
    }

    SECTION("rejects a start index beyond the channel")
    {
        REQUIRE(
            signal.readChannel(0, 6, std::span<float>{}) ==
            Result::InvalidArgument
        );

        REQUIRE(
            signal.writeChannel(0, 6, std::span<const float>{}) ==
            Result::InvalidArgument
        );
    }
}


TEST_CASE("Signal channel access requires initialized data", "[Signal][Channel]")
{
    Signal signal;

    std::array<float, 2> output{};
    const std::array<float, 2> input = {1.0f, 2.0f};

    REQUIRE(
        signal.readChannel(0, 0, output) ==
        Result::NotInitialized
    );

    REQUIRE(
        signal.writeChannel(0, 0, input) ==
        Result::NotInitialized
    );
}



TEST_CASE("Signal channel access converts sample formats", "[Signal][Channel]")
{
    Signal signal;

    REQUIRE(
        signal.configure(
            1,
            48000,
            4,
            SignalSampleType::Int16
        ) == SignalData::kErrNone
    );

    SECTION("converts normalized float input to integer storage")
    {
        const std::array<float, 4> input = {
            0.5f, -0.5f, 0.75f, -1.0f
        };

        REQUIRE(signal.writeChannel(0, 0, input) == Result::Success);

        REQUIRE(signal.readInt16(0, 0) == 16384);
        REQUIRE(signal.readInt16(0, 1) == -16384);
        REQUIRE(signal.readInt16(0, 2) == 24576);
        REQUIRE(signal.readInt16(0, 3) == -32768);
    }

    SECTION("clips values outside the normalized range")
    {
        const std::array<float, 4> input = {
            2.0f, -2.0f, 1.0f, -1.0f
        };

        REQUIRE(signal.writeChannel(0, 0, input) == Result::Success);

        REQUIRE(signal.readInt16(0, 0) == 32767);
        REQUIRE(signal.readInt16(0, 1) == -32768);
        REQUIRE(signal.readInt16(0, 2) == 32767);
        REQUIRE(signal.readInt16(0, 3) == -32768);
    }

    SECTION("converts integer storage to normalized float output")
    {
        signal.writeInt16(0, 0, 16384);
        signal.writeInt16(0, 1, -16384);
        signal.writeInt16(0, 2, 24576);
        signal.writeInt16(0, 3, -32768);

        std::array<float, 4> output{};

        REQUIRE(signal.readChannel(0, 0, output) == Result::Success);

        REQUIRE(output[0] == Catch::Approx(0.5f));
        REQUIRE(output[1] == Catch::Approx(-0.5f));
        REQUIRE(output[2] == Catch::Approx(0.75f));
        REQUIRE(output[3] == Catch::Approx(-1.0f));
    }

    SECTION("rejects NaN without modifying integer samples")
    {
        const std::array<float, 4> initial = {
            0.1f, 0.2f, 0.3f, 0.4f
        };

        REQUIRE(signal.writeChannel(0, 0, initial) == Result::Success);

        const std::array<float, 2> invalid = {
            0.5f, std::numeric_limits<float>::quiet_NaN()
        };

        REQUIRE(
            signal.writeChannel(0, 0, invalid) == Result::InvalidArgument
        );

        std::array<float, 4> actual{};

        REQUIRE(signal.readChannel(0, 0, actual) == Result::Success);

        for (std::size_t i = 0; i < initial.size(); ++i) {
            REQUIRE(actual[i] == Catch::Approx(initial[i]).margin(0.00002f));
        }
    }
}


} // namespace Grain::SignalTests
