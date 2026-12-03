#pragma once

#include <grain/Synth/Connector.hpp>
#include <grain/Synth/AudioProcessContext.hpp>
#include <grain/Synth/AudioNodeContext.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace Grain::Synth {

using NodeId = std::uint64_t;

enum class NodeExecutionMode : std::uint8_t {
    Immediate,
    BlockDelayed
};

class Node {
public:
    explicit Node(std::string name);
    virtual ~Node() = default;

    [[nodiscard]] auto id() const noexcept -> NodeId;
    [[nodiscard]] auto name() const noexcept -> std::string_view;

    virtual auto reset() -> void = 0;

    [[nodiscard]] auto isValid() const noexcept -> bool;

    [[nodiscard]] virtual auto inputs() const noexcept -> std::span<const Connector> = 0;
    [[nodiscard]] virtual auto outputs() const noexcept -> std::span<const Connector> = 0;

    // Prepares the node for audio processing.
    //
    // Returns true on success. If preparation fails, the node must release
    // any resources it acquired before returning false.
    [[nodiscard]] virtual auto prepare(const AudioProcessContext& context) -> bool = 0;

    // Releases resources acquired during successful preparation.
    // Must be safe to call exactly once after a successful prepare().
    virtual auto unprepare() noexcept -> void {}

    //  Processes one audio block.
    //
    //  Real-time requirements:
    //  - Must not allocate or deallocate memory.
    //  - Must not perform blocking operations.
    //  - Must not access resources that can block.
    //  - Must process no more than context.sample_count samples.
    //  - All required memory must be allocated in prepare().
    virtual auto process(const AudioNodeContext& context) noexcept -> void = 0;

    virtual auto processFeedback(const AudioNodeContext& context) noexcept -> void {
        static_cast<void>(context);
    }

    virtual auto beginBlock(const AudioNodeContext& context) noexcept -> void {
        static_cast<void>(context);
    }

    [[nodiscard]] virtual auto executionMode() const noexcept -> NodeExecutionMode {
        return NodeExecutionMode::Immediate;
    }

private:
    friend class AudioGraph;

    auto setId(NodeId id) noexcept -> void;

    NodeId id_ = 0;
    std::string name_;
};

} // namespace Grain::Synth
