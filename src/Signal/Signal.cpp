
#include <grain/Signal/Signal.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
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
        std::cmp_greater(output.size(), sampleCount() - startSampleIndex)) {
        return Result::InvalidArgument;
    }

    for (std::size_t i = 0; i < output.size(); ++i) {
        const int64_t sampleIndex =
            startSampleIndex + static_cast<int64_t>(i);

        switch (sampleType()) {
            case SignalSampleType::Int8:
                output[i] =
                    static_cast<float>(readInt8(channelIndex, sampleIndex)) / 128.0f;
                break;

            case SignalSampleType::Int16:
                output[i] =
                    static_cast<float>(readInt16(channelIndex, sampleIndex)) / 32768.0f;
                break;

            case SignalSampleType::Int32:
                output[i] =
                    static_cast<float>(
                        static_cast<double>(readInt32(channelIndex, sampleIndex)) /
                        2147483648.0
                    );
                break;

            case SignalSampleType::Float32:
                output[i] = readFloat(channelIndex, sampleIndex);
                break;

            default:
                return Result::Unsupported;
        }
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
        std::cmp_greater(input.size(), sampleCount() - startSampleIndex)) {
        return Result::InvalidArgument;
    }

    const SignalSampleType type = sampleType();

    if (type == SignalSampleType::Undefined) {
        return Result::Unsupported;
    }

    // Reject NaN before writing anything to integer storage.
    if (type != SignalSampleType::Float32) {
        for (const float sample : input) {
            if (std::isnan(sample)) {
                return Result::InvalidArgument;
            }
        }
    }

    for (std::size_t i = 0; i < input.size(); ++i) {
        const int64_t sampleIndex =
            startSampleIndex + static_cast<int64_t>(i);

        const long double sample = static_cast<long double>(input[i]);

        switch (type) {
            case SignalSampleType::Int8: {
                const long double scaled = std::round(sample * 128.0L);
                const long double clipped = std::clamp(
                    scaled,
                    static_cast<long double>(std::numeric_limits<int8_t>::lowest()),
                    static_cast<long double>(std::numeric_limits<int8_t>::max())
                );

                writeInt8(
                    channelIndex,
                    sampleIndex,
                    static_cast<int8_t>(clipped)
                );
                break;
            }

            case SignalSampleType::Int16: {
                const long double scaled = std::round(sample * 32768.0L);
                const long double clipped = std::clamp(
                    scaled,
                    static_cast<long double>(std::numeric_limits<int16_t>::lowest()),
                    static_cast<long double>(std::numeric_limits<int16_t>::max())
                );

                writeInt16(
                    channelIndex,
                    sampleIndex,
                    static_cast<int16_t>(clipped)
                );
                break;
            }

            case SignalSampleType::Int32: {
                const long double scaled = std::round(sample * 2147483648.0L);
                const long double clipped = std::clamp(
                    scaled,
                    static_cast<long double>(std::numeric_limits<int32_t>::lowest()),
                    static_cast<long double>(std::numeric_limits<int32_t>::max())
                );

                writeInt32(
                    channelIndex,
                    sampleIndex,
                    static_cast<int32_t>(clipped)
                );
                break;
            }

            case SignalSampleType::Float32:
                writeFloat(channelIndex, sampleIndex, input[i]);
                break;

            default:
                return Result::Unsupported;
        }
    }

    return Result::Success;
}

auto Signal::addRegion(std::string name, SignalSampleRange range) -> SignalRegion* {
    if (!hasData() || !range.isValid() || range.right >= sampleCount()) {
        return nullptr;
    }

    auto region = std::make_unique<SignalRegion>(std::move(name), range);
    SignalRegion* result = region.get();
    regions_.push_back(std::move(region));
    return result;
}

auto Signal::removeRegion(const SignalRegion* region) noexcept -> bool {
    const auto iterator
        = std::find_if(regions_.begin(), regions_.end(), [region](const auto& candidate) {
              return candidate.get() == region;
          });
    if (iterator == regions_.end()) {
        return false;
    }

    regions_.erase(iterator);
    return true;
}

auto Signal::removeRegionAt(std::size_t index) noexcept -> bool {
    return removeRegion(regionAt(index));
}

void Signal::clearRegions() noexcept {
    regions_.clear();
}

auto Signal::ownsRegion(const SignalRegion* region) const noexcept -> bool {
    if (region == nullptr) {
        return false;
    }

    return std::any_of(regions_.begin(), regions_.end(), [region](const auto& candidate) {
        return candidate.get() == region;
    });
}

} // namespace Grain
