
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/LadderFilter.hpp>

#include <array>
#include <cmath>

namespace Grain::DSP::LadderFilterTests {


TEST_CASE("LadderFilter configures successfully", "[DSP][LadderFilter]")
{
    LadderFilter filter;

    REQUIRE(
        filter.configure(48000.0f, 1000.0f, 0.5f, 1.0f) ==
        Result::Success
    );

    REQUIRE(filter.frequency() == Catch::Approx(1000.0f));
    REQUIRE(filter.resonance() == Catch::Approx(0.5f));
    REQUIRE(filter.drive() == Catch::Approx(1.0f));
}


TEST_CASE("LadderFilter rejects invalid configuration", "[DSP][LadderFilter]")
{
    LadderFilter filter;

    REQUIRE(
        filter.configure(48000.0f, 1000.0f, 0.5f, 1.0f) ==
        Result::Success
    );

    REQUIRE(filter.configure(0.0f, 1000.0f) == Result::InvalidArgument);
    REQUIRE(filter.configure(48000.0f, 0.0f) == Result::InvalidArgument);
    REQUIRE(filter.configure(48000.0f, 24000.0f) == Result::InvalidArgument);
    REQUIRE(filter.configure(48000.0f, 1000.0f, -0.1f) == Result::InvalidArgument);
    REQUIRE(filter.configure(48000.0f, 1000.0f, 1.1f) == Result::InvalidArgument);
    REQUIRE(filter.configure(48000.0f, 1000.0f, 0.5f, 0.0f) == Result::InvalidArgument);

    REQUIRE(filter.frequency() == Catch::Approx(1000.0f));
    REQUIRE(filter.resonance() == Catch::Approx(0.5f));
    REQUIRE(filter.drive() == Catch::Approx(1.0f));
}


TEST_CASE("LadderFilter produces finite output with resonance", "[DSP][LadderFilter]")
{
    LadderFilter filter;

    REQUIRE(
        filter.configure(48000.0f, 1000.0f, 0.95f, 2.0f) ==
        Result::Success
    );

    for (int index = 0; index < 2048; ++index) {
        const float input = index == 0 ? 1.0f : 0.0f;
        const float output = filter.process(input);

        REQUIRE(std::isfinite(output));
        REQUIRE(output >= -1.0f);
        REQUIRE(output <= 1.0f);
    }
}


TEST_CASE("LadderFilter parameter setters validate their arguments", "[DSP][LadderFilter]")
{
    LadderFilter filter;

    REQUIRE(
        filter.configure(48000.0f, 1000.0f, 0.25f, 1.5f) ==
        Result::Success
    );

    REQUIRE(filter.setFrequency(2000.0f) == Result::Success);
    REQUIRE(filter.frequency() == Catch::Approx(2000.0f));

    REQUIRE(filter.setResonance(0.75f) == Result::Success);
    REQUIRE(filter.resonance() == Catch::Approx(0.75f));

    REQUIRE(filter.setDrive(3.0f) == Result::Success);
    REQUIRE(filter.drive() == Catch::Approx(3.0f));

    REQUIRE(filter.setFrequency(0.0f) == Result::InvalidArgument);
    REQUIRE(filter.setFrequency(24000.0f) == Result::InvalidArgument);
    REQUIRE(filter.setResonance(-0.1f) == Result::InvalidArgument);
    REQUIRE(filter.setResonance(1.1f) == Result::InvalidArgument);
    REQUIRE(filter.setDrive(0.0f) == Result::InvalidArgument);

    REQUIRE(filter.frequency() == Catch::Approx(2000.0f));
    REQUIRE(filter.resonance() == Catch::Approx(0.75f));
    REQUIRE(filter.drive() == Catch::Approx(3.0f));
}


TEST_CASE("LadderFilter reset clears its internal state", "[DSP][LadderFilter]")
{
    LadderFilter filter;

    REQUIRE(
        filter.configure(48000.0f, 1000.0f, 0.5f, 1.0f) ==
        Result::Success
    );

    const float firstOutput = filter.process(1.0f);

    for (int index = 0; index < 32; ++index) {
        static_cast<void>(filter.process(0.0f));
    }

    filter.reset();

    const float resetOutput = filter.process(1.0f);

    REQUIRE(resetOutput == Catch::Approx(firstOutput).margin(0.000001f));
}


TEST_CASE("LadderFilter block processing matches scalar processing", "[DSP][LadderFilter]")
{
    LadderFilter scalarFilter;
    LadderFilter blockFilter;

    REQUIRE(
        scalarFilter.configure(48000.0f, 1500.0f, 0.6f, 1.5f) ==
        Result::Success
    );

    REQUIRE(
        blockFilter.configure(48000.0f, 1500.0f, 0.6f, 1.5f) ==
        Result::Success
    );

    std::array<float, 64> input {};
    std::array<float, 64> scalarOutput {};
    std::array<float, 64> blockOutput {};

    for (std::size_t index = 0; index < input.size(); ++index) {
        input[index] = index == 0 ? 1.0f : 0.0f;
    }

    for (std::size_t index = 0; index < input.size(); ++index) {
        scalarOutput[index] = scalarFilter.process(input[index]);
    }

    REQUIRE(
        blockFilter.process(input, blockOutput) ==
        Result::Success
    );

    for (std::size_t index = 0; index < input.size(); ++index) {
        REQUIRE(
            blockOutput[index] ==
            Catch::Approx(scalarOutput[index]).margin(0.000001f)
        );
    }
}


TEST_CASE("LadderFilter supports in-place block processing", "[DSP][LadderFilter]")
{
    LadderFilter filter;

    REQUIRE(
        filter.configure(48000.0f, 1000.0f, 0.4f, 1.0f) ==
        Result::Success
    );

    std::array<float, 8> samples {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f
    };

    REQUIRE(filter.process(samples, samples) == Result::Success);

    for (const float sample : samples) {
        REQUIRE(std::isfinite(sample));
    }
}


TEST_CASE("LadderFilter rejects mismatched block sizes", "[DSP][LadderFilter]")
{
    LadderFilter filter;

    REQUIRE(
        filter.configure(48000.0f, 1000.0f) ==
        Result::Success
    );

    constexpr std::array<float, 4> input {};
    std::array<float, 3> output {};

    REQUIRE(
        filter.process(input, output) ==
        Result::InvalidArgument
    );
}

} // namespace Grain::DSP::LadderFilterTests
