
#include <grain/Signal/SignalFilter.hpp>

#include <new>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Grain {

auto SignalFilter::apply(
    const Signal& input,
    int32_t channelIndex,
    int64_t startSampleIndex,
    int64_t sampleCount,
    DSP::Filter& filter,
    Signal& output
) noexcept -> Result
{
    if (!input.isConfigured() || !input.hasData()) {
        return Result::NotInitialized;
    }

    if (channelIndex < 0 || channelIndex >= input.channelCount() ||
        startSampleIndex < 0 || sampleCount <= 0) {
        return Result::InvalidArgument;
    }

    if (startSampleIndex > input.sampleCount() ||
        sampleCount > input.sampleCount() - startSampleIndex) {
        return Result::InvalidArgument;
    }

    try {
        const std::size_t count = static_cast<std::size_t>(sampleCount);

        std::vector<float> samples(count);
        std::vector<float> processed(count);

        Result result = input.readChannel(
            channelIndex,
            startSampleIndex,
            samples
        );

        if (result != Result::Success) {
            return result;
        }

        result = filter.process(samples, processed);

        if (result != Result::Success) {
            return result;
        }

        Signal temporaryOutput;

        const int32_t configureResult = temporaryOutput.configure(
            1,
            input.sampleRate(),
            sampleCount,
            SignalSampleType::Float32
        );

        if (configureResult != 0) {
            return Result::Error;
        }

        result = temporaryOutput.writeChannel(
            0,
            0,
            processed
        );

        if (result != Result::Success) {
            return result;
        }

        output = std::move(temporaryOutput);
        return Result::Success;
    }
    catch (const std::bad_alloc&) {
        return Result::OutOfMemory;
    }
    catch (const std::length_error&) {
        return Result::OutOfMemory;
    }
    catch (...) {
        return Result::Error;
    }
}

} // namespace Grain
