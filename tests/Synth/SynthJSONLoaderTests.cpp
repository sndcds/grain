#include <catch2/catch_test_macros.hpp>

#include <grain/JSON/JSON.hpp>
#include <grain/JSON/JSONAccessor.hpp>
#include <grain/Synth/SynthJSONLoader.hpp>

#include <array>
#include <span>

using namespace Grain;
using namespace Grain::Synth;

TEST_CASE("SynthJSONLoader loads and renders a synth", "[Synth][JSON]") {
    json document = {
        {"version", 1},
        {"nodes", {
            {
                {"id", "oscillator"},
                {"type", "SineOscillator"},
                {"parameters", {
                    {"frequency", 440.0},
                    {"amplitude", 0.5}
                }}
            },
            {
                {"id", "gain"},
                {"type", "Gain"},
                {"parameters", {
                    {"gain", 0.8}
                }}
            }
        }},
        {"connections", {
            {
                {"from", {
                    {"node", "oscillator"},
                    {"connector", "Audio"}
                }},
                {"to", {
                    {"node", "gain"},
                    {"connector", "Audio"}
                }}
            }
        }},
        {"output", {
            {"node", "gain"},
            {"connector", "Audio"}
        }}
    };

    SynthBuilder synth;
    SynthJSONLoader loader{synth};

    const JSONAccessor accessor{document};

    const AudioProcessContext context{
        .sample_rate = 48000.0,
        .maximum_block_size = 128,
        .channel_count = 2
    };

    const SynthJSONLoadResult load_result = loader.load(accessor, context);
    REQUIRE(load_result.isSuccess());

    CHECK(synth.isBuilt());
    CHECK(synth.graph().nodeCount() == 2);
    CHECK(synth.graph().wires().size() == 1);

    std::array<float, 128> left{};
    std::array<float, 128> right{};

    std::array<std::span<float>, 2> channels{
        left,
        right
    };

    const AudioOutputBlock output{
        .channels = channels,
        .sample_count = 128
    };

    const AudioGraphRenderResult render_result = synth.render(output);

    REQUIRE(render_result.isSuccess());

    CHECK(left != std::array<float, 128>{});
    CHECK(right != std::array<float, 128>{});
}


TEST_CASE("SynthJSONLoader rejects unknown node types", "[Synth][JSON]") {
    json document = {
        {"version", 1},
        {"nodes", {
            {
                {"id", "unknown"},
                {"type", "UnknownNode"}
            }
        }}
    };

    SynthBuilder synth;
    SynthJSONLoader loader{synth};

    const JSONAccessor accessor{document};

    const AudioProcessContext context{
        .sample_rate = 48000.0,
        .maximum_block_size = 128,
        .channel_count = 2
    };

    const SynthJSONLoadResult load_result = loader.load(accessor, context);

    CHECK_FALSE(load_result.isSuccess());
    CHECK(load_result.error == SynthJSONLoadError::UnknownNodeType);
}