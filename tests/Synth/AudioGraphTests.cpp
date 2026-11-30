#include <catch2/catch_test_macros.hpp>

#include <grain/Synth/AudioGraph.hpp>
#include <grain/Synth/AudioGraphValidator.hpp>

using namespace Grain::Synth;


TEST_CASE("AudioGraph adds and finds nodes", "[Synth][AudioGraph]")
{
    AudioGraph graph;

    const NodeId oscillator_id = graph.addNode(SineOscillatorParameters {});
    const NodeId amplifier_id = graph.addNode(AmplifierParameters {});

    REQUIRE(oscillator_id != amplifier_id);
    REQUIRE(graph.nodes().size() == 2);

    REQUIRE(graph.findNode(oscillator_id) != nullptr);
    REQUIRE(graph.findNode(amplifier_id) != nullptr);
    REQUIRE(graph.findNode(999) == nullptr);
}


TEST_CASE("AudioGraph removes nodes and connected wires", "[Synth][AudioGraph]")
{
    AudioGraph graph;

    const NodeId oscillator_id = graph.addNode(SineOscillatorParameters {});
    const NodeId amplifier_id = graph.addNode(AmplifierParameters {});
    const NodeId output_id = graph.addNode(AudioOutputParameters {});

    const WireId oscillator_wire_id = graph.addWire(
        { oscillator_id, 1 },
        { amplifier_id, 1 }
    );

    graph.addWire(
        { amplifier_id, 3 },
        { output_id, 1 }
    );

    REQUIRE(graph.wires().size() == 2);

    REQUIRE(graph.removeNode(amplifier_id));
    REQUIRE(graph.findNode(amplifier_id) == nullptr);
    REQUIRE(graph.wires().empty());

    REQUIRE_FALSE(graph.removeNode(amplifier_id));
    REQUIRE_FALSE(graph.removeWire(oscillator_wire_id));
}


TEST_CASE("AudioGraph removes wires", "[Synth][AudioGraph]")
{
    AudioGraph graph;

    const NodeId oscillator_id = graph.addNode(SineOscillatorParameters {});
    const NodeId amplifier_id = graph.addNode(AmplifierParameters {});

    const WireId wire_id = graph.addWire(
        { oscillator_id, 1 },
        { amplifier_id, 1 }
    );

    REQUIRE(graph.wires().size() == 1);
    REQUIRE(graph.removeWire(wire_id));
    REQUIRE(graph.wires().empty());

    REQUIRE_FALSE(graph.removeWire(wire_id));
}


TEST_CASE("AudioGraphValidator accepts valid audio and control connections", "[Synth][AudioGraph]")
{
    AudioGraph graph;

    const NodeId oscillator_id = graph.addNode(SineOscillatorParameters {});
    const NodeId adsr_id = graph.addNode(ADSRParameters {});
    const NodeId amplifier_id = graph.addNode(AmplifierParameters {});
    const NodeId output_id = graph.addNode(AudioOutputParameters {});

    graph.addWire(
        { oscillator_id, 1 },
        { amplifier_id, 1 }
    );

    graph.addWire(
        { adsr_id, 1 },
        { amplifier_id, 2 }
    );

    graph.addWire(
        { amplifier_id, 3 },
        { output_id, 1 }
    );

    const AudioGraphValidator validator;
    const AudioGraphValidationResult result = validator.validate(graph);

    REQUIRE(result.isValid());
    REQUIRE(result.issues_.empty());
}


TEST_CASE("AudioGraphValidator detects signal type mismatch", "[Synth][AudioGraph]")
{
    AudioGraph graph;

    const NodeId adsr_id = graph.addNode(ADSRParameters {});
    const NodeId amplifier_id = graph.addNode(AmplifierParameters {});

    graph.addWire(
        { adsr_id, 1 },
        { amplifier_id, 1 }
    );

    const AudioGraphValidator validator;
    const AudioGraphValidationResult result = validator.validate(graph);

    REQUIRE_FALSE(result.isValid());
    REQUIRE(result.issues_.size() == 1);
    REQUIRE(result.issues_[0].error_ == AudioGraphError::SignalTypeMismatch);
}


TEST_CASE("AudioGraphValidator detects invalid connector direction", "[Synth][AudioGraph]")
{
    AudioGraph graph;

    const NodeId amplifier_id = graph.addNode(AmplifierParameters {});
    const NodeId output_id = graph.addNode(AudioOutputParameters {});

    graph.addWire(
        { amplifier_id, 1 },
        { output_id, 1 }
    );

    const AudioGraphValidator validator;
    const AudioGraphValidationResult result = validator.validate(graph);

    REQUIRE_FALSE(result.isValid());
    REQUIRE(result.issues_.size() == 1);
    REQUIRE(result.issues_[0].error_ == AudioGraphError::SourceIsNotOutput);
}


TEST_CASE("AudioGraphValidator detects missing connectors", "[Synth][AudioGraph]")
{
    AudioGraph graph;

    const NodeId oscillator_id = graph.addNode(SineOscillatorParameters {});
    const NodeId amplifier_id = graph.addNode(AmplifierParameters {});

    graph.addWire(
        { oscillator_id, 99 },
        { amplifier_id, 1 }
    );

    const AudioGraphValidator validator;
    const AudioGraphValidationResult result = validator.validate(graph);

    REQUIRE_FALSE(result.isValid());
    REQUIRE(result.issues_.size() == 1);
    REQUIRE(result.issues_[0].error_ == AudioGraphError::SourceConnectorNotFound);
}