
#pragma once

#include <cstddef>
#include <optional>
#include <vector>

namespace Grain::Text {

class ParagraphHeightIndex {
public:
    using size_type = std::size_t;

    // Existing heights are preserved when possible.
    // New paragraphs receive estimated_height.
    void setParagraphCount(
        size_type count,
        double estimated_height
    );

    [[nodiscard]]
    auto paragraphCount() const noexcept -> size_type;

    [[nodiscard]]
    auto height(size_type index) const -> double;

    // Returns false if index is outside the index.
    auto setHeight(size_type index, double height) -> bool;

    // index == paragraphCount() returns totalHeight().
    [[nodiscard]]
    auto paragraphTop(size_type index) const -> double;

    [[nodiscard]]
    auto totalHeight() const noexcept -> double;

    // Returns nullopt when y is outside [0, totalHeight()).
    [[nodiscard]]
    auto paragraphAt(double y) const -> std::optional<size_type>;

private:
    std::vector<double> heights_;
    std::vector<double> tree_;

    void rebuild();
    void add(size_type index, double delta) noexcept;

    [[nodiscard]]
    auto prefixHeight(size_type count) const noexcept -> double;
};

} // namespace Grain::Text
