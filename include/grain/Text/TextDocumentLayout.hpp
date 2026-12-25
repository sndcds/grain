#pragma once

#include <grain/Text/ParagraphHeightIndex.hpp>
#include <grain/Text/ParagraphLayout.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace Grain::Text {

class TextDocument;

struct ParagraphRange {
    std::size_t first = 0;
    std::size_t last = 0; // Exclusive

    [[nodiscard]] auto empty() const noexcept -> bool {
        return first >= last;
    }
};

struct ParagraphGeometry {
    double top = 0.0;
    double bottom = 0.0;
    double height = 0.0;
};

struct LaidOutParagraph {
    std::size_t index = 0;
    ParagraphGeometry geometry;
    const ParagraphLayout* layout = nullptr;
};

class TextDocumentLayout {
  public:
    using size_type = std::size_t;

    TextDocumentLayout(const TextDocument& document, double estimated_paragraph_height);

    // Compatibility constructor with an explicit content-width override.
    TextDocumentLayout(const TextDocument& document, double width,
                       double estimated_paragraph_height);

    [[nodiscard]] auto width() const noexcept -> double;

    [[nodiscard]] auto contentWidth() const noexcept -> double;

    [[nodiscard]] auto pageWidth() const noexcept -> double;

    [[nodiscard]] auto marginLeft() const noexcept -> double;

    [[nodiscard]] auto marginRight() const noexcept -> double;

    [[nodiscard]] auto paragraphCount() const -> size_type;

    [[nodiscard]] auto totalHeight() const -> double;

    [[nodiscard]] auto paragraphGeometry(size_type index) const -> ParagraphGeometry;

    [[nodiscard]] auto paragraphTop(size_type index) const -> double;

    [[nodiscard]] auto paragraphHeight(size_type index) const -> double;

    [[nodiscard]] auto paragraphAt(double y) const -> std::optional<size_type>;

    [[nodiscard]] auto paragraphBottom(size_type index) const -> double;

    // Creates or refreshes the layout when necessary.
    // Returns nullptr for an invalid paragraph index.
    auto paragraphLayout(size_type index) -> const ParagraphLayout*;

    // Ensures that every paragraph has an accurate layout and height.
    // Returns false when at least one paragraph cannot be laid out.
    auto layoutAllParagraphs() -> bool;

    [[nodiscard]] auto layoutVisibleParagraphs(double viewport_top, double viewport_height,
                                               double overscan = 200.0) -> ParagraphRange;

    [[nodiscard]] auto laidOutParagraph(size_type index) -> LaidOutParagraph;

    auto laidOutParagraphs(double viewport_top, double viewport_height,
                           std::vector<LaidOutParagraph>& paragraphs, double overscan = 200.0)
        -> void;

    [[nodiscard]] auto layoutRevision() const noexcept -> std::uint64_t;

  private:
    const TextDocument& document_;

    mutable std::uint64_t layout_revision_ = 0;

    std::optional<double> width_override_;
    double estimated_paragraph_height_ = 0.0;

    mutable ParagraphHeightIndex height_index_;

    mutable std::uint64_t structure_revision_ = 0;
    mutable std::uint64_t style_revision_ = 0;
    mutable std::uint64_t format_revision_ = 0;

    mutable std::vector<std::uint64_t> paragraph_ids_;
    mutable std::vector<std::uint64_t> paragraph_revisions_;
    mutable std::vector<std::unique_ptr<ParagraphLayout>> paragraph_layouts_;

    void synchronize() const;

    auto layoutParagraph(size_type index) -> bool;
};

} // namespace Grain::Text