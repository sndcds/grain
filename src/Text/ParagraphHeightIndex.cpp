
#include <grain/Text/ParagraphHeightIndex.hpp>

#include <cmath>
#include <stdexcept>

namespace Grain::Text {

void ParagraphHeightIndex::setParagraphCount(
    size_type count,
    double estimated_height
) {
    if (!std::isfinite(estimated_height) || estimated_height < 0.0) {
        throw std::invalid_argument(
            "ParagraphHeightIndex estimated height must be finite "
            "and non-negative"
        );
    }

    heights_.resize(count, estimated_height);
    rebuild();
}

auto ParagraphHeightIndex::paragraphCount() const noexcept -> size_type {
    return heights_.size();
}

auto ParagraphHeightIndex::height(size_type index) const -> double {
    if (index >= heights_.size()) {
        throw std::out_of_range("Paragraph index out of range");
    }

    return heights_[index];
}

auto ParagraphHeightIndex::setHeight(
    size_type index,
    double height_value
) -> bool {
    if (index >= heights_.size()) {
        return false;
    }

    if (!std::isfinite(height_value) || height_value < 0.0) {
        throw std::invalid_argument(
            "Paragraph height must be finite and non-negative"
        );
    }

    const auto delta = height_value - heights_[index];

    if (delta == 0.0) {
        return true;
    }

    heights_[index] = height_value;
    add(index, delta);

    return true;
}

auto ParagraphHeightIndex::paragraphTop(size_type index) const -> double {
    if (index > heights_.size()) {
        throw std::out_of_range("Paragraph index out of range");
    }

    return prefixHeight(index);
}

auto ParagraphHeightIndex::totalHeight() const noexcept -> double {
    return prefixHeight(heights_.size());
}

auto ParagraphHeightIndex::paragraphAt(
    double y
) const -> std::optional<size_type> {
    if (!std::isfinite(y) || y < 0.0 || y >= totalHeight()) {
        return std::nullopt;
    }

    // Fenwick tree binary search:
    // find the first paragraph whose bottom is greater than y.
    size_type index = 0;
    double accumulated = 0.0;

    size_type bit = 1;

    while (bit <= heights_.size() / 2) {
        bit <<= 1;
    }

    while (bit != 0) {
        const auto next = index + bit;

        if (
            next <= heights_.size() &&
            accumulated + tree_[next] <= y
        ) {
            index = next;
            accumulated += tree_[next];
        }

        bit >>= 1;
    }

    if (index >= heights_.size()) {
        // y is already known to be below totalHeight().
        // Floating-point rounding can nevertheless make the
        // Fenwick search advance one position beyond the end.
        // Return the last paragraph with a non-zero height.
        for (auto i = heights_.size(); i > 0; --i) {
            if (heights_[i - 1] > 0.0) {
                return i - 1;
            }
        }

        return std::nullopt;
    }

    return index;
}

void ParagraphHeightIndex::rebuild() {
    tree_.assign(heights_.size() + 1, 0.0);

    // Build the Fenwick tree in linear time.
    for (size_type i = 1; i < tree_.size(); ++i) {
        tree_[i] += heights_[i - 1];

        const auto parent = i + (i & (~i + 1));

        if (parent < tree_.size()) {
            tree_[parent] += tree_[i];
        }
    }
}

void ParagraphHeightIndex::add(
    size_type index,
    double delta
) noexcept {
    for (auto i = index + 1; i < tree_.size(); i += i & (~i + 1)) {
        tree_[i] += delta;
    }
}

auto ParagraphHeightIndex::prefixHeight(
    size_type count
) const noexcept -> double {
    double result = 0.0;

    for (auto i = count; i > 0; i -= i & (~i + 1)) {
        result += tree_[i];
    }

    return result;
}

} // namespace Grain::Text
