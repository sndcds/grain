#pragma once

#include <grain/Synth/SynthBuilder.hpp>

#include <grain/Synth/ADSREnvelopeNode.hpp>
#include <grain/Synth/BiquadFilterNode.hpp>
#include <grain/Synth/GainNode.hpp>
#include <grain/Synth/LFONode.hpp>
#include <grain/Synth/SawtoothOscillatorNode.hpp>
#include <grain/Synth/SineOscillatorNode.hpp>
#include <grain/Synth/FormantFilterNode.hpp>
#include <grain/Synth/LadderFilterNode.hpp>

#include <string_view>
#include <variant>

namespace Grain::Synth {

using SynthNodeHandleVariant = std::variant<
    std::monostate,
    SynthNodeHandle<SineOscillatorNode>,
    SynthNodeHandle<SawtoothOscillatorNode>,
    SynthNodeHandle<BiquadFilterNode>,
    SynthNodeHandle<GainNode>,
    SynthNodeHandle<ADSREnvelopeNode>,
    SynthNodeHandle<LFONode>,
    SynthNodeHandle<FormantFilterNode>,
    SynthNodeHandle<LadderFilterNode>
>;

class SynthNodeFactory {
public:
    [[nodiscard]] static auto create(
        SynthBuilder& synth,
        std::string_view type
    ) -> SynthNodeHandleVariant {
        if (type == "SineOscillator") {
            return synth.add<SineOscillatorNode>();
        }

        if (type == "SawtoothOscillator") {
            return synth.add<SawtoothOscillatorNode>();
        }

        if (type == "BiquadFilter") {
            return synth.add<BiquadFilterNode>();
        }

        if (type == "Gain") {
            return synth.add<GainNode>();
        }

        if (type == "ADSR") {
            return synth.add<ADSREnvelopeNode>();
        }

        if (type == "LFO") {
            return synth.add<LFONode>();
        }

        if (type == "FormantFilter") {
            return synth.add<FormantFilterNode>();
        }

        if (type == "LadderFilter") {
            return synth.add<LadderFilterNode>();
        }

        return std::monostate{};
    }
};

} // namespace Grain::Synth
