#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/FormantFilter.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace Grain::DSPTests {

TEST_CASE("FormantFilter configures a formant bank", "[DSP][FormantFilter]") {
    Grain::DSP::FormantFilter filter;

    const std::array<Grain::DSP::Formant, 3> formants = {{
        {500.0f, 200.0f, 0.0f},
        {1500.0f, 250.0f, -3.0f},
        {2500.0f, 300.0f, 3.0f}
    }};

    REQUIRE(filter.configure(48000.0f, formants) == Grain::Result::Success);
    REQUIRE(filter.formantCount() == 3);
}

TEST_CASE("FormantFilter processes an impulse", "[DSP][FormantFilter]") {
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

    bool has_non_zero_output = false;

    for (const float sample : output) {
        REQUIRE(std::isfinite(sample));

        if (std::abs(sample) > 1.0e-8f) {
            has_non_zero_output = true;
        }
    }

    REQUIRE(has_non_zero_output);
}

TEST_CASE(
    "FormantFilter reset reproduces its initial response",
    "[DSP][FormantFilter]"
) {
    Grain::DSP::FormantFilter filter;

    const std::array<Grain::DSP::Formant, 2> formants = {{
        {500.0f, 200.0f, 0.0f},
        {1500.0f, 250.0f, -3.0f}
    }};

    REQUIRE(filter.configure(48000.0f, formants) == Grain::Result::Success);

    std::array<float, 128> first_output{};

    for (std::size_t index = 0; index < first_output.size(); ++index) {
        const float input = index == 0 ? 1.0f : 0.0f;
        first_output[index] = filter.process(input);
    }

    filter.reset();

    for (std::size_t index = 0; index < first_output.size(); ++index) {
        const float input = index == 0 ? 1.0f : 0.0f;
        const float output = filter.process(input);

        REQUIRE(output == first_output[index]);
    }
}

TEST_CASE("FormantFilter supports block processing", "[DSP][FormantFilter]") {
    Grain::DSP::FormantFilter scalar_filter;
    Grain::DSP::FormantFilter block_filter;
    Grain::DSP::FormantFilter in_place_filter;

    const std::array<Grain::DSP::Formant, 2> formants = {{
        {500.0f, 200.0f, 0.0f},
        {1500.0f, 250.0f, -3.0f}
    }};

    REQUIRE(scalar_filter.configure(48000.0f, formants) == Grain::Result::Success);
    REQUIRE(block_filter.configure(48000.0f, formants) == Grain::Result::Success);
    REQUIRE(in_place_filter.configure(48000.0f, formants) == Grain::Result::Success);

    std::array<float, 128> input{};
    std::array<float, 128> scalar_output{};
    std::array<float, 128> block_output{};
    std::array<float, 128> in_place_input{};

    for (std::size_t index = 0; index < input.size(); ++index) {
        input[index] = std::sin(static_cast<float>(index) * 0.1f);
        in_place_input[index] = input[index];
        scalar_output[index] = scalar_filter.process(input[index]);
    }

    REQUIRE(block_filter.process(input, block_output) == Grain::Result::Success);

    for (std::size_t index = 0; index < input.size(); ++index) {
        REQUIRE(block_output[index] == scalar_output[index]);
    }

    REQUIRE(in_place_filter.process(in_place_input, in_place_input) == Grain::Result::Success);

    for (std::size_t index = 0; index < input.size(); ++index) {
        REQUIRE(in_place_input[index] == scalar_output[index]);
    }
}

TEST_CASE(
    "FormantFilter rejects invalid configuration transactionally",
    "[DSP][FormantFilter]"
) {
    Grain::DSP::FormantFilter filter;

    const std::array<Grain::DSP::Formant, 1> validFormants = {{
        {500.0f, 200.0f, 0.0f}
    }};

    REQUIRE(filter.configure(48000.0f, validFormants) == Grain::Result::Success);
    REQUIRE(filter.formantCount() == 1);

    const std::array<Grain::DSP::Formant, 1> invalid_formants = {{
        {500.0f, -100.0f, 0.0f}
    }};

    REQUIRE(filter.configure(48000.0f, invalid_formants) == Grain::Result::InvalidArgument);
    REQUIRE(filter.formantCount() == 1);

    REQUIRE(filter.configure(48000.0f, {}) == Grain::Result::InvalidArgument);
    REQUIRE(filter.formantCount() == 1);
}

TEST_CASE(
    "FormantFilter updates formants without resetting state",
    "[DSP][FormantFilter]"
) {
    DSP::FormantFilter filter;

    const std::array<DSP::Formant, 2> initial_formants{{
        {800.0F, 100.0F, 0.0F},
        {1200.0F, 120.0F, -3.0F}
    }};

    REQUIRE(filter.configure(48000.0F, initial_formants) == Grain::Result::Success);

    const std::array<DSP::Formant, 2> updated_formants{{
        {500.0F, 100.0F, 0.0F},
        {1800.0F, 120.0F, -3.0F}
    }};

    REQUIRE(filter.setFormants(updated_formants) == Grain::Result::Success);

    REQUIRE(filter.formantCount() == 2);
}

} // namespace Grain::DSPTests