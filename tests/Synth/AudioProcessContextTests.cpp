#include <grain/Synth/AudioProcessContext.hpp>

#include <catch2/catch_test_macros.hpp>

using namespace Grain::Synth;

TEST_CASE(
    "AudioProcessContext accepts valid configurations",
    "[Synth][AudioProcessContext]"
) {
    AudioProcessContext context {
        .sample_rate = 48000.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    REQUIRE(context.isValid());
}

TEST_CASE(
    "AudioProcessContext rejects zero sample rate",
    "[Synth][AudioProcessContext]"
) {
    AudioProcessContext context {
        .sample_rate = 0.0,
        .maximum_block_size = 512,
        .channel_count = 2
    };

    REQUIRE_FALSE(context.isValid());
}

TEST_CASE(
    "AudioProcessContext rejects zero block size",
    "[Synth][AudioProcessContext]"
) {
    AudioProcessContext context {
        .sample_rate = 48000.0,
        .maximum_block_size = 0,
        .channel_count = 2
    };

    REQUIRE_FALSE(context.isValid());
}

TEST_CASE(
    "AudioProcessContext rejects zero channel count",
    "[Synth][AudioProcessContext]"
) {
    AudioProcessContext context {
        .sample_rate = 48000.0,
        .maximum_block_size = 512,
        .channel_count = 0
    };

    REQUIRE_FALSE(context.isValid());
}