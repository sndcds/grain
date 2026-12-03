#pragma once

#include <grain/Synth/Node.hpp>

#include <span>
#include <vector>

namespace Grain::Synth {

class AudioRenderPlan {
public:
    [[nodiscard]] auto executionOrder() const noexcept -> std::span<Node* const> {
        return execution_order_;
    }

    [[nodiscard]] auto delayedNodes() const noexcept -> std::span<Node* const> {
        return delayed_nodes_;
    }

private:
    friend class AudioGraphCompiler;

    std::vector<Node*> execution_order_;
    std::vector<Node*> delayed_nodes_;
};

} // namespace Grain::Synth