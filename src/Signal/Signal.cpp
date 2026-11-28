
#include <grain/Signal/Signal.hpp>

#include <utility>


namespace Grain {

auto Signal::readChannel(
    int32_t channelIndex,
    int64_t startSampleIndex,
    std::span<float> output
) const noexcept -> Result {

    if (!isConfigured() || !hasData()) {
        return Result::NotInitialized;
    }

    if (!hasChannel(channelIndex) ||
        startSampleIndex < 0 ||
        startSampleIndex > sampleCount() ||
        std::cmp_greater(
            output.size(),
            sampleCount() - startSampleIndex
        )) {
        return Result::InvalidArgument;
        }

    for (std::size_t i = 0; i < output.size(); ++i) {
        const int64_t sampleIndex =
            startSampleIndex + static_cast<int64_t>(i);

        output[i] = readFloat(channelIndex, sampleIndex);
    }

    return Result::Success;
}


auto Signal::writeChannel(
    int32_t channelIndex,
    int64_t startSampleIndex,
    std::span<const float> input
) noexcept -> Result {

    if (!isConfigured() || !hasData()) {
        return Result::NotInitialized;
    }

    if (!hasChannel(channelIndex) ||
        startSampleIndex < 0 ||
        startSampleIndex > sampleCount() ||
        std::cmp_greater(
            input.size(),
            sampleCount() - startSampleIndex
        )) {
        return Result::InvalidArgument;
        }

    for (std::size_t i = 0; i < input.size(); ++i) {
        const int64_t sampleIndex =
            startSampleIndex + static_cast<int64_t>(i);

        writeFloat(channelIndex, sampleIndex, input[i]);
    }

    return Result::Success;
}

} // namespace Grain
