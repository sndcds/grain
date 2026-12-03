
#pragma once

#include <grain/Synth/Node.hpp>

#include <span>
#include <vector>

namespace Grain::Synth {

//  Represents a compiled audio graph.
//
//  The plan references nodes owned by the AudioGraph used during compilation.
//  The AudioGraph must outlive the plan and must not be modified while the
//  plan is in use.
//
//  The plan manages the preparation lifecycle of its nodes. It must not be
//  unprepared or recompiled while an audio renderer is using it.
//  Call unprepare() before modifying or destroying the AudioGraph.
class AudioRenderPlan {
public:
    [[nodiscard]] auto executionOrder() const noexcept -> std::span<Node* const> {
        return execution_order_;
    }

    [[nodiscard]] auto delayedNodes() const noexcept -> std::span<Node* const> {
        return delayed_nodes_;
    }

    //  Releases all prepared nodes in reverse preparation order and clears the plan.
    //  Must not be called while the plan is in use by an audio renderer.
    auto unprepare() noexcept -> void {
        for (auto iterator = prepared_nodes_.rbegin();
             iterator != prepared_nodes_.rend();
             ++iterator) {
            (*iterator)->unprepare();
             }

        prepared_nodes_.clear();
        execution_order_.clear();
        delayed_nodes_.clear();
    }

private:
    friend class AudioGraphCompiler;

    std::vector<Node*> execution_order_;
    std::vector<Node*> delayed_nodes_;
    std::vector<Node*> prepared_nodes_;
};

} // namespace Grain::Synth
