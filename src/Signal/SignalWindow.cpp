
#include <grain/Signal/SignalWindow.hpp>

#include <algorithm>
#include <new>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Grain {

auto SignalWindow::apply(
    const Signal& input,
    int32_t channelIndex,
    int64_t startSampleIndex,
    int64_t sampleCount,
    Signal& output,
    const SignalWindowConfiguration& configuration
) noexcept -> Result
{
    if (!input.isConfigured() || !input.hasData()) {
        return Result::NotInitialized;
    }

    if (channelIndex < 0 || channelIndex >= input.channelCount() ||
        startSampleIndex < 0 || sampleCount < 2 ||
        sampleCount > static_cast<int64_t>(INT32_MAX)) {
        return Result::InvalidArgument;
    }

    if (startSampleIndex > input.sampleCount() ||
        sampleCount > input.sampleCount() - startSampleIndex) {
        return Result::InvalidArgument;
    }

    try {
        const int32_t windowSize = static_cast<int32_t>(sampleCount);

        std::vector<float> samples(static_cast<std::size_t>(windowSize));
        std::vector<float> coefficients(static_cast<std::size_t>(windowSize));

        Result result = input.readChannel(
            channelIndex,
            startSampleIndex,
            samples
        );

        if (result != Result::Success) {
            return result;
        }

        result = DSPWindow::window(
            windowSize,
            configuration.window_type,
            configuration.alpha,
            configuration.beta,
            configuration.unity_gain,
            coefficients.data()
        );

        if (result != Result::Success) {
            return result;
        }

        for (std::size_t index = 0; index < samples.size(); ++index) {
            samples[index] *= coefficients[index];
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
            samples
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
