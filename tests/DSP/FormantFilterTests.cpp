#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/FormantFilter.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace Grain::DSPTests {

TEST_CASE("FormantFilter configures a formant bank", "[DSP][FormantFilter]")
{
    Grain::DSP::FormantFilter filter;

    const std::array<Grain::DSP::Formant, 3> formants = {{
        {500.0f, 200.0f, 0.0f},
        {1500.0f, 250.0f, -3.0f},
        {2500.0f, 300.0f, 3.0f}
    }};

    REQUIRE(filter.configure(48000.0f, formants) == Grain::Result::Success);
    REQUIRE(filter.formantCount() == 3);
}


TEST_CASE("FormantFilter processes an impulse", "[DSP][FormantFilter]")
{
    Grain::DSP::FormantFilter filter;

    const std::array<Grain::DSP::Formant, 2> formants = {{
        {500.0f, 200.0f, 0.0f},
        {1500.0f, 250.0f, 0.0f}
    }};

    REQUIRE(filter.configure(48000.0f, formants) == Grain::Result::Success);

    std::array<float, 256> output{};

    for (std::size_t index = 0; index < output.size(); ++index) {
        const float input = index == 0 ? 1.0f : 0.0f;
        output[index] = filter.process(input);
    }

    bool hasNonZeroOutput = false;

    for (const float sample : output) {
        REQUIRE(std::isfinite(sample));

        if (std::abs(sample) > 1.0e-8f) {
            hasNonZeroOutput = true;
        }
    }

    REQUIRE(hasNonZeroOutput);
}


TEST_CASE("FormantFilter reset reproduces its initial response", "[DSP][FormantFilter]")
{
    Grain::DSP::FormantFilter filter;

    const std::array<Grain::DSP::Formant, 2> formants = {{
        {500.0f, 200.0f, 0.0f},
        {1500.0f, 250.0f, -3.0f}
    }};

    REQUIRE(filter.configure(48000.0f, formants) == Grain::Result::Success);

    std::array<float, 128> firstOutput{};

    for (std::size_t index = 0; index < firstOutput.size(); ++index) {
        const float input = index == 0 ? 1.0f : 0.0f;
        firstOutput[index] = filter.process(input);
    }

    filter.reset();

    for (std::size_t index = 0; index < firstOutput.size(); ++index) {
        const float input = index == 0 ? 1.0f : 0.0f;
        const float output = filter.process(input);

        REQUIRE(output == firstOutput[index]);
    }
}


TEST_CASE("FormantFilter supports block processing", "[DSP][FormantFilter]")
{
    Grain::DSP::FormantFilter scalarFilter;
    Grain::DSP::FormantFilter blockFilter;
    Grain::DSP::FormantFilter inPlaceFilter;

    const std::array<Grain::DSP::Formant, 2> formants = {{
        {500.0f, 200.0f, 0.0f},
        {1500.0f, 250.0f, -3.0f}
    }};

    REQUIRE(scalarFilter.configure(48000.0f, formants) == Grain::Result::Success);
    REQUIRE(blockFilter.configure(48000.0f, formants) == Grain::Result::Success);
    REQUIRE(inPlaceFilter.configure(48000.0f, formants) == Grain::Result::Success);

    std::array<float, 128> input{};
    std::array<float, 128> scalarOutput{};
    std::array<float, 128> blockOutput{};
    std::array<float, 128> inPlaceInput{};

    for (std::size_t index = 0; index < input.size(); ++index) {
        input[index] = std::sin(static_cast<float>(index) * 0.1f);
        inPlaceInput[index] = input[index];
        scalarOutput[index] = scalarFilter.process(input[index]);
    }

    REQUIRE(blockFilter.process(input, blockOutput) == Grain::Result::Success);

    for (std::size_t index = 0; index < input.size(); ++index) {
        REQUIRE(blockOutput[index] == scalarOutput[index]);
    }

    REQUIRE(inPlaceFilter.process(inPlaceInput, inPlaceInput) == Grain::Result::Success);

    for (std::size_t index = 0; index < input.size(); ++index) {
        REQUIRE(inPlaceInput[index] == scalarOutput[index]);
    }
}


TEST_CASE("FormantFilter rejects invalid configuration transactionally", "[DSP][FormantFilter]")
{
    Grain::DSP::FormantFilter filter;

    const std::array<Grain::DSP::Formant, 1> validFormants = {{
        {500.0f, 200.0f, 0.0f}
    }};

    REQUIRE(filter.configure(48000.0f, validFormants) == Grain::Result::Success);
    REQUIRE(filter.formantCount() == 1);

    const std::array<Grain::DSP::Formant, 1> invalidFormants = {{
        {500.0f, -100.0f, 0.0f}
    }};

    REQUIRE(filter.configure(48000.0f, invalidFormants) == Grain::Result::InvalidArgument);
    REQUIRE(filter.formantCount() == 1);

    REQUIRE(filter.configure(48000.0f, {}) == Grain::Result::InvalidArgument);
    REQUIRE(filter.formantCount() == 1);
}

} // namespace Grain::DSPTests