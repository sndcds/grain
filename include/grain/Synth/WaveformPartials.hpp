#pragma once

#include <grain/Synth/WaveformPartial.hpp>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace Grain::Synth {

class WaveformPartials {
public:
    auto size() const -> std::size_t {
        return partials_.size();
    }

    auto empty() const -> bool {
        return partials_.empty();
    }

    auto clear() -> void {
        partials_.clear();
    }

    auto addPartial(const WaveformPartial& partial) -> void {
        partials_.push_back(partial);
    }

    auto removePartial(std::size_t index) -> bool {
        if (index >= partials_.size()) {
            return false;
        }

        partials_.erase(partials_.begin() + static_cast<std::ptrdiff_t>(index));

        return true;
    }

    auto partialAt(std::size_t index) -> WaveformPartial* {
        if (index >= partials_.size()) {
            return nullptr;
        }

        return &partials_[index];
    }

    auto partialAt(std::size_t index) const -> const WaveformPartial* {
        if (index >= partials_.size()) {
            return nullptr;
        }

        return &partials_[index];
    }

    auto highestHarmonicNumber() const -> std::uint32_t {
        std::uint32_t highest_harmonic_number = 0;

        for (const WaveformPartial& partial : partials_) {
            highest_harmonic_number =
                std::max(highest_harmonic_number, partial.harmonic_number_);
        }

        return highest_harmonic_number;
    }

private:
    std::vector<WaveformPartial> partials_;
};

} // namespace Grain::Synth