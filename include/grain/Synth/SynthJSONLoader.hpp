#pragma once

#include <grain/JSON/JSONAccessor.hpp>
#include <grain/Synth/SynthBuilder.hpp>
#include <grain/Synth/SynthNodeFactory.hpp>

#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <variant>

namespace Grain::Synth {

enum class SynthJSONLoadError : std::uint8_t {
    InvalidDocument,
    UnsupportedVersion,
    InvalidNodes,
    InvalidNodeDefinition,
    DuplicateNodeID,
    UnknownNodeType,
    InvalidNodeParameters,
    InvalidConnections,
    InvalidConnectionDefinition,
    UnknownConnectionNode,
    UnknownConnectionConnector,
    IncompatibleConnection,
    InvalidOutput,
    BuildFailed,
    None
};

struct SynthJSONLoadResult {
    SynthBuildResult build_result;
    SynthJSONLoadError error = SynthJSONLoadError::InvalidDocument;

    [[nodiscard]] auto isSuccess() const noexcept -> bool {
        return error == SynthJSONLoadError::None &&
               build_result.isSuccess();
    }
};

struct SynthJSONNode {
    SynthNodeHandleVariant handle;
};

class SynthJSONLoader {
public:
    explicit SynthJSONLoader(SynthBuilder& synth) noexcept
        : synth_(synth) {
    }

    [[nodiscard]] auto load(
        const JSONAccessor& document,
        const AudioProcessContext& context
    ) -> SynthJSONLoadResult {

        const SynthJSONLoadError node_error = loadNodes(document);

        if (node_error != SynthJSONLoadError::None) {
            return {
                .error = node_error
            };
        }

        const SynthJSONLoadError connection_error = loadConnections(document);

        if (connection_error != SynthJSONLoadError::None) {
            return {.error = connection_error};
        }

        const auto output = loadOutput(document);

        if (!output.isValid()) {
            return {
                .error = SynthJSONLoadError::InvalidOutput
            };
        }

        const SynthBuildResult build_result = synth_.build(output, context);

        if (!build_result.isSuccess()) {
            return {
                .build_result = build_result,
                .error = SynthJSONLoadError::BuildFailed
            };
        }

        return {
            .build_result = build_result,
            .error = SynthJSONLoadError::None
        };
    }

    [[nodiscard]] auto loadNodes(
        const JSONAccessor& document
    ) -> SynthJSONLoadError {

        if (!document.isObject()) {
            return SynthJSONLoadError::InvalidDocument;
        }

        const auto version = document.at("version");

        if (!version.isValid() || !version.isInt()) {
            return SynthJSONLoadError::InvalidDocument;
        }

        if (version.asInt32() != 1) {
            return SynthJSONLoadError::UnsupportedVersion;
        }

        const auto nodes = document.at("nodes");

        if (!nodes.isValid() || !nodes.isArray()) {
            return SynthJSONLoadError::InvalidNodes;
        }

        nodes_.clear();

        for (std::size_t index = 0; index < nodes.size(); ++index) {
            const auto node_accessor = nodes.at(index);

            if (!node_accessor.isObject()) {
                return SynthJSONLoadError::InvalidNodeDefinition;
            }

            const auto id_accessor = node_accessor.at("id");
            const auto type_accessor = node_accessor.at("type");
            const auto parameters = node_accessor.at("parameters");

            if (!id_accessor.isString() ||
                !type_accessor.isString()) {
                return SynthJSONLoadError::InvalidNodeDefinition;
            }

            const auto id = id_accessor.asString();
            const auto type = type_accessor.asString();

            const std::string id_key{id.view()};

            if (id.empty() || nodes_.contains(id_key)) {
                return SynthJSONLoadError::InvalidNodeDefinition;
            }

            auto handle = SynthNodeFactory::create(
                synth_,
                type.view()
            );

            if (std::holds_alternative<std::monostate>(handle)) {
                return SynthJSONLoadError::UnknownNodeType;
            }

            if (parameters.isValid()) {
                if (!parameters.isObject()) {
                    return SynthJSONLoadError::InvalidNodeParameters;
                }

                const bool configured = std::visit(
                    [&](auto& node_handle) -> bool {
                        using Handle = std::decay_t<decltype(node_handle)>;

                        if constexpr (std::is_same_v<Handle, std::monostate>) {
                            return false;
                        } else {
                            return node_handle->configure(parameters);
                        }
                    },
                    handle
                );

                if (!configured) {
                    return SynthJSONLoadError::InvalidNodeParameters;
                }
            } else {
                const auto empty_parameters = Grain::json::object();

                const JSONAccessor accessor{empty_parameters};

                const bool configured = std::visit(
                    [&](auto& node_handle) -> bool {
                        using Handle = std::decay_t<decltype(node_handle)>;

                        if constexpr (std::is_same_v<Handle, std::monostate>) {
                            return false;
                        } else {
                            return node_handle->configure(accessor);
                        }
                    },
                    handle
                );

                if (!configured) {
                    return SynthJSONLoadError::InvalidNodeParameters;
                }
            }

            nodes_.emplace(id_key, SynthJSONNode{std::move(handle)});
        }

        return SynthJSONLoadError::None;
    }

    auto loadConnections(const Grain::JSONAccessor& document) -> SynthJSONLoadError {
        const auto connections = document.at("connections");

        if (!connections.isArray()) {
            return SynthJSONLoadError::InvalidConnections;
        }

        for (std::size_t index = 0; index < connections.size(); ++index) {
            const auto connection = connections.at(index);

            if (!connection.isObject()) {
                return SynthJSONLoadError::InvalidConnectionDefinition;
            }

            const auto from = connection.at("from");
            const auto to = connection.at("to");

            if (!from.isObject() || !to.isObject()) {
                return SynthJSONLoadError::InvalidConnectionDefinition;
            }

            const auto from_node = from.at("node");
            const auto from_connector = from.at("connector");
            const auto to_node = to.at("node");
            const auto to_connector = to.at("connector");

            if (!from_node.isString() ||
                !from_connector.isString() ||
                !to_node.isString() ||
                !to_connector.isString()
            ) {
                return SynthJSONLoadError::InvalidConnectionDefinition;
            }

            const std::string from_id{from_node.asString().view()};
            const std::string to_id{to_node.asString().view()};

            const auto source = nodes_.find(from_id);
            const auto destination = nodes_.find(to_id);

            if (source == nodes_.end() || destination == nodes_.end()) {
                return SynthJSONLoadError::UnknownConnectionNode;
            }

            const auto output = findOutput(
                source->second.handle,
                from_connector.asString().view()
            );

            const auto input = findInput(
                destination->second.handle,
                to_connector.asString().view()
            );

            if (!output.isValid() || !input.isValid()) {
                return SynthJSONLoadError::UnknownConnectionConnector;
            }

            if (!synth_.connect(output, input)) {
                return SynthJSONLoadError::IncompatibleConnection;
            }
        }

        return SynthJSONLoadError::None;
    }

    auto loadOutput(const Grain::JSONAccessor& document) const
        -> SynthConnectorHandle {
        const auto output = document.at("output");

        if (!output.isObject()) {
            return {};
        }

        const auto node_accessor = output.at("node");
        const auto connector_accessor = output.at("connector");

        if (!node_accessor.isString() || !connector_accessor.isString()) {
            return {};
        }

        const std::string node_id{node_accessor.asString().view()};
        const auto node = nodes_.find(node_id);

        if (node == nodes_.end()) {
            return {};
        }

        return findOutput(
            node->second.handle,
            connector_accessor.asString().view()
        );
    }

private:
    SynthBuilder& synth_;

    std::unordered_map<std::string, SynthJSONNode> nodes_;


    static auto findOutput(
        const SynthNodeHandleVariant& handle,
        std::string_view name
    ) -> SynthConnectorHandle {
        return std::visit(
            [&](const auto& node_handle) -> SynthConnectorHandle {
                using Handle = std::decay_t<decltype(node_handle)>;

                if constexpr (std::is_same_v<Handle, std::monostate>) {
                    return {};
                } else {
                    return node_handle.output(name);
                }
            },
            handle
        );
    }

    static auto findInput(
        const SynthNodeHandleVariant& handle,
        std::string_view name
    ) -> SynthConnectorHandle {
        return std::visit(
            [&](const auto& node_handle) -> SynthConnectorHandle {
                using Handle = std::decay_t<decltype(node_handle)>;

                if constexpr (std::is_same_v<Handle, std::monostate>) {
                    return {};
                } else {
                    return node_handle.input(name);
                }
            },
            handle
        );
    }
};

} // namespace Grain::Synth
