
#include <grain/Synth/SynthBuilder.hpp>
#include <grain/Synth/SawtoothOscillatorNode.hpp>
#include <grain/Synth/GainNode.hpp>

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