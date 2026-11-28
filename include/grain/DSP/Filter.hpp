
#pragma once

#include <grain/Core/Result.hpp>

#include <span>

namespace Grain::DSP {

class Filter {
public:
    virtual ~Filter() noexcept = default;

    [[nodiscard]]
    virtual auto process(float input) noexcept -> float = 0;

    [[nodiscard]]
    virtual auto process(
        std::span<const float> input,
        std::span<float> output
    ) noexcept -> Result;

    virtual void reset() noexcept = 0;
};

} // namespace Grain::DSP
