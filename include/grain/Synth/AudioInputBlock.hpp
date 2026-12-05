#pragma once

#include <cstddef>
#include <span>

namespace Grain::Synth {

struct AudioInputBlock {
    std::span<const std::span<const float>> channels;
    std::size_t sample_count = 0;
    std::size_t connector_index = 0;
};

}