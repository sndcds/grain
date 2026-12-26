#pragma once


#include <grain/Signal/SignalData.hpp>
#include <grain/Signal/SignalRegion.hpp>
#include <grain/Core/Result.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace Grain {

class Signal {

public:
    Signal() = default;
    ~Signal() = default;

    Signal(const Signal&) = delete;
    auto operator = (const Signal&) -> Signal& = delete;

    Signal(Signal&&) noexcept = default;
    auto operator = (Signal&&) noexcept -> Signal& = default;


    //--------------------------------------------------------------------------
    //  Configuration.
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto configure(
        int32_t channel_count,
        int32_t sample_rate,
        int64_t sample_count,
        SignalSampleType sample_type
    ) -> int32_t {
        const int32_t result
            = data_.configure(channel_count, sample_rate, sample_count, sample_type);
        if (result == SignalData::kErrNone) {
            regions_.clear();
        }
        return result;
    }

    [[nodiscard]]
    auto growIfNeeded(int64_t sample_count) -> int32_t {
        return data_.growIfNeeded(sample_count);
    }

    void clear() {
        data_.clear();
    }

    void free() {
        data_.free();
        regions_.clear();
    }


    //--------------------------------------------------------------------------
    //  Configuration information.
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto sampleType() const noexcept -> SignalSampleType {
        return data_.sampleType();
    }

    [[nodiscard]]
    auto sampleRate() const noexcept -> int32_t {
        return data_.sampleRate();
    }

    [[nodiscard]]
    auto channelCount() const noexcept -> int32_t {
        return data_.channelCount();
    }

    [[nodiscard]]
    auto sampleCount() const noexcept -> int64_t {
        return data_.sampleCount();
    }

    [[nodiscard]]
    auto lastSampleIndex() const noexcept -> int64_t {
        return data_.lastSampleIndex();
    }

    [[nodiscard]]
    auto allChannelSampleCount() const noexcept -> int64_t {
        return data_.allChannelSampleCount();
    }

    [[nodiscard]]
    auto bitsPerSample() const noexcept -> int32_t {
        return data_.bitsPerSample();
    }

    [[nodiscard]]
    auto bytesPerSample() const noexcept -> int32_t {
        return data_.bytesPerSample();
    }

    [[nodiscard]]
    auto dataSize() const noexcept -> std::size_t {
        return data_.dataSize();
    }


    //--------------------------------------------------------------------------
    //  Information.
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto hasData() const noexcept -> bool {
        return data_.hasData();
    }

    [[nodiscard]]
    auto isConfigured() const noexcept -> bool {
        return data_.isConfigured();
    }

    [[nodiscard]]
    auto isIntegerType() const noexcept -> bool {
        return data_.isIntegerType();
    }

    [[nodiscard]]
    auto isFloatingPointType() const noexcept -> bool {
        return data_.isFloatingPointType();
    }

    [[nodiscard]]
    auto isInt8Type() const noexcept -> bool {
        return data_.isInt8Type();
    }

    [[nodiscard]]
    auto isInt16Type() const noexcept -> bool {
        return data_.isInt16Type();
    }

    [[nodiscard]]
    auto isInt32Type() const noexcept -> bool {
        return data_.isInt32Type();
    }

    [[nodiscard]]
    auto isFloatType() const noexcept -> bool {
        return data_.isFloatType();
    }

    [[nodiscard]]
    auto isMono() const noexcept -> bool {
        return data_.isMono();
    }

    [[nodiscard]]
    auto isStereo() const noexcept -> bool {
        return data_.isStereo();
    }

    [[nodiscard]]
    auto isQuadra() const noexcept -> bool {
        return data_.isQuadra();
    }

    [[nodiscard]]
    auto hasChannel(int32_t channel) const noexcept -> bool {
        return data_.hasChannel(channel);
    }

    [[nodiscard]]
    auto hasChannelAndData(int32_t channel) const noexcept -> bool {
        return data_.hasChannelAndData(channel);
    }

    [[nodiscard]]
    auto hasSampleAtChannel(
        int32_t channel,
        int64_t index
    ) const noexcept -> bool {
        return data_.hasSampleAtChannel(channel, index);
    }


    //--------------------------------------------------------------------------
    //  Sample storage access.
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto dataPtr() const noexcept -> const void* {
        return data_.dataPtr();
    }

    [[nodiscard]]
    auto mutDataPtr() noexcept -> void* {
        return data_.mutDataPtr();
    }

    [[nodiscard]]
    auto dataPtr(
        int32_t channel,
        int64_t index = 0
    ) const -> const void* {
        return data_.dataPtr(channel, index);
    }

    [[nodiscard]]
    auto mutDataPtr(
        int32_t channel,
        int64_t index = 0
    ) -> void* {
        return data_.mutDataPtr(channel, index);
    }


    //--------------------------------------------------------------------------
    //  Typed sample access.
    //--------------------------------------------------------------------------

    [[nodiscard]]
    auto readInt8(
        int32_t channel,
        int64_t index
    ) const -> int8_t {
        return data_.readInt8(channel, index);
    }

    [[nodiscard]]
    auto readInt16(
        int32_t channel,
        int64_t index
    ) const -> int16_t {
        return data_.readInt16(channel, index);
    }

    [[nodiscard]]
    auto readInt32(
        int32_t channel,
        int64_t index
    ) const -> int32_t {
        return data_.readInt32(channel, index);
    }

    [[nodiscard]]
    auto readFloat(
        int32_t channel,
        int64_t index
    ) const -> float {
        return data_.readFloat(channel, index);
    }

    [[nodiscard]]
    auto readDouble(
        int32_t channel,
        int64_t index
    ) const -> double {
        return data_.readDouble(channel, index);
    }

    void writeInt8(
        int32_t channel,
        int64_t index,
        int8_t value
    ) {
        data_.writeInt8(channel, index, value);
    }

    void writeInt16(
        int32_t channel,
        int64_t index,
        int16_t value
    ) {
        data_.writeInt16(channel, index, value);
    }

    void writeInt32(
        int32_t channel,
        int64_t index,
        int32_t value
    ) {
        data_.writeInt32(channel, index, value);
    }

    void writeFloat(
        int32_t channel,
        int64_t index,
        float value
    ) {
        data_.writeFloat(channel, index, value);
    }

    void writeDouble(
        int32_t channel,
        int64_t index,
        double value
    ) {
        data_.writeDouble(channel, index, value);
    }


    //--------------------------------------------------------------------------
    //  Channel access.
    //--------------------------------------------------------------------------

    /**
     * Copies a range of samples from a channel into a contiguous buffer.
     *
     * The output buffer determines the number of samples to read.
     * Integer PCM samples are normalized to the range [-1.0, 1.0).
     * Float32 samples are copied without scaling.
     *
     * The output buffer must not overlap the Signal's internal storage.
     */
    [[nodiscard]]
    auto readChannel(
        int32_t channelIndex,
        int64_t startSampleIndex,
        std::span<float> output
    ) const noexcept -> Result;

    /**
     * Copies samples from a contiguous buffer into a channel.
     *
     * The input buffer determines the number of samples to write.
     * Integer PCM samples are scaled from the normalized float range,
     * rounded and clipped to the destination format.
     * Float32 samples are copied without scaling.
     *
     * NaN values are rejected when writing to integer formats.
     * The input buffer must not overlap the Signal's internal storage.
     */
    [[nodiscard]]
    auto writeChannel(
        int32_t channelIndex,
        int64_t startSampleIndex,
        std::span<const float> input
    ) noexcept -> Result;

    //--------------------------------------------------------------------------
    //  Regions.
    //--------------------------------------------------------------------------

    // Regions have stable addresses until they are removed, cleared, or their Signal is destroyed.
    // Invalid, unconfigured, and out-of-bounds ranges return nullptr.
    [[nodiscard]] auto addRegion(std::string name, SignalSampleRange range) -> SignalRegion*;

    [[nodiscard]] auto addRegion(std::string name, int64_t left, int64_t right) -> SignalRegion* {
        return addRegion(std::move(name), SignalSampleRange{left, right});
    }

    [[nodiscard]] auto removeRegion(const SignalRegion* region) noexcept -> bool;
    [[nodiscard]] auto removeRegionAt(std::size_t index) noexcept -> bool;
    void clearRegions() noexcept;

    [[nodiscard]] auto regionCount() const noexcept -> std::size_t {
        return regions_.size();
    }

    [[nodiscard]] auto regionAt(std::size_t index) noexcept -> SignalRegion* {
        return index < regions_.size() ? regions_[index].get() : nullptr;
    }

    [[nodiscard]] auto regionAt(std::size_t index) const noexcept -> const SignalRegion* {
        return index < regions_.size() ? regions_[index].get() : nullptr;
    }

    [[nodiscard]] auto ownsRegion(const SignalRegion* region) const noexcept -> bool;

private:
    SignalData data_;
    std::vector<std::unique_ptr<SignalRegion>> regions_;
};

} // namespace Grain
