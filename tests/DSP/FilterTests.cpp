
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/Filter.hpp>

#include <array>
#include <cstddef>

namespace Grain::DSPTests {

class TestFilter final : public Grain::DSP::Filter {
public:
    using Grain::DSP::Filter::process;

    [[nodiscard]]
    auto process(float input) noexcept -> float override
    {
        ++processed_samples_;
        return input * 2.0f;
    }

    void reset() noexcept override
    {
        processed_samples_ = 0;
    }

    [[nodiscard]]
    auto processedSamples() const noexcept -> std::size_t
    {
        return processed_samples_;
    }

private:
    std::size_t processed_samples_ = 0;
};


TEST_CASE("Filter processes individual samples", "[DSP][Filter]")
{
    TestFilter filter;

    CHECK(filter.process(2.0f) == 4.0f);
    CHECK(filter.process(-3.0f) == -6.0f);
    CHECK(filter.processedSamples() == 2);

    filter.reset();

    CHECK(filter.processedSamples() == 0);
}


TEST_CASE("Filter processes a block of samples", "[DSP][Filter]")
{
    TestFilter filter;

    const std::array<float, 4> input = {1.0f, 2.0f, -3.0f, 4.0f};
    std::array<float, 4> output = {};

    CHECK(filter.process(input, output) == Grain::Result::Success);

    CHECK(output[0] == 2.0f);
    CHECK(output[1] == 4.0f);
    CHECK(output[2] == -6.0f);
    CHECK(output[3] == 8.0f);
    CHECK(filter.processedSamples() == 4);
}


TEST_CASE("Filter supports in-place block processing", "[DSP][Filter]")
{
    TestFilter filter;

    std::array<float, 4> samples = {1.0f, 2.0f, 3.0f, 4.0f};

    CHECK(filter.process(samples, samples) == Grain::Result::Success);

    CHECK(samples[0] == 2.0f);
    CHECK(samples[1] == 4.0f);
    CHECK(samples[2] == 6.0f);
    CHECK(samples[3] == 8.0f);
}


TEST_CASE("Filter rejects mismatched block sizes", "[DSP][Filter]")
{
    TestFilter filter;

    const std::array<float, 3> input = {1.0f, 2.0f, 3.0f};
    std::array<float, 2> output = {-1.0f, -1.0f};

    CHECK(filter.process(input, output) == Grain::Result::InvalidArgument);

    CHECK(output[0] == -1.0f);
    CHECK(output[1] == -1.0f);
    CHECK(filter.processedSamples() == 0);
}

} // namespace Grain::DSPTests
