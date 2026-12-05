#pragma once

#include <grain/JSON/JSONAccessor.hpp>

#include <grain/Synth/SynthBuilder.hpp>

#include <grain/Synth/ADSREnvelopeNode.hpp>
#include <grain/Synth/BiquadFilterNode.hpp>
#include <grain/Synth/GainNode.hpp>
#include <grain/Synth/LFONode.hpp>
#include <grain/Synth/SawtoothOscillatorNode.hpp>
#include <grain/Synth/SineOscillatorNode.hpp>

#include <cmath>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>

namespace Grain::Synth {

//------------------------------------------------------------------------------

using SynthNodeHandleVariant = std::variant<
    std::monostate,
    SynthNodeHandle<SineOscillatorNode>,
    SynthNodeHandle<SawtoothOscillatorNode>,
    SynthNodeHandle<BiquadFilterNode>,
    SynthNodeHandle<GainNode>,
    SynthNodeHandle<ADSREnvelopeNode>,
    SynthNodeHandle<LFONode>
>;

//------------------------------------------------------------------------------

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

        return std::monostate{};
    }

private:
    [[nodiscard]] static auto readNumber(
        const Grain::JSONAccessor& parameters,
        const char* name,
        double& value
    ) -> bool {
        const auto parameter = parameters.at(name);

        if (!parameter.isValid()) {
            return true;
        }

        if (!parameter.isNumber()) {
            return false;
        }

        value = parameter.asDouble();

        return std::isfinite(value);
    }
};

} // namespace Grain::Synth
