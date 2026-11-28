
#include <grain/Signal/SignalConvolution.hpp>

#include <limits>
#include <new>
#include <stdexcept>
#include <vector>

namespace Grain {

auto SignalConvolution::process(
    const Signal& input,
    int32_t inputChannel,
    int64_t inputStart,
    int64_t inputCount,
    const Signal& impulseResponse,
    int32_t impulseChannel,
    int64_t impulseStart,
    int64_t impulseCount,
    Signal& output,
    const ConvolutionConfiguration& configuration
) noexcept -> Result {

    // Validate input signals.
    if (!input.isConfigured() || !input.hasData() ||
        !impulseResponse.isConfigured() || !impulseResponse.hasData()) {
        return Result::NotInitialized;
    }

    // Validate sample rates.
    if (input.sampleRate() != impulseResponse.sampleRate()) {
        return Result::InvalidArgument;
    }

    // Validate channels and ranges.
    if (!input.hasChannel(inputChannel) ||
        !impulseResponse.hasChannel(impulseChannel) ||
        inputStart < 0 ||
        impulseStart < 0 ||
        inputCount <= 0 ||
        impulseCount <= 0 ||
        inputStart > input.sampleCount() ||
        impulseStart > impulseResponse.sampleCount() ||
        inputCount > input.sampleCount() - inputStart ||
        impulseCount > impulseResponse.sampleCount() - impulseStart) {
        return Result::InvalidArgument;
    }

    // Calculate output length safely.
    const int64_t maxSampleCount = std::numeric_limits<int64_t>::max();

    if (inputCount - 1 > maxSampleCount - impulseCount) {
        return Result::InvalidArgument;
    }

    const int64_t outputCount = inputCount + impulseCount - 1;

    try {
        // Allocate temporary input buffers.
        std::vector<float> inputSamples(
            static_cast<std::size_t>(inputCount)
        );

        std::vector<float> impulseSamples(
            static_cast<std::size_t>(impulseCount)
        );

        // Read selected input ranges.
        Result result = input.readChannel(
            inputChannel,
            inputStart,
            inputSamples
        );

        if (result != Result::Success) {
            return result;
        }

        result = impulseResponse.readChannel(
            impulseChannel,
            impulseStart,
            impulseSamples
        );

        if (result != Result::Success) {
            return result;
        }

        // Perform convolution.
        std::vector<float> convolutionResult;

        result = Convolution::process(
            inputSamples,
            impulseSamples,
            convolutionResult,
            configuration
        );

        if (result != Result::Success) {
            return result;
        }

        if (convolutionResult.size() != static_cast<std::size_t>(outputCount)) {
            return Result::Error;
        }

        // Configure a temporary output signal.
        Signal temporaryOutput;

        const int32_t configureResult = temporaryOutput.configure(
            1,
            input.sampleRate(),
            outputCount,
            SignalSampleType::Float32
        );

        if (configureResult != SignalData::kErrNone) {
            if (configureResult == SignalData::kErrAllocationFailed) {
                return Result::OutOfMemory;
            }

            if (configureResult == SignalData::kErrUnsupportedSampleType) {
                return Result::Unsupported;
            }

            return Result::InvalidArgument;
        }

        // Write the convolution result.
        result = temporaryOutput.writeChannel(
            0,
            0,
            convolutionResult
        );

        if (result != Result::Success) {
            return result;
        }

        // Commit only after all operations succeeded.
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
