
#include <catch2/catch_test_macros.hpp>

#include <grain/JSON/JSON.hpp>
#include <grain/JSON/JSONAccessor.hpp>

#include <grain/Synth/SynthNodeFactory.hpp>

#include <variant>

using namespace Grain;
using namespace Grain::Synth;

TEST_CASE("SynthNodeFactory creates nodes", "[Synth][Factory]") {
    SynthBuilder synth;

    REQUIRE(std::holds_alternative<SynthNodeHandle<SineOscillatorNode>>(
        SynthNodeFactory::create(synth, "SineOscillator")));

    REQUIRE(std::holds_alternative<SynthNodeHandle<SawtoothOscillatorNode>>(
        SynthNodeFactory::create(synth, "SawtoothOscillator")));

    REQUIRE(std::holds_alternative<SynthNodeHandle<BiquadFilterNode>>(
        SynthNodeFactory::create(synth, "BiquadFilter")));

    REQUIRE(std::holds_alternative<SynthNodeHandle<GainNode>>(
        SynthNodeFactory::create(synth, "Gain")));

    REQUIRE(std::holds_alternative<SynthNodeHandle<ADSREnvelopeNode>>(
        SynthNodeFactory::create(synth, "ADSR")));

    REQUIRE(std::holds_alternative<SynthNodeHandle<LFONode>>(
        SynthNodeFactory::create(synth, "LFO")));

    REQUIRE(std::holds_alternative<std::monostate>(
        SynthNodeFactory::create(synth, "Unknown")));
}

TEST_CASE("SineOscillatorNode configures from JSON", "[Synth][Node]") {
    Grain::Synth::SineOscillatorNode oscillator;

    Grain::json parameters = {
        {"frequency", 220.0},
        {"amplitude", 0.5}
    };

    REQUIRE(oscillator.configure(Grain::JSONAccessor{parameters}));

    REQUIRE(oscillator.frequency() == 220.0);
    REQUIRE(oscillator.amplitude() == 0.5F);
}

TEST_CASE(
    "SineOscillatorNode preserves defaults in JSON configuration",
    "[Synth][Node]"
) {
    Grain::Synth::SineOscillatorNode oscillator;

    Grain::json parameters = Grain::json::object();

    REQUIRE(oscillator.configure(Grain::JSONAccessor{parameters}));

    REQUIRE(oscillator.frequency() == 440.0);
    REQUIRE(oscillator.amplitude() == 1.0F);
}

TEST_CASE(
    "SineOscillatorNode rejects invalid JSON configuration",
    "[Synth][Node]"
) {
    Grain::Synth::SineOscillatorNode oscillator;

    Grain::json parameters = {
        {"frequency", "invalid"}
    };

    REQUIRE_FALSE(oscillator.configure(Grain::JSONAccessor{parameters}));
}

TEST_CASE("SawtoothOscillatorNode configures from JSON", "[Synth][Node]") {
    Grain::Synth::SawtoothOscillatorNode oscillator;

    Grain::json parameters = {
        {"frequency", 220.0},
        {"amplitude", 0.5},
        {"vibratoDepth", 2.0}
    };

    REQUIRE(oscillator.configure(Grain::JSONAccessor{parameters}));

    REQUIRE(oscillator.frequency() == 220.0);
    REQUIRE(oscillator.amplitude() == 0.5F);
    REQUIRE(oscillator.vibratoDepth() == 2.0);
}

TEST_CASE("SynthNodeFactory creates oscillator nodes", "[Synth][Factory]") {
    SynthBuilder synth;

    auto sine = SynthNodeFactory::create(synth, "SineOscillator");
    auto sawtooth = SynthNodeFactory::create(synth, "SawtoothOscillator");

    REQUIRE(std::holds_alternative<SynthNodeHandle<SineOscillatorNode>>(sine));
    REQUIRE(std::holds_alternative<SynthNodeHandle<SawtoothOscillatorNode>>(sawtooth));
}

TEST_CASE("GainNode configures from JSON", "[Synth][Node]") {
    Grain::Synth::GainNode gain;

    Grain::json parameters = {
        {"gain", 0.75}
    };

    REQUIRE(gain.configure(Grain::JSONAccessor{parameters}));
    REQUIRE(gain.gain() == 0.75F);
}

TEST_CASE("GainNode preserves default JSON configuration", "[Synth][Node]") {
    Grain::Synth::GainNode gain;

    Grain::json parameters = Grain::json::object();

    REQUIRE(gain.configure(Grain::JSONAccessor{parameters}));
    REQUIRE(gain.gain() == 1.0F);
}

TEST_CASE("LFONode configures from JSON", "[Synth][Node]") {
    Grain::Synth::LFONode lfo;

    Grain::json parameters = {
        {"frequency", 2.5}
    };

    REQUIRE(lfo.configure(Grain::JSONAccessor{parameters}));
    REQUIRE(lfo.frequency() == 2.5);
}

TEST_CASE("LFONode preserves default JSON configuration", "[Synth][Node]") {
    Grain::Synth::LFONode lfo;
    const double default_frequency = lfo.frequency();

    Grain::json parameters = Grain::json::object();

    REQUIRE(lfo.configure(Grain::JSONAccessor{parameters}));
    REQUIRE(lfo.frequency() == default_frequency);
}

TEST_CASE("LFONode rejects invalid JSON configuration", "[Synth][Node]") {
    Grain::Synth::LFONode lfo;

    Grain::json parameters = {
        {"frequency", "invalid"}
    };

    REQUIRE_FALSE(lfo.configure(Grain::JSONAccessor{parameters}));
}

TEST_CASE("BiquadFilterNode configures from JSON", "[Synth][Node]") {
    Grain::Synth::BiquadFilterNode filter;

    Grain::json parameters = {
        {"type", "HighPass"},
        {"frequency", 800.0},
        {"q", 1.5},
        {"gainDB", 3.0},
        {"frequencyModulationDepth", 24.0},
        {"qModulationDepth", 2.0},
        {"gainModulationDepth", 12.0}
    };

    REQUIRE(filter.configure(Grain::JSONAccessor{parameters}));

    REQUIRE(filter.frequency() == 800.0F);
    REQUIRE(filter.q() == 1.5F);
    REQUIRE(filter.gainDB() == 3.0F);
    REQUIRE(filter.frequencyModulationDepth() == 24.0F);
    REQUIRE(filter.qModulationDepth() == 2.0F);
    REQUIRE(filter.gainModulationDepth() == 12.0F);
}

TEST_CASE(
    "BiquadFilterNode preserves defaults for omitted JSON parameters",
    "[Synth][Node]"
) {
    Grain::Synth::BiquadFilterNode filter;

    const float default_frequency = filter.frequency();
    const float default_q = filter.q();

    Grain::json parameters = Grain::json::object();

    REQUIRE(filter.configure(Grain::JSONAccessor{parameters}));

    REQUIRE(filter.frequency() == default_frequency);
    REQUIRE(filter.q() == default_q);
}

TEST_CASE(
    "BiquadFilterNode rejects unknown JSON filter type",
    "[Synth][Node]"
) {
    Grain::Synth::BiquadFilterNode filter;

    Grain::json parameters = {
        {"type", "UnknownFilter"}
    };

    REQUIRE_FALSE(filter.configure(Grain::JSONAccessor{parameters}));
}

TEST_CASE("ADSREnvelopeNode configures from JSON", "[Synth][Node]") {
    Grain::Synth::ADSREnvelopeNode envelope;

    Grain::json parameters = {
        {"delay", 0.1},
        {"attack", 0.8},
        {"hold", 0.2},
        {"decay", 0.8},
        {"sustain", 0.75},
        {"sustainDuration", 2.0},
        {"release", 1.1},
        {"fadeIn", 0.02},
        {"fadeOut", 0.05},
        {"speed", 1.5},
        {"amount", 0.8},
        {"attackExponent", 4.0},
        {"useDelay", true},
        {"useAttack", true},
        {"useHold", true},
        {"useSustain", true},
        {"useRelease", true},
        {"oneShot", false},
        {"attackConvex", true}
    };

    REQUIRE(envelope.configure(Grain::JSONAccessor{parameters}));
}

TEST_CASE(
    "ADSREnvelopeNode preserves defaults for omitted JSON parameters",
    "[Synth][Node]"
) {
    Grain::Synth::ADSREnvelopeNode envelope;

    Grain::json parameters = Grain::json::object();

    REQUIRE(envelope.configure(Grain::JSONAccessor{parameters}));
}

TEST_CASE(
    "ADSREnvelopeNode rejects invalid JSON configuration",
    "[Synth][Node]"
) {
    Grain::Synth::ADSREnvelopeNode envelope;

    Grain::json parameters = {
        {"attack", "invalid"}
    };

    REQUIRE_FALSE(envelope.configure(Grain::JSONAccessor{parameters}));
}

TEST_CASE(
    "SynthNodeFactory creates FormantFilterNode",
    "[Synth][Node]"
) {
    SynthBuilder synth;

    const SynthNodeHandleVariant result =
        SynthNodeFactory::create(synth, "FormantFilter");

    REQUIRE(std::holds_alternative<SynthNodeHandle<FormantFilterNode>>(result));

    const auto& node =
        std::get<SynthNodeHandle<FormantFilterNode>>(result);

    REQUIRE(node);
    REQUIRE(node->name() == "FormantFilter");
}