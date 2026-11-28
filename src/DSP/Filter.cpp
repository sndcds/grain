
#include <grain/DSP/Filter.hpp>

namespace Grain::DSP {

auto Filter::process(
    std::span<const float> input,
    std::span<float> output
) noexcept -> Result
{
    if (input.size() != output.size()) {
        return Result::InvalidArgument;
    }

    for (std::size_t i = 0; i < input.size(); ++i) {
        output[i] = process(input[i]);
    }

    return Result::Success;
}

} // namespace Grain::DSP
