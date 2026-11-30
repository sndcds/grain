
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/Synth/AudioBuffer.hpp>

#include <array>

namespace Grain::Synth {

TEST_CASE("AudioBuffer initializes samples to zero", "[Synth][AudioBuffer]")
{
    const AudioBuffer buffer { 4 };

    REQUIRE(buffer.size() == 4);

    const ConstAudioBufferView view = buffer.view();

    for (const float sample : view.samples()) {
        REQUIRE(sample == Catch::Approx(0.0f));
    }
}


TEST_CASE("AudioBuffer provides mutable sample access", "[Synth][AudioBuffer]")
{
    AudioBuffer buffer { 4 };

    AudioBufferView view = buffer.view();
    view.samples()[0] = 0.25f;
    view.samples()[1] = 0.5f;

    const AudioBuffer& const_buffer = buffer;
    const ConstAudioBufferView const_view = const_buffer.view();

    REQUIRE(const_view.samples()[0] == Catch::Approx(0.25f));
    REQUIRE(const_view.samples()[1] == Catch::Approx(0.5f));
}


TEST_CASE("AudioBuffer clears samples", "[Synth][AudioBuffer]")
{
    AudioBuffer buffer { 4 };

    AudioBufferView view = buffer.view();

    for (float& sample : view.samples()) {
        sample = 1.0f;
    }

    buffer.clear();

    const AudioBuffer& const_buffer = buffer;
    const ConstAudioBufferView const_view = const_buffer.view();

    for (const float sample : const_view.samples()) {
        REQUIRE(sample == Catch::Approx(0.0f));
    }
}


TEST_CASE("AudioBuffer resizes its sample storage", "[Synth][AudioBuffer]")
{
    AudioBuffer buffer { 4 };

    buffer.resize(8);

    REQUIRE(buffer.size() == 8);

    const AudioBuffer& const_buffer = buffer;
    const ConstAudioBufferView view = const_buffer.view();

    for (const float sample : view.samples()) {
        REQUIRE(sample == Catch::Approx(0.0f));
    }
}

} // namespace Grain::Synth
