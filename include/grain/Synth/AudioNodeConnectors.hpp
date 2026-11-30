#pragma once

#include <grain/Synth/AudioConnector.hpp>
#include <grain/Synth/AudioNode.hpp>

#include <array>
#include <span>

namespace Grain::Synth {

inline auto getConnectors(const AudioNode& node) -> std::span<const AudioConnector> {
    static constexpr std::array sine_oscillator_connectors {
        AudioConnector {
            .id_ = 1,
            .direction_ = ConnectorDirection::Output,
            .signal_type_ = SignalType::Audio,
            .name_ = "Audio",
            .channel_count_ = 1
        }
    };

    static constexpr std::array adsr_connectors {
        AudioConnector {
            .id_ = 1,
            .direction_ = ConnectorDirection::Output,
            .signal_type_ = SignalType::Control,
            .name_ = "Envelope",
            .channel_count_ = 1
        }
    };

    static constexpr std::array amplifier_connectors {
        AudioConnector {
            .id_ = 1,
            .direction_ = ConnectorDirection::Input,
            .signal_type_ = SignalType::Audio,
            .name_ = "Audio",
            .channel_count_ = 1
        },
        AudioConnector {
            .id_ = 2,
            .direction_ = ConnectorDirection::Input,
            .signal_type_ = SignalType::Control,
            .name_ = "Gain",
            .channel_count_ = 1
        },
        AudioConnector {
            .id_ = 3,
            .direction_ = ConnectorDirection::Output,
            .signal_type_ = SignalType::Audio,
            .name_ = "Audio",
            .channel_count_ = 1
        }
    };

    static constexpr std::array audio_output_connectors {
        AudioConnector {
            .id_ = 1,
            .direction_ = ConnectorDirection::Input,
            .signal_type_ = SignalType::Audio,
            .name_ = "Audio",
            .channel_count_ = 1
        }
    };

    return std::visit([&](const auto& parameters) -> std::span<const AudioConnector> {
        using Parameters = std::decay_t<decltype(parameters)>;

        if constexpr (std::is_same_v<Parameters, SineOscillatorParameters>) {
            return sine_oscillator_connectors;
        } else if constexpr (std::is_same_v<Parameters, ADSRParameters>) {
            return adsr_connectors;
        } else if constexpr (std::is_same_v<Parameters, AmplifierParameters>) {
            return amplifier_connectors;
        } else if constexpr (std::is_same_v<Parameters, AudioOutputParameters>) {
            return audio_output_connectors;
        }
    }, node.parameters_);
}

} // namespace Grain::Synth