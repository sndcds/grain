
#pragma once

#include <grain/Synth/WaveTable.hpp>

#include <cstddef>
#include <utility>
#include <vector>
#include <cmath>

namespace Grain::Synth {

struct WaveTableEntry {
    WaveTable wave_table_;
    double base_frequency_ = 0.0;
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
        if (!std::isfinite(base_frequency) || base_frequency <= 0.0) {
            return false;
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

private:
    std::vector<WaveTableEntry> tables_;
};

} // namespace Grain::Synth
