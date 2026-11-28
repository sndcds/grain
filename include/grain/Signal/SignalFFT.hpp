
#pragma once

#include <grain/Core/Result.hpp>
#include <grain/DSP/FFT/FFT.hpp>
#include <grain/DSP/Partials.hpp>
#include <grain/Signal/Signal.hpp>

#include <cstdint>
#include <memory>

namespace Grain {

class SignalFFT {
public:
    /**
     * Computes the forward FFT of a selected Signal channel range.
     *
     * The number of input samples must equal configuration.size.
     *
     * The selected samples are converted to float before transformation.
     *
     * The resulting spectrum is stored in a Partials instance.
     * The spectrum is unnormalized, following Grain::FFT conventions.
     *
     * The output pointer is replaced only if processing succeeds.
     *
     * @param input Source Signal.
     * @param channelIndex Channel to read.
     * @param startSampleIndex First sample to read.
     * @param configuration FFT size and backend configuration.
     * @param output Receives the resulting spectrum.
     */
    [[nodiscard]]
    static auto forward(
        const Signal& input,
        int32_t channelIndex,
        int64_t startSampleIndex,
        const FFTConfiguration& configuration,
        std::unique_ptr<Partials>& output
    ) noexcept -> Result;
};

} // namespace Grain
