
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>
#include <numbers>

namespace Grain::Synth {

enum class WaveformType {
    Sine,
    Triangle,
    Saw,
    Square,
    Pulse,
    RectifiedSine,
    AbsoluteSine,
    AlternatingSine,
    CamelSine,
    Nucleus,
    Fibonacci
};


class WaveTable {
public:
    explicit WaveTable(std::size_t sample_count = 0)
        : samples_(sample_count, 0.0f) {
    }

    auto size() const -> std::size_t {
        return samples_.size();
    }

    auto empty() const -> bool {
        return samples_.empty();
    }

    auto clear() -> void {
        std::fill(samples_.begin(), samples_.end(), 0.0f);
    }

    auto setSample(std::size_t index, float value) -> bool {
        if (index >= samples_.size()) {
            return false;
        }

        samples_[index] = value;
        return true;
    }

    auto sampleAt(double phase) const -> float {
        if (samples_.empty() || !std::isfinite(phase)) {
            return 0.0f;
        }

        double wrapped_phase = phase - std::floor(phase);
        double sample_position = wrapped_phase * samples_.size();

        std::size_t sample_index_0 =
            static_cast<std::size_t>(sample_position);
        std::size_t sample_index_1 = sample_index_0 + 1;

        if (sample_index_1 >= samples_.size()) {
            sample_index_1 = 0;
        }

        double interpolation = sample_position - sample_index_0;

        return static_cast<float>(
            samples_[sample_index_0] * (1.0 - interpolation) +
            samples_[sample_index_1] * interpolation
        );
    }

    auto generate(WaveformType type) -> bool {
        switch (type) {
        case WaveformType::Sine:
            generateSine();
            return true;

        case WaveformType::Triangle:
            generateTriangle();
            return true;

        case WaveformType::Saw:
            generateSaw();
            return true;

        case WaveformType::Square:
            generateSquare();
            return true;

        case WaveformType::Pulse:
            return generatePulse(0.5);

        case WaveformType::RectifiedSine:
            generateRectifiedSine();
            return true;

        case WaveformType::AbsoluteSine:
            generateAbsoluteSine();
            return true;

        case WaveformType::AlternatingSine:
            generateAlternatingSine();
            return true;

        case WaveformType::CamelSine:
            generateCamelSine();
            return true;

        case WaveformType::Nucleus:
            generateNucleus();
            return true;

        case WaveformType::Fibonacci:
            generateFibonacci();
            return true;
        }

        return false;
    }

    auto generate(WaveformType type, double pulse_width) -> bool {
        if (type == WaveformType::Pulse) {
            return generatePulse(pulse_width);
        }

        return generate(type);
    }

    auto generateSine() -> void {
        if (samples_.empty()) {
            return;
        }

        const double sample_count = static_cast<double>(samples_.size());

        for (std::size_t index = 0; index < samples_.size(); ++index) {
            const double phase =
                static_cast<double>(index) / sample_count;

            samples_[index] = static_cast<float>(
                std::sin(2.0 * std::numbers::pi_v<double> * phase)
            );
        }
    }

    auto generateTriangle() -> void {
        if (samples_.empty()) {
            return;
        }

        const double sample_count = static_cast<double>(samples_.size());

        for (std::size_t index = 0; index < samples_.size(); ++index) {
            const double phase = static_cast<double>(index) / sample_count;

            samples_[index] = static_cast<float>(
                1.0 - 4.0 * std::abs(phase - 0.5)
            );
        }
    }

    auto generateSaw() -> void {
        if (samples_.empty()) {
            return;
        }

        const double sample_count = static_cast<double>(samples_.size());

        for (std::size_t index = 0; index < samples_.size(); ++index) {
            const double phase = static_cast<double>(index) / sample_count;

            samples_[index] = static_cast<float>(2.0 * phase - 1.0);
        }
    }

    auto generateSquare() -> void {
        if (samples_.empty()) {
            return;
        }

        const double sample_count = static_cast<double>(samples_.size());

        for (std::size_t index = 0; index < samples_.size(); ++index) {
            const double phase = static_cast<double>(index) / sample_count;

            samples_[index] = phase < 0.5 ? 1.0f : -1.0f;
        }
    }


    auto generatePulse(double pulse_width) -> bool {
        if (samples_.empty() ||
            !std::isfinite(pulse_width) ||
            pulse_width <= 0.0 ||
            pulse_width >= 1.0) {
            return false;
            }

        const double sample_count = static_cast<double>(samples_.size());

        for (std::size_t index = 0; index < samples_.size(); ++index) {
            const double phase = static_cast<double>(index) / sample_count;

            samples_[index] = phase < pulse_width ? 1.0f : -1.0f;
        }

        return true;
    }

    auto generateRectifiedSine() -> void {
        if (samples_.empty()) {
            return;
        }

        const double sample_count = static_cast<double>(samples_.size());

        for (std::size_t index = 0; index < samples_.size(); ++index) {
            const double phase = static_cast<double>(index) / sample_count;
            const double value = std::sin(2.0 * std::numbers::pi_v<double> * phase);

            samples_[index] = static_cast<float>(std::max(0.0, value));
        }
    }

    auto generateAbsoluteSine() -> void {
        if (samples_.empty()) {
            return;
        }

        const double sample_count = static_cast<double>(samples_.size());

        for (std::size_t index = 0; index < samples_.size(); ++index) {
            const double phase = static_cast<double>(index) / sample_count;
            const double value = std::sin(2.0 * std::numbers::pi_v<double> * phase);

            samples_[index] = static_cast<float>(std::abs(value));
        }
    }

    auto generateAlternatingSine() -> void {
        if (samples_.empty()) {
            return;
        }

        const double sample_count = static_cast<double>(samples_.size());

        for (std::size_t index = 0; index < samples_.size(); ++index) {
            const double phase = static_cast<double>(index) / sample_count;
            const double value = std::sin(2.0 * std::numbers::pi_v<double> * phase);

            samples_[index] = static_cast<float>(
                phase < 0.5 ? std::abs(value) : -std::abs(value)
            );
        }
    }

    auto generateCamelSine() -> void {
        if (samples_.empty()) {
            return;
        }

        const double sample_count = static_cast<double>(samples_.size());

        for (std::size_t index = 0; index < samples_.size(); ++index) {
            const double phase = static_cast<double>(index) / sample_count;
            const double value = std::sin(2.0 * std::numbers::pi_v<double> * phase);

            samples_[index] = static_cast<float>(
                std::copysign(std::pow(std::abs(value), 0.5), value)
            );
        }
    }

    auto generateNucleus() -> void {
        if (samples_.empty()) {
            return;
        }

        const double sample_count = static_cast<double>(samples_.size());

        for (std::size_t index = 0; index < samples_.size(); ++index) {
            const double phase = static_cast<double>(index) / sample_count;
            const double value = std::sin(2.0 * std::numbers::pi_v<double> * phase);

            samples_[index] = static_cast<float>(std::copysign(
                std::pow(std::abs(value), 3.0),
                value
            ));
        }
    }

    auto generateFibonacci() -> void {
        if (samples_.empty()) {
            return;
        }

        constexpr std::size_t harmonic_count = 8;
        constexpr double golden_ratio = 1.6180339887498948482;

        double amplitude_sum = 0.0;

        for (std::size_t harmonic = 1; harmonic <= harmonic_count; ++harmonic) {
            amplitude_sum += 1.0 / std::pow(golden_ratio, static_cast<double>(harmonic));
        }

        const double sample_count = static_cast<double>(samples_.size());

        for (std::size_t index = 0; index < samples_.size(); ++index) {
            const double phase = static_cast<double>(index) / sample_count;
            double value = 0.0;

            for (std::size_t harmonic = 1; harmonic <= harmonic_count; ++harmonic) {
                const double amplitude =
                    1.0 / std::pow(golden_ratio, static_cast<double>(harmonic));

                value += amplitude * std::sin(
                    2.0 * std::numbers::pi_v<double> *
                    static_cast<double>(harmonic) * phase
                );
            }

            samples_[index] = static_cast<float>(value / amplitude_sum);
        }
    }

    auto applyPower(double exponent) -> bool {
        if (!std::isfinite(exponent) || exponent <= 0.0) {
            return false;
        }

        for (float& sample : samples_) {
            sample = static_cast<float>(
                std::copysign(std::pow(std::abs(sample), exponent), sample)
            );
        }

        return true;
    }

    auto invert() -> void {
        for (float& sample : samples_) {
            sample = -sample;
        }
    }

    auto reverse() -> void {
        std::reverse(samples_.begin(), samples_.end());
    }

    auto rotate(std::size_t offset) -> void {
        if (samples_.empty()) {
            return;
        }

        offset %= samples_.size();

        std::rotate(
            samples_.begin(),
            samples_.begin() + offset,
            samples_.end()
        );
    }

    auto offset(float amount) -> void {
        for (float& sample : samples_) {
            sample += amount;
        }
    }

    auto normalize() -> void {
        float maximum = 0.0f;

        for (float sample : samples_) {
            maximum = std::max(maximum, std::abs(sample));
        }

        if (maximum == 0.0f) {
            return;
        }

        const float scale = 1.0f / maximum;

        for (float& sample : samples_) {
            sample *= scale;
        }
    }

    auto normalizeTo(float target_amplitude) -> bool {
        if (!std::isfinite(target_amplitude) || target_amplitude < 0.0f) {
            return false;
        }

        const float maximum = peakAmplitude();

        if (maximum == 0.0f) {
            return target_amplitude == 0.0f;
        }

        scale(target_amplitude / maximum);

        return true;
    }

    auto scale(float amount) -> void {
        for (float& sample : samples_) {
            sample *= amount;
        }
    }

    auto removeDC() -> void {
        offset(-mean());
    }

    auto peakAmplitude() const -> float {
        float maximum = 0.0f;

        for (float sample : samples_) {
            maximum = std::max(maximum, std::abs(sample));
        }

        return maximum;
    }

    auto mean() const -> float {
        if (samples_.empty()) {
            return 0.0f;
        }

        double sum = 0.0;

        for (float sample : samples_) {
            sum += sample;
        }

        return static_cast<float>(sum / static_cast<double>(samples_.size()));
    }

    auto isSilent() const -> bool {
        return peakAmplitude() == 0.0f;
    }

    auto isValid() const -> bool {
        return !samples_.empty() &&
            std::all_of(
                samples_.begin(),
                samples_.end(),
                [](float sample) {
                    return std::isfinite(sample);
                }
            );
    }

private:
    std::vector<float> samples_;
};

} // namespace Grain::Synth
