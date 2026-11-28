
#pragma once

#include <grain/DSP/Filter.hpp>
#include <grain/Signal/Signal.hpp>

#include <cstdint>

namespace Grain {

class SignalFilter {
public:
    /**
     * Processes a selected Signal channel range through a DSP filter.
     *
     * The selected samples are converted to normalized float PCM,
     * processed by the supplied filter, and stored in a new mono
     * Float32 Signal using the input sample rate.
     *
     * The input Signal remains unchanged. The output is replaced
     * only if processing succeeds.
     *
     * The filter's internal state is advanced by sampleCount samples.
     * The caller is responsible for resetting or reusing the filter.
     */
    [[nodiscard]]
    static auto apply(
        const Signal& input,
        int32_t channelIndex,
        int64_t startSampleIndex,
        int64_t sampleCount,
        DSP::Filter& filter,
        Signal& output
    ) noexcept -> Result;
};

} // namespace Grain
