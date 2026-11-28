
#include <grain/Signal/SignalFFT.hpp>

#include <new>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Grain {

auto SignalFFT::forward(
    const Signal& input,
    int32_t channelIndex,
    int64_t startSampleIndex,
    const FFTConfiguration& configuration,
    std::unique_ptr<Partials>& output
) noexcept -> Result
{
    // Validate the input Signal.
    if (!input.isConfigured() || !input.hasData()) {
        return Result::NotInitialized;
    }

    if (!input.hasChannel(channelIndex) ||
        startSampleIndex < 0 ||
        !std::in_range<int64_t>(configuration.size) ||
        configuration.size == 0) {
        return Result::InvalidArgument;
    }

    const int64_t sampleCount = static_cast<int64_t>(configuration.size);

    if (startSampleIndex > input.sampleCount() ||
        sampleCount > input.sampleCount() - startSampleIndex) {
        return Result::InvalidArgument;
    }

    try {
        // Create the FFT instance.
        std::unique_ptr<FFT> fft;

        Result result = FFT::create(configuration, fft);

        if (result != Result::Success) {
            return result;
        }

        // Create a temporary Partials object.
        std::unique_ptr<Partials> temporaryOutput;

        result = Partials::create(configuration.size, temporaryOutput);

        if (result != Result::Success) {
            return result;
        }

        // Read the selected Signal range.
        std::vector<float> samples(configuration.size);

        result = input.readChannel(
            channelIndex,
            startSampleIndex,
            samples
        );

        if (result != Result::Success) {
            return result;
        }

        // Compute the forward transform directly into Partials.
        result = fft->forward(
            samples,
            temporaryOutput->mutSpectrum()
        );

        if (result != Result::Success) {
            return result;
        }

        // Replace the caller's output only after successful processing.
        output = std::move(temporaryOutput);

        return Result::Success;
    }
    catch (const std::bad_alloc&) {
        return Result::OutOfMemory;
    }
    catch (const std::length_error&) {
        return Result::InvalidArgument;
    }
    catch (...) {
        return Result::Error;
    }
}

} // namespace Grain
