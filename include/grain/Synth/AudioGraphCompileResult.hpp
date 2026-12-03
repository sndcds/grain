#pragma once

#include <cstdint>

namespace Grain::Synth {

enum class AudioGraphCompileError : std::uint8_t {
    None,
    InvalidProcessContext,
    InvalidGraph,
    CycleDetected,
    ExecutionOrderNotImplemented,
    NodePreparationFailed
};

struct AudioGraphCompileResult {
    AudioGraphCompileError error = AudioGraphCompileError::None;

    [[nodiscard]] auto isSuccess() const noexcept -> bool {
        return error == AudioGraphCompileError::None;
    }
};

} // namespace Grain::Synth