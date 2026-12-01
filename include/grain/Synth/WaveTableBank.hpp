
#pragma once

#include <grain/Synth/WaveTable.hpp>

#include <cstddef>
#include <utility>
#include <vector>
#include <cmath>
#include <algorithm>

namespace Grain::Synth {

struct WaveTableEntry {
    WaveTable wave_table_;
    double base_frequency_ = 0.0;
};


struct WaveTableSelection {
    const WaveTable* lower_table_ = nullptr;
    const WaveTable* upper_table_ = nullptr;
    double interpolation_ = 0.0;
};


class WaveTableBank {
public:
    auto size() const -> std::size_t {
        return tables_.size();
    }

    auto empty() const -> bool {
        return tables_.empty();
    }

    auto clear() -> void {
        tables_.clear();
    }

    auto addTable(WaveTable wave_table, double base_frequency) -> bool {
        if (wave_table.empty() ||
            !std::isfinite(base_frequency) ||
            base_frequency <= 0.0) {
            return false;
        }

        for (const WaveTableEntry& entry : tables_) {
            if (entry.base_frequency_ == base_frequency) {
                return false;
            }
        }

        tables_.push_back({
            std::move(wave_table),
            base_frequency
        });

        return true;
    }

    auto tableAt(std::size_t index) -> WaveTable* {
        if (index >= tables_.size()) {
            return nullptr;
        }

        return &tables_[index].wave_table_;
    }

    auto tableAt(std::size_t index) const -> const WaveTable* {
        if (index >= tables_.size()) {
            return nullptr;
        }

        return &tables_[index].wave_table_;
    }

    auto baseFrequencyAt(std::size_t index) const -> double {
        if (index >= tables_.size()) {
            return 0.0;
        }

        return tables_[index].base_frequency_;
    }

    auto tableForFrequency(double frequency) const -> const WaveTable* {
        if (tables_.empty()) {
            return nullptr;
        }

        const WaveTableEntry* selected_entry = nullptr;
        const WaveTableEntry* lowest_entry = &tables_.front();

        for (const WaveTableEntry& entry : tables_) {
            if (entry.base_frequency_ < lowest_entry->base_frequency_) {
                lowest_entry = &entry;
            }

            if (entry.base_frequency_ <= frequency &&
                (selected_entry == nullptr ||
                 entry.base_frequency_ > selected_entry->base_frequency_)) {
                selected_entry = &entry;
                 }
        }

        if (selected_entry == nullptr) {
            selected_entry = lowest_entry;
        }

        return &selected_entry->wave_table_;
    }

    auto lowestBaseFrequency() const -> double {
        if (tables_.empty()) {
            return 0.0;
        }

        double lowest_frequency = tables_.front().base_frequency_;

        for (const WaveTableEntry& entry : tables_) {
            lowest_frequency = std::min(lowest_frequency, entry.base_frequency_);
        }

        return lowest_frequency;
    }

    auto highestBaseFrequency() const -> double {
        if (tables_.empty()) {
            return 0.0;
        }

        double highest_frequency = tables_.front().base_frequency_;

        for (const WaveTableEntry& entry : tables_) {
            highest_frequency = std::max(highest_frequency, entry.base_frequency_);
        }

        return highest_frequency;
    }

    auto selectTablesForFrequency(double frequency) const -> WaveTableSelection {
        if (tables_.empty() || !std::isfinite(frequency) || frequency <= 0.0) {
            return {};
        }

        const WaveTableEntry* lower_entry = nullptr;
        const WaveTableEntry* upper_entry = nullptr;

        for (const WaveTableEntry& entry : tables_) {
            if (entry.base_frequency_ <= frequency &&
                (lower_entry == nullptr ||
                 entry.base_frequency_ > lower_entry->base_frequency_)) {
                lower_entry = &entry;
                 }

            if (entry.base_frequency_ >= frequency &&
                (upper_entry == nullptr ||
                 entry.base_frequency_ < upper_entry->base_frequency_)) {
                upper_entry = &entry;
                 }
        }

        if (lower_entry == nullptr) {
            lower_entry = upper_entry;
        }

        if (upper_entry == nullptr) {
            upper_entry = lower_entry;
        }

        if (lower_entry == upper_entry) {
            return {
                &lower_entry->wave_table_,
                &upper_entry->wave_table_,
                0.0
            };
        }

        const double frequency_range =
            upper_entry->base_frequency_ - lower_entry->base_frequency_;

        const double interpolation =
            (frequency - lower_entry->base_frequency_) / frequency_range;

        return {
            &lower_entry->wave_table_,
            &upper_entry->wave_table_,
            interpolation
        };
    }

    auto sampleAt(double phase, double frequency) const -> float {
        const WaveTableSelection selection =
            selectTablesForFrequency(frequency);

        if (selection.lower_table_ == nullptr ||
            selection.upper_table_ == nullptr) {
            return 0.0f;
            }

        const float lower_sample = selection.lower_table_->sampleAt(phase);
        const float upper_sample = selection.upper_table_->sampleAt(phase);

        return static_cast<float>(
            lower_sample * (1.0 - selection.interpolation_) +
            upper_sample * selection.interpolation_
        );
    }

    auto lowerBaseFrequencyFor(double frequency) const -> double {
        const WaveTableSelection selection =
            selectTablesForFrequency(frequency);

        if (selection.lower_table_ == nullptr) {
            return 0.0;
        }

        for (const WaveTableEntry& entry : tables_) {
            if (&entry.wave_table_ == selection.lower_table_) {
                return entry.base_frequency_;
            }
        }

        return 0.0;
    }

    auto upperBaseFrequencyFor(double frequency) const -> double {
        const WaveTableSelection selection =
            selectTablesForFrequency(frequency);

        if (selection.upper_table_ == nullptr) {
            return 0.0;
        }

        for (const WaveTableEntry& entry : tables_) {
            if (&entry.wave_table_ == selection.upper_table_) {
                return entry.base_frequency_;
            }
        }

        return 0.0;
    }

private:
    std::vector<WaveTableEntry> tables_;
};

} // namespace Grain::Synth
