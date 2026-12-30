#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace Grain {

/**
 * @brief Frequency scales used for frequency-axis mapping.
 */
enum class FrequencyScale : std::uint8_t {
    Linear = 0,
    Logarithmic,
    Mel,
    Bark,
    ERB,
};

/**
 * @brief Maps frequencies to positions on a logarithmic axis.
 *
 * The position may represent pixels, coordinates, or another linear unit.
 */
class FrequencyAxis {
public:
    [[nodiscard]] static auto frequencyToLogPosition(
        double freq,
        double lowFreq,
        double highFreq,
        double lowPos,
        double highPos
    ) noexcept -> double
    {
        if (!std::isfinite(freq) ||
            !std::isfinite(lowFreq) ||
            !std::isfinite(highFreq) ||
            !std::isfinite(lowPos) ||
            !std::isfinite(highPos) ||
            lowFreq <= 0.0 ||
            highFreq <= lowFreq) {
            return lowPos;
        }

        freq = std::clamp(freq, lowFreq, highFreq);

        const double t =
            std::log(freq / lowFreq) /
            std::log(highFreq / lowFreq);

        return lowPos + t * (highPos - lowPos);
    }

    [[nodiscard]] static auto logPositionToFrequency(
        double pos,
        double lowFreq,
        double highFreq,
        double lowPos,
        double highPos
    ) noexcept -> double
    {
        if (!std::isfinite(pos) ||
            !std::isfinite(lowFreq) ||
            !std::isfinite(highFreq) ||
            !std::isfinite(lowPos) ||
            !std::isfinite(highPos) ||
            lowFreq <= 0.0 ||
            highFreq <= lowFreq ||
            lowPos == highPos) {
            return lowFreq;
        }

        pos = std::clamp(pos, std::min(lowPos, highPos), std::max(lowPos, highPos));

        const double t = (pos - lowPos) / (highPos - lowPos);

        return lowFreq * std::pow(highFreq / lowFreq, t);
    }
};

/**
 * @brief A frequency range with conversions between Hz and normalized
 *        positions on linear, logarithmic, Mel, Bark, and ERB-rate scales.
 *
 * Normalized positions are clamped to [0, 1].
 *
 * Invalid ranges passed to setRange() are rejected and leave the previous
 * range unchanged.
 */
class FrequencyRange {
public:
    FrequencyRange() noexcept = default;

    explicit FrequencyRange(float minFreq, float maxFreq) noexcept {
        setRange(minFreq, maxFreq);
    }

    [[nodiscard]] auto setRange(float minFreq, float maxFreq) noexcept -> bool {
        if (!std::isfinite(minFreq) ||
            !std::isfinite(maxFreq) ||
            minFreq <= 0.0f ||
            maxFreq <= minFreq) {
            return false;
        }

        min_freq_ = minFreq;
        max_freq_ = maxFreq;
        freq_span_ = maxFreq - minFreq;
        max_div_min_ = maxFreq / minFreq;
        inv_span_ = 1.0f / freq_span_;

        mel_min_ = hzToMel(min_freq_);
        mel_max_ = hzToMel(max_freq_);
        mel_span_ = mel_max_ - mel_min_;

        bark_min_ = hzToBark(min_freq_);
        bark_max_ = hzToBark(max_freq_);
        bark_span_ = bark_max_ - bark_min_;

        erb_rate_min_ = hzToERBRate(min_freq_);
        erb_rate_max_ = hzToERBRate(max_freq_);
        erb_rate_span_ = erb_rate_max_ - erb_rate_min_;

        return true;
    }

    [[nodiscard]] auto minFrequency() const noexcept -> float {
        return min_freq_;
    }

    [[nodiscard]] auto maxFrequency() const noexcept -> float {
        return max_freq_;
    }

    [[nodiscard]] auto frequencySpan() const noexcept -> float {
        return freq_span_;
    }

    // ---------------------------------------------------------------------
    // Hz -> normalized [0, 1]
    // ---------------------------------------------------------------------

    [[nodiscard]] auto frequencyToLinearNormalized(float freq) const noexcept -> float {
        freq = clampFrequency(freq);
        return (freq - min_freq_) * inv_span_;
    }

    [[nodiscard]] auto frequencyToLogNormalized(float freq) const noexcept -> float {
        freq = clampFrequency(freq);

        return static_cast<float>(
            std::log(static_cast<double>(freq) / min_freq_) /
            std::log(static_cast<double>(max_div_min_))
        );
    }

    [[nodiscard]] auto frequencyToMelNormalized(float freq) const noexcept -> float {
        freq = clampFrequency(freq);

        return (hzToMel(freq) - mel_min_) / mel_span_;
    }

    [[nodiscard]] auto frequencyToBarkNormalized(float freq) const noexcept -> float {
        freq = clampFrequency(freq);

        return (hzToBark(freq) - bark_min_) / bark_span_;
    }

    [[nodiscard]] auto frequencyToERBNormalized(float freq) const noexcept -> float {
        freq = clampFrequency(freq);

        return (hzToERBRate(freq) - erb_rate_min_) / erb_rate_span_;
    }

    [[nodiscard]] auto frequencyToNormalized(
        float freq,
        FrequencyScale scale
    ) const noexcept -> float
    {
        switch (scale) {
        case FrequencyScale::Logarithmic:
            return frequencyToLogNormalized(freq);

        case FrequencyScale::Mel:
            return frequencyToMelNormalized(freq);

        case FrequencyScale::Bark:
            return frequencyToBarkNormalized(freq);

        case FrequencyScale::ERB:
            return frequencyToERBNormalized(freq);

        case FrequencyScale::Linear:
        default:
            return frequencyToLinearNormalized(freq);
        }
    }

    // ---------------------------------------------------------------------
    // Normalized [0, 1] -> Hz
    // ---------------------------------------------------------------------

    [[nodiscard]] auto linearNormalizedToFrequency(float t) const noexcept -> float {
        t = clampNormalized(t);
        return min_freq_ + t * freq_span_;
    }

    [[nodiscard]] auto logNormalizedToFrequency(float t) const noexcept -> float {
        t = clampNormalized(t);

        return static_cast<float>(
            min_freq_ * std::pow(static_cast<double>(max_div_min_), t)
        );
    }

    [[nodiscard]] auto melNormalizedToFrequency(float t) const noexcept -> float {
        t = clampNormalized(t);
        return melToHz(mel_min_ + t * mel_span_);
    }

    [[nodiscard]] auto barkNormalizedToFrequency(float t) const noexcept -> float {
        t = clampNormalized(t);
        return barkToHz(bark_min_ + t * bark_span_);
    }

    [[nodiscard]] auto erbNormalizedToFrequency(float t) const noexcept -> float {
        t = clampNormalized(t);
        return erbRateToHz(erb_rate_min_ + t * erb_rate_span_);
    }

    [[nodiscard]] auto normalizedToFrequency(
        float t,
        FrequencyScale scale
    ) const noexcept -> float
    {
        switch (scale) {
        case FrequencyScale::Logarithmic:
            return logNormalizedToFrequency(t);

        case FrequencyScale::Mel:
            return melNormalizedToFrequency(t);

        case FrequencyScale::Bark:
            return barkNormalizedToFrequency(t);

        case FrequencyScale::ERB:
            return erbNormalizedToFrequency(t);

        case FrequencyScale::Linear:
        default:
            return linearNormalizedToFrequency(t);
        }
    }

    // ---------------------------------------------------------------------
    // Scale -> scale conversions
    //
    // All conversions go through Hz. This avoids implementing every
    // possible pair of scale conversions separately.
    // ---------------------------------------------------------------------

    [[nodiscard]] auto normalizedToNormalized(
        float position,
        FrequencyScale sourceScale,
        FrequencyScale targetScale
    ) const noexcept -> float
    {
        const float frequency = normalizedToFrequency(position, sourceScale);
        return frequencyToNormalized(frequency, targetScale);
    }

    [[nodiscard]] auto linearToLogNormalized(float t) const noexcept -> float {
        return normalizedToNormalized(t, FrequencyScale::Linear, FrequencyScale::Logarithmic);
    }

    [[nodiscard]] auto linearToMelNormalized(float t) const noexcept -> float {
        return normalizedToNormalized(t, FrequencyScale::Linear, FrequencyScale::Mel);
    }

    [[nodiscard]] auto linearToBarkNormalized(float t) const noexcept -> float {
        return normalizedToNormalized(t, FrequencyScale::Linear, FrequencyScale::Bark);
    }

    [[nodiscard]] auto linearToERBNormalized(float t) const noexcept -> float {
        return normalizedToNormalized(t, FrequencyScale::Linear, FrequencyScale::ERB);
    }

    // ---------------------------------------------------------------------
    // Psychoacoustic scale conversions
    // ---------------------------------------------------------------------

    // HTK Mel scale.
    [[nodiscard]] static auto hzToMel(float hz) noexcept -> float {
        hz = std::max(0.0f, hz);
        return 2595.0f * std::log10(1.0f + hz / 700.0f);
    }

    [[nodiscard]] static auto melToHz(float mel) noexcept -> float {
        mel = std::max(0.0f, mel);
        return 700.0f * (std::pow(10.0f, mel / 2595.0f) - 1.0f);
    }

    // Approximation of the Bark scale.
    [[nodiscard]] static auto hzToBark(float hz) noexcept -> float {
        hz = std::max(0.0f, hz);
        return 7.0f * std::asinh(hz / 650.0f);
    }

    [[nodiscard]] static auto barkToHz(float bark) noexcept -> float {
        bark = std::max(0.0f, bark);
        return 650.0f * std::sinh(bark / 7.0f);
    }

    // ERB-rate scale (Glasberg and Moore approximation).
    // This is not ERB bandwidth in Hz.
    [[nodiscard]] static auto hzToERBRate(float hz) noexcept -> float {
        hz = std::max(0.0f, hz);
        return 21.4f * std::log10(1.0f + 0.00437f * hz);
    }

    [[nodiscard]] static auto erbRateToHz(float erbRate) noexcept -> float {
        erbRate = std::max(0.0f, erbRate);
        return (std::pow(10.0f, erbRate / 21.4f) - 1.0f) / 0.00437f;
    }

private:
    [[nodiscard]] auto clampFrequency(float freq) const noexcept -> float {
        if (!std::isfinite(freq)) {
            return min_freq_;
        }

        return std::clamp(freq, min_freq_, max_freq_);
    }

    [[nodiscard]] static auto clampNormalized(float t) noexcept -> float {
        if (!std::isfinite(t)) {
            return 0.0f;
        }

        return std::clamp(t, 0.0f, 1.0f);
    }

    float min_freq_ = 20.0f;
    float max_freq_ = 20000.0f;

    float freq_span_ = 19980.0f;
    float max_div_min_ = 1000.0f;
    float inv_span_ = 1.0f / 19980.0f;

    float mel_min_ = hzToMel(20.0f);
    float mel_max_ = hzToMel(20000.0f);
    float mel_span_ = mel_max_ - mel_min_;

    float bark_min_ = hzToBark(20.0f);
    float bark_max_ = hzToBark(20000.0f);
    float bark_span_ = bark_max_ - bark_min_;

    float erb_rate_min_ = hzToERBRate(20.0f);
    float erb_rate_max_ = hzToERBRate(20000.0f);
    float erb_rate_span_ = erb_rate_max_ - erb_rate_min_;
};

/**
 * @brief A frequency band described by left, centre, and right frequencies.
 *
 * The class can also enumerate geometrically spaced constant-Q bands.
 * Band centres are separated by 1 / bandsPerOctave octaves. Band edges
 * are halfway between neighbouring centres.
 */
class FrequencyBand {
public:
    static constexpr std::int32_t max_band_count = 1000;

    FrequencyBand() = default;

    FrequencyBand(float leftFreq, float centerFreq, float rightFreq) noexcept {
        set(leftFreq, centerFreq, rightFreq);
    }

    [[nodiscard]] auto leftFrequency() const noexcept -> float {
        return left_freq_;
    }

    [[nodiscard]] auto centerFrequency() const noexcept -> float {
        return center_freq_;
    }

    [[nodiscard]] auto rightFrequency() const noexcept -> float {
        return right_freq_;
    }

    [[nodiscard]] auto bandCount() const noexcept -> std::int32_t {
        return band_count_;
    }

    [[nodiscard]] auto bandsPerOctave() const noexcept -> float {
        return bands_per_octave_;
    }

    void set(float leftFreq, float centerFreq, float rightFreq) noexcept {
        if (!std::isfinite(leftFreq) ||
            !std::isfinite(centerFreq) ||
            !std::isfinite(rightFreq)) {
            return;
        }

        if (leftFreq <= 0.0f ||
            centerFreq <= 0.0f ||
            rightFreq <= 0.0f ||
            leftFreq > centerFreq ||
            centerFreq > rightFreq) {
            return;
        }

        left_freq_ = leftFreq;
        center_freq_ = centerFreq;
        right_freq_ = rightFreq;
    }

    /**
     * @brief Configures geometrically spaced band centres.
     *
     * The first centre is startFreq. Subsequent centres are multiplied
     * by 2^(1 / bandsPerOctave), up to endFreq.
     *
     * Invalid parameters result in zero enumerated bands.
     */
    void setupBands(
        float bandsPerOctave,
        float startFreq,
        float endFreq
    ) noexcept
    {
        band_count_ = 0;

        if (!std::isfinite(bandsPerOctave) ||
            !std::isfinite(startFreq) ||
            !std::isfinite(endFreq) ||
            bandsPerOctave <= 0.0f ||
            startFreq <= 0.0f ||
            endFreq <= 0.0f) {
            return;
        }

        bands_per_octave_ = std::clamp(bandsPerOctave, 0.01f, 1000.0f);
        band_start_freq_ = std::clamp(startFreq, 0.01f, 20000.0f);
        band_end_freq_ = std::clamp(endFreq, 0.01f, 20000.0f);

        if (band_start_freq_ > band_end_freq_) {
            std::swap(band_start_freq_, band_end_freq_);
        }

        const double ratio = std::pow(
            2.0,
            1.0 / static_cast<double>(bands_per_octave_)
        );

        double frequency = band_start_freq_;

        while (band_count_ < max_band_count &&
               frequency <= static_cast<double>(band_end_freq_) * (1.0 + 1.0e-7)) {
            ++band_count_;
            frequency *= ratio;
        }
    }

    /**
     * @brief Selects an enumerated band by index.
     *
     * Returns false if the index is outside the configured band range.
     */
    [[nodiscard]] auto selectBand(std::int32_t index) noexcept -> bool {
        if (index < 0 || index >= band_count_) {
            return false;
        }

        const double step_ratio = std::pow(
            2.0,
            1.0 / static_cast<double>(bands_per_octave_)
        );

        const double half_step_ratio = std::sqrt(step_ratio);

        const double center = static_cast<double>(band_start_freq_) *
            std::pow(step_ratio, static_cast<double>(index));

        center_freq_ = static_cast<float>(center);
        left_freq_ = static_cast<float>(center / half_step_ratio);
        right_freq_ = static_cast<float>(center * half_step_ratio);

        return true;
    }

    /**
     * @brief Changes the band density and recalculates the band count.
     */
    void setBandsPerOctave(float bandsPerOctave) noexcept {
        setupBands(bandsPerOctave, band_start_freq_, band_end_freq_);
    }

    /**
     * @brief Sets the centre frequency and derives the band edges.
     *
     * octaveRange is the half-width in octaves. For example, 0.5 means
     * that the edges are half an octave below and above the centre.
     */
    void setCenterFrequency(float centerFreq, float octaveRange) noexcept {
        if (!std::isfinite(centerFreq) ||
            !std::isfinite(octaveRange) ||
            centerFreq <= 0.0f ||
            octaveRange <= 0.0f) {
            return;
        }

        centerFreq = std::clamp(centerFreq, 0.01f, 20000.0f);
        octaveRange = std::clamp(octaveRange, 0.01f, 10.0f);

        const double ratio = std::pow(2.0, static_cast<double>(octaveRange));

        center_freq_ = centerFreq;
        left_freq_ = static_cast<float>(centerFreq / ratio);
        right_freq_ = static_cast<float>(centerFreq * ratio);
    }

private:
    float bands_per_octave_ = 2.0f;
    std::int32_t band_count_ = 0;

    float band_start_freq_ = 20.0f;
    float band_end_freq_ = 20000.0f;

    float left_freq_ = 100.0f;
    float center_freq_ = 1000.0f;
    float right_freq_ = 5000.0f;
};

} // namespace Grain