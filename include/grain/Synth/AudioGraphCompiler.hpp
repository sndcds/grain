#pragma once

#include <grain/Synth/AudioGraph.hpp>
#include <grain/Synth/AudioGraphCompileResult.hpp>
#include <grain/Synth/AudioProcessContext.hpp>
#include <grain/Synth/AudioRenderPlan.hpp>

namespace Grain::Synth {

class AudioGraphCompiler {
public:
    [[nodiscard]] auto validate(
        const AudioGraph& graph,
        const AudioProcessContext& context
    ) const noexcept -> AudioGraphCompileResult;

    [[nodiscard]] auto compile(
        AudioGraph& graph,
        const AudioProcessContext& context,
        AudioRenderPlan& plan
    ) -> AudioGraphCompileResult;
};

} // namespace Grain::Synth