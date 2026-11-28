
#pragma once

#include <grain/Core/Result.hpp>
#include <grain/DSP/Convolution.hpp>
#include <grain/Signal/Signal.hpp>

#include <cstdint>

namespace Grain {

class SignalConvolution {
public:
    /**
     * Computes the full linear convolution of two selected Signal ranges.
     *
     * The result length is:
     * inputCount + impulseCount - 1
     *
     * The selected ranges are read as float samples.
     *
     * The output Signal is configured as mono Float32 and uses the
     * input Signal's sample rate.
     *
     * Both input ranges must contain at least one sample.
     * Both Signals must have the same sample rate.
     *
     * The output is replaced only if processing succeeds.
     *
     * No automatic normalization or clipping is applied.
     */
    [[nodiscard]]
    static auto process(
        const Signal& input,
        int32_t inputChannel,
        int64_t inputStart,
        int64_t inputCount,
        const Signal& impulseResponse,
        int32_t impulseChannel,
        int64_t impulseStart,
        int64_t impulseCount,
        Signal& output,
        const ConvolutionConfiguration& configuration = {}
    ) noexcept -> Result;
};

} // namespace Grain
