#pragma once

#include <grain/Synth/Wave.hpp>

#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>
#include <algorithm>

namespace Grain::Synth {

struct WaveFrequencyEntry {
    Wave wave_;
    double maximum_frequency_ = 0.0;
};

struct WaveFrequencySelection {
    const Wave* lower_wave_ = nullptr;
    const Wave* upper_wave_ = nullptr;
    double interpolation_ = 0.0;
};

class WaveFrequencySet {
public:
    auto size() const -> std::size_t {
        return waves_.size();
    }

    auto empty() const -> bool {
        return waves_.empty();
    }

    auto clear() -> void {
        waves_.clear();
    }

    auto addWave(Wave wave, double maximum_frequency) -> bool {
        if (wave.empty() ||
            !std::isfinite(maximum_frequency) ||
            maximum_frequency <= 0.0) {
            return false;
        }

        for (const WaveFrequencyEntry& entry : waves_) {
            if (entry.maximum_frequency_ == maximum_frequency) {
                return false;
            }
        }

        waves_.push_back({
            std::move(wave),
            maximum_frequency
        });

        return true;
    }

    auto waveAt(std::size_t index) -> Wave* {
        if (index >= waves_.size()) {
            return nullptr;
        }

        return &waves_[index].wave_;
    }

    auto waveAt(std::size_t index) const -> const Wave* {
        if (index >= waves_.size()) {
            return nullptr;
        }

        return &waves_[index].wave_;
    }

    auto maximumFrequencyAt(std::size_t index) const -> double {
        if (index >= waves_.size()) {
            return 0.0;
        }

        return waves_[index].maximum_frequency_;
    }

    auto lowestMaximumFrequency() const -> double {
        if (waves_.empty()) {
            return 0.0;
        }

        double result = waves_.front().maximum_frequency_;

        for (const WaveFrequencyEntry& entry : waves_) {
            if (entry.maximum_frequency_ < result) {
                result = entry.maximum_frequency_;
            }
        }

        return result;
    }

    auto highestMaximumFrequency() const -> double {
        if (waves_.empty()) {
            return 0.0;
        }

        double result = waves_.front().maximum_frequency_;

        for (const WaveFrequencyEntry& entry : waves_) {
            if (entry.maximum_frequency_ > result) {
                result = entry.maximum_frequency_;
            }
        }

        return result;
    }

    auto supportsFrequency(double frequency) const -> bool {
        return !waves_.empty() &&
            std::isfinite(frequency) &&
            frequency > 0.0 &&
            frequency <= highestMaximumFrequency();
    }

    auto selectWaves(double frequency) const -> WaveFrequencySelection {
        if (!supportsFrequency(frequency)) {
            return {};
        }

        const WaveFrequencyEntry* lower_entry = nullptr;
        const WaveFrequencyEntry* upper_entry = nullptr;

        for (const WaveFrequencyEntry& entry : waves_) {
            if (entry.maximum_frequency_ <= frequency &&
                (lower_entry == nullptr ||
                 entry.maximum_frequency_ > lower_entry->maximum_frequency_)) {
                lower_entry = &entry;
            }

            if (entry.maximum_frequency_ >= frequency &&
                (upper_entry == nullptr ||
                 entry.maximum_frequency_ < upper_entry->maximum_frequency_)) {
                upper_entry = &entry;
            }
        }

        if (lower_entry == nullptr) {
            upper_entry = nullptr;

            for (const WaveFrequencyEntry& entry : waves_) {
                if (upper_entry == nullptr ||
                    entry.maximum_frequency_ < upper_entry->maximum_frequency_) {
                    upper_entry = &entry;
                }
            }

            return {
                &upper_entry->wave_,
                &upper_entry->wave_,
                0.0
            };
        }

        if (upper_entry == nullptr) {
            return {
                &lower_entry->wave_,
                &lower_entry->wave_,
                0.0
            };
        }

        if (lower_entry == upper_entry) {
            return {
                &lower_entry->wave_,
                &upper_entry->wave_,
                0.0
            };
        }

        const double interpolation =
            std::log(frequency / lower_entry->maximum_frequency_) /
            std::log(
                upper_entry->maximum_frequency_ /
                lower_entry->maximum_frequency_
            );

        return {
            &lower_entry->wave_,
            &upper_entry->wave_,
            interpolation
        };
    }

    auto sampleAt(double phase, double frequency) const -> float {
        return sampleAt(phase, selectWaves(frequency));
    }

    auto sampleAt(
        double phase,
        const WaveFrequencySelection& selection
    ) const -> float {
        if (selection.lower_wave_ == nullptr ||
            selection.upper_wave_ == nullptr
        ) {
            return 0.0f;
        }

        const float lower_sample = selection.lower_wave_->sampleAt(phase);

        if (selection.lower_wave_ == selection.upper_wave_) {
            return lower_sample;
        }

        const float upper_sample = selection.upper_wave_->sampleAt(phase);

        return static_cast<float>(
            lower_sample * (1.0 - selection.interpolation_) +
            upper_sample * selection.interpolation_
        );
    }

    auto waves() const -> const std::vector<WaveFrequencyEntry>& {
        return waves_;
    }


private:
    std::vector<WaveFrequencyEntry> waves_;
};

} // namespace Grain::Synth