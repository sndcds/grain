#pragma once

#include <cstddef>
#include <span>

namespace Grain::Synth {

struct ControlOutputBlock {
    std::span<float> samples;
    std::size_t sample_count = 0;

    [[nodiscard]] auto isValid() const noexcept -> bool {
        return sample_count > 0 && samples.size() >= sample_count;
    }
};

}