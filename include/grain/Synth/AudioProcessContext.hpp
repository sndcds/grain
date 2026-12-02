#pragma once

#include <cstddef>

namespace Grain::Synth {

struct AudioProcessContext {
    double sample_rate = 0.0;
    std::size_t maximum_block_size = 0;
    std::size_t channel_count = 0;

    [[nodiscard]] auto isValid() const noexcept -> bool {
        return
            sample_rate > 0.0 &&
            maximum_block_size > 0 &&
            channel_count > 0;
    }
};

} // namespace Grain::Synth