#pragma once

#include <grain/Synth/AudioGraph.hpp>
#include <grain/Synth/AudioNodeConnectors.hpp>

#include <algorithm>
#include <vector>

namespace Grain::Synth {

enum class AudioGraphError {
    SourceNodeNotFound,
    TargetNodeNotFound,
    SourceConnectorNotFound,
    TargetConnectorNotFound,
    SourceIsNotOutput,
    TargetIsNotInput,
    SignalTypeMismatch,
    ChannelCountMismatch
};

struct AudioGraphValidationIssue {
    WireId wire_id_ = 0;
    AudioGraphError error_ = AudioGraphError::SourceNodeNotFound;
};

struct AudioGraphValidationResult {
    std::vector<AudioGraphValidationIssue> issues_;

    auto isValid() const -> bool {
        return issues_.empty();
    }
};

class AudioGraphValidator {
public:
    auto validate(const AudioGraph& graph) const -> AudioGraphValidationResult {
        AudioGraphValidationResult result;

        for (const AudioWire& wire : graph.wires()) {
            validateWire(graph, wire, result);
        }

        return result;
    }

private:
    auto validateWire(
        const AudioGraph& graph,
        const AudioWire& wire,
        AudioGraphValidationResult& result
    ) const -> void {
        const AudioNode* source_node = graph.findNode(wire.source_.node_id_);

        if (source_node == nullptr) {
            addIssue(result, wire.id_, AudioGraphError::SourceNodeNotFound);
            return;
        }

        const AudioNode* target_node = graph.findNode(wire.target_.node_id_);

        if (target_node == nullptr) {
            addIssue(result, wire.id_, AudioGraphError::TargetNodeNotFound);
            return;
        }

        const std::span<const AudioConnector> source_connectors =
            getConnectors(*source_node);

        const auto source_iterator = std::ranges::find(
            source_connectors,
            wire.source_.connector_id_,
            &AudioConnector::id_
        );

        if (source_iterator == source_connectors.end()) {
            addIssue(result, wire.id_, AudioGraphError::SourceConnectorNotFound);
            return;
        }

        const std::span<const AudioConnector> target_connectors =
            getConnectors(*target_node);

        const auto target_iterator = std::ranges::find(
            target_connectors,
            wire.target_.connector_id_,
            &AudioConnector::id_
        );

        if (target_iterator == target_connectors.end()) {
            addIssue(result, wire.id_, AudioGraphError::TargetConnectorNotFound);
            return;
        }

        const AudioConnector& source_connector = *source_iterator;
        const AudioConnector& target_connector = *target_iterator;

        if (source_connector.direction_ != ConnectorDirection::Output) {
            addIssue(result, wire.id_, AudioGraphError::SourceIsNotOutput);
            return;
        }

        if (target_connector.direction_ != ConnectorDirection::Input) {
            addIssue(result, wire.id_, AudioGraphError::TargetIsNotInput);
            return;
        }

        if (source_connector.signal_type_ != target_connector.signal_type_) {
            addIssue(result, wire.id_, AudioGraphError::SignalTypeMismatch);
            return;
        }

        if (source_connector.channel_count_ != target_connector.channel_count_) {
            addIssue(result, wire.id_, AudioGraphError::ChannelCountMismatch);
        }
    }

    auto addIssue(
        AudioGraphValidationResult& result,
        WireId wire_id,
        AudioGraphError error
    ) const -> void {
        result.issues_.push_back(AudioGraphValidationIssue {
            .wire_id_ = wire_id,
            .error_ = error
        });
    }
};

} // namespace Grain::Synth