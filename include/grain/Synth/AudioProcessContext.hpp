#pragma once

#include <cstddef>
#include <cstdint>

namespace Grain::Synth {

struct AudioProcessContext {
    double sample_rate_ = 44100.0;
    std::size_t block_size_ = 0;
    std::uint64_t block_position_ = 0;
};

} // namespace Grain::Synth