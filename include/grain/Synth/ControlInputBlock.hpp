#pragma once

#include <cstddef>
#include <span>

namespace Grain::Synth {

struct ControlInputBlock {
    std::span<const float> samples;
    std::size_t sample_count = 0;
    std::size_t connector_index = 0;

    [[nodiscard]] auto isValid() const noexcept -> bool {
        return sample_count > 0 && samples.size() >= sample_count;
    }
};

}