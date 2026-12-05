
#include <grain/Synth/SynthBuilder.hpp>
#include <grain/Synth/SineOscillatorNode.hpp>
#include <grain/Synth/SawtoothOscillatorNode.hpp>
#include <grain/Synth/GainNode.hpp>
#include "grain/Synth/LFONode.hpp"
#include "grain/Synth/BiquadFilterNode.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace Grain::Synth;

//------------------------------------------------------------------------------

TEST_CASE("SynthBuilder adds nodes and returns typed handles", "[Synth][SynthBuilder]") {
    SynthBuilder synth;

    auto oscillator = synth.add<SawtoothOscillatorNode>();
    auto gain = synth.add<GainNode>();

    REQUIRE(oscillator);
    REQUIRE(gain);

    CHECK(oscillator.get() != nullptr);
    CHECK(gain.get() != nullptr);

    CHECK(oscillator.id() != 0);
    CHECK(gain.id() != 0);
    CHECK(oscillator.id() != gain.id());

    CHECK(synth.graph().nodeCount() == 2);
}

//------------------------------------------------------------------------------

TEST_CASE("SynthBuilder connects compatible nodes", "[Synth][SynthBuilder]") {
    SynthBuilder synth;

    auto oscillator = synth.add<SawtoothOscillatorNode>();
    auto gain = synth.add<GainNode>();

    REQUIRE(oscillator);
    REQUIRE(gain);

    CHECK(synth.connect(oscillator, 0, gain, 0));
    CHECK(synth.graph().wires().size() == 1);
}

//------------------------------------------------------------------------------

TEST_CASE("SynthBuilder rejects invalid connector indices", "[Synth][SynthBuilder]") {
    SynthBuilder synth;

    auto oscillator = synth.add<SawtoothOscillatorNode>();
    auto gain = synth.add<GainNode>();

    REQUIRE(oscillator);
    REQUIRE(gain);

    CHECK_FALSE(synth.connect(oscillator, 1, gain, 0));
    CHECK_FALSE(synth.connect(oscillator, 0, gain, 99));

    CHECK(synth.graph().wires().empty());
}

//------------------------------------------------------------------------------

TEST_CASE("SynthBuilder rejects handles from different builders", "[Synth][SynthBuilder]") {
    SynthBuilder first;
    SynthBuilder second;

    auto oscillator = first.add<SawtoothOscillatorNode>();
    auto gain = second.add<GainNode>();

    REQUIRE(oscillator);
    REQUIRE(gain);

    CHECK_FALSE(first.connect(oscillator, 0, gain, 0));
    CHECK(first.graph().wires().empty());
    CHECK(second.graph().wires().empty());
}

TEST_CASE("SynthBuilder connects using connector handles", "[Synth][SynthBuilder]") {
    SynthBuilder synth;

    auto oscillator = synth.add<SawtoothOscillatorNode>();
    auto gain = synth.add<GainNode>();

    REQUIRE(oscillator);
    REQUIRE(gain);

    CHECK(oscillator.output(0).isValid());
    CHECK(gain.input(0).isValid());

    CHECK(synth.connect(oscillator.output(0), gain.input(0)));
    CHECK(synth.graph().wires().size() == 1);
}

TEST_CASE("SynthBuilder rejects invalid connector handles", "[Synth][SynthBuilder]") {
    SynthBuilder synth;

    auto oscillator = synth.add<SawtoothOscillatorNode>();
    auto gain = synth.add<GainNode>();

    REQUIRE(oscillator);
    REQUIRE(gain);

    CHECK_FALSE(oscillator.output(99).isValid());
    CHECK_FALSE(gain.input(99).isValid());

    CHECK_FALSE(synth.connect(oscillator.output(99), gain.input(0)));
    CHECK(synth.graph().wires().empty());
}

TEST_CASE("SynthBuilder connects using named connectors", "[Synth][SynthBuilder]") {
    SynthBuilder synth;

    auto oscillator = synth.add<SawtoothOscillatorNode>();
    auto gain = synth.add<GainNode>();

    REQUIRE(oscillator);
    REQUIRE(gain);

    CHECK(oscillator.audioOutput().isValid());
    CHECK(gain.audioInput().isValid());
    CHECK(gain.gainInput().isValid());

    CHECK(synth.connect(
        oscillator.audioOutput(),
        gain.audioInput()
    ));

    CHECK(synth.graph().wires().size() == 1);
}

TEST_CASE("SynthBuilder rejects unknown connector names", "[Synth][SynthBuilder]") {
    SynthBuilder synth;

    auto oscillator = synth.add<SawtoothOscillatorNode>();

    REQUIRE(oscillator);

    CHECK_FALSE(oscillator.output("Unknown").isValid());
    CHECK_FALSE(oscillator.input("Audio").isValid());
}

TEST_CASE("SynthBuilder connects nodes using their first compatible audio connectors",
          "[Synth][SynthBuilder]") {
    SynthBuilder synth;

    auto oscillator = synth.add<SawtoothOscillatorNode>();
    auto gain = synth.add<GainNode>();

    REQUIRE(oscillator);
    REQUIRE(gain);

    CHECK(synth.connect(oscillator, gain));
    CHECK(synth.graph().wires().size() == 1);

    const auto& wire = synth.graph().wires().front();

    CHECK(wire.source_node_id == oscillator.id());
    CHECK(wire.source_output_index == 0);
    CHECK(wire.destination_node_id == gain.id());
    CHECK(wire.destination_input_index == 0);
}

TEST_CASE("SynthBuilder builds and renders an audio graph", "[Synth][SynthBuilder]") {
    SynthBuilder synth;

    auto oscillator = synth.add<SawtoothOscillatorNode>();
    auto gain = synth.add<GainNode>();

    REQUIRE(oscillator);
    REQUIRE(gain);

    REQUIRE(oscillator->setFrequency(440.0));
    REQUIRE(synth.connect(oscillator, gain));

    const AudioProcessContext context{
        .sample_rate = 48000.0,
        .maximum_block_size = 128,
        .channel_count = 2
    };

    const SynthBuildResult build_result =
        synth.build(gain.audioOutput(), context);

    REQUIRE(build_result.isSuccess());
    CHECK(synth.isBuilt());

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

    const AudioGraphRenderResult render_result =
        synth.render(output);

    REQUIRE(render_result.isSuccess());

    CHECK(left != std::array<float, 128>{});
    CHECK(right != std::array<float, 128>{});
}

TEST_CASE("SynthBuilder connects explicit connectors", "[Synth][SynthBuilder]") {
    SynthBuilder synth;

    auto oscillator = synth.add<SawtoothOscillatorNode>();
    auto gain = synth.add<GainNode>();

    REQUIRE(oscillator);
    REQUIRE(gain);

    CHECK(synth.connect(
        oscillator.audioOutput(),
        gain.audioInput()
    ));

    CHECK_FALSE(synth.connect(
        oscillator.audioInput(),
        gain.audioInput()
    ));

    CHECK_FALSE(synth.connect(
        oscillator.audioOutput(),
        gain.audioOutput()
    ));

    CHECK(synth.graph().wires().size() == 1);
}

TEST_CASE("SynthBuilder connects Biquad filter modulation", "[Synth][SynthBuilder]") {
    SynthBuilder synth;

    auto oscillator = synth.add<SawtoothOscillatorNode>();
    auto lfo = synth.add<LFONode>();
    auto filter = synth.add<BiquadFilterNode>();

    REQUIRE(oscillator);
    REQUIRE(lfo);
    REQUIRE(filter);

    CHECK(synth.connect(oscillator.audioOutput(), filter.audioInput()));
    CHECK(synth.connect(lfo.controlOutput(), filter.frequencyInput()));

    REQUIRE(synth.graph().wires().size() == 2);
}

TEST_CASE("SynthBuilder invalidates its build when adding a node", "[Synth][SynthBuilder]") {
    SynthBuilder synth;

    auto oscillator = synth.add<SawtoothOscillatorNode>();
    auto gain = synth.add<GainNode>();

    REQUIRE(oscillator);
    REQUIRE(gain);
    REQUIRE(synth.connect(oscillator, gain));

    const AudioProcessContext context{
        .sample_rate = 48000.0,
        .maximum_block_size = 128,
        .channel_count = 2
    };

    REQUIRE(synth.build(gain.audioOutput(), context).isSuccess());
    CHECK(synth.isBuilt());

    auto another_oscillator = synth.add<SineOscillatorNode>();

    REQUIRE(another_oscillator);
    CHECK_FALSE(synth.isBuilt());
}

TEST_CASE("SynthBuilder invalidates its build when connecting nodes", "[Synth][SynthBuilder]") {
    SynthBuilder synth;

    auto oscillator = synth.add<SawtoothOscillatorNode>();
    auto filter = synth.add<BiquadFilterNode>();
    auto gain = synth.add<GainNode>();
    auto lfo = synth.add<LFONode>();

    REQUIRE(oscillator);
    REQUIRE(filter);
    REQUIRE(gain);
    REQUIRE(lfo);

    REQUIRE(synth.connect(oscillator.audioOutput(), filter.audioInput()));
    REQUIRE(synth.connect(filter.audioOutput(), gain.audioInput()));

    const AudioProcessContext context{
        .sample_rate = 48000.0,
        .maximum_block_size = 128,
        .channel_count = 2
    };

    REQUIRE(synth.build(gain.audioOutput(), context).isSuccess());
    CHECK(synth.isBuilt());

    REQUIRE(synth.connect(lfo.controlOutput(), filter.frequencyInput()));

    CHECK_FALSE(synth.isBuilt());
}

TEST_CASE("SynthBuilder clears its graph and build state", "[Synth][SynthBuilder]") {
    SynthBuilder synth;

    auto oscillator = synth.add<SawtoothOscillatorNode>();
    auto gain = synth.add<GainNode>();

    REQUIRE(oscillator);
    REQUIRE(gain);
    REQUIRE(synth.connect(oscillator, gain));

    const AudioProcessContext context{
        .sample_rate = 48000.0,
        .maximum_block_size = 128,
        .channel_count = 2
    };

    REQUIRE(synth.build(gain.audioOutput(), context).isSuccess());
    CHECK(synth.isBuilt());
    CHECK(synth.graph().nodeCount() == 2);
    CHECK(synth.graph().wires().size() == 1);

    synth.clear();

    CHECK_FALSE(synth.isBuilt());
    CHECK(synth.graph().nodeCount() == 0);
    CHECK(synth.graph().wires().empty());
}

TEST_CASE("SynthBuilder can build a new graph after clear", "[Synth][SynthBuilder]") {
    SynthBuilder synth;

    auto first_oscillator = synth.add<SawtoothOscillatorNode>();
    auto first_gain = synth.add<GainNode>();

    REQUIRE(first_oscillator);
    REQUIRE(first_gain);
    REQUIRE(synth.connect(first_oscillator, first_gain));

    const AudioProcessContext context{
        .sample_rate = 48000.0,
        .maximum_block_size = 128,
        .channel_count = 2
    };

    REQUIRE(synth.build(first_gain.audioOutput(), context).isSuccess());

    synth.clear();

    auto second_oscillator = synth.add<SineOscillatorNode>();
    auto second_gain = synth.add<GainNode>();

    REQUIRE(second_oscillator);
    REQUIRE(second_gain);
    REQUIRE(synth.connect(second_oscillator, second_gain));

    const auto result = synth.build(second_gain.audioOutput(), context);

    REQUIRE(result.isSuccess());
    CHECK(synth.isBuilt());
    CHECK(synth.graph().nodeCount() == 2);
    CHECK(synth.graph().wires().size() == 1);
}