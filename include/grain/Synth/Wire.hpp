#pragma once

#include <grain/Synth/Node.hpp>

#include <cstddef>

namespace Grain::Synth {

struct Wire {
    NodeId source_node_id = 0;
    std::size_t source_output_index = 0;

    NodeId destination_node_id = 0;
    std::size_t destination_input_index = 0;

    [[nodiscard]] auto isValid() const noexcept -> bool {
        return source_node_id != 0 && destination_node_id != 0;
    }
};

} // namespace Grain::Synth