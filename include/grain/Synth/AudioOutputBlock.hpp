#pragma once

#include <cstddef>
#include <span>

namespace Grain::Synth {

struct AudioOutputBlock {
    std::span<std::span<float>> channels;
    std::size_t sample_count = 0;
};

}