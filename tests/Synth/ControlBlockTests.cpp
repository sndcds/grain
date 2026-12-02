#include <grain/Synth/ControlInputBlock.hpp>
#include <grain/Synth/ControlOutputBlock.hpp>

#include <array>

#include <catch2/catch_test_macros.hpp>

using namespace Grain::Synth;

TEST_CASE(
    "ControlBlock accepts a valid sample buffer",
    "[Synth][ControlBlock]"
) {
    std::array<float, 128> samples{};

    const ControlInputBlock block = {
        .samples = samples,
        .sample_count = samples.size()
    };

    REQUIRE(block.isValid());
}

TEST_CASE(
    "ControlBlock rejects an empty sample count",
    "[Synth][ControlBlock]"
) {
    std::array<float, 128> samples{};

    const ControlInputBlock block = {
        .samples = samples,
        .sample_count = 0
    };

    REQUIRE_FALSE(block.isValid());
}

TEST_CASE(
    "ControlBlock rejects an undersized sample buffer",
    "[Synth][ControlBlock]"
) {
    std::array<float, 64> samples{};

    const ControlInputBlock block = {
        .samples = samples,
        .sample_count = 128
    };

    REQUIRE_FALSE(block.isValid());
}

TEST_CASE(
    "ControlOutputBlock exposes writable samples",
    "[Synth][ControlBlock]"
) {
    std::array<float, 4> samples{};

    ControlOutputBlock block{
        .samples = samples,
        .sample_count = samples.size()
    };

    REQUIRE(block.isValid());

    block.samples[0] = 0.25F;
    block.samples[1] = 0.5F;
    block.samples[2] = 0.75F;
    block.samples[3] = 1.0F;

    REQUIRE(samples[0] == 0.25F);
    REQUIRE(samples[1] == 0.5F);
    REQUIRE(samples[2] == 0.75F);
    REQUIRE(samples[3] == 1.0F);
}