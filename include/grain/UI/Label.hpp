#pragma once

#include <grain/Color/Color.hpp>
#include <grain/UI/Component.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace Grain {

class Label : public Component {
  public:
    static constexpr const char* kStyleKey = "Label";
    [[nodiscard]] auto styleKey() const -> std::string override { return kStyleKey; }
    explicit Label(std::string text = {});

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;
    [[nodiscard]] auto accessibilityRole() const -> AccessibilityRole override;
    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    void layoutSizing() override;
    auto layoutPositioning(const Rectd& bounds) -> LayoutResult& override;

    void setText(std::string text);
    [[nodiscard]] auto text() const noexcept -> const std::string&;

    void setTextColor(const Color& color);
    [[nodiscard]] auto textColor() const noexcept -> const Color&;

    void setAlignment(Alignment alignment);
    [[nodiscard]] auto alignment() const noexcept -> Alignment {
        return style_.visual.text_alignment;
    }

    void setWrappingMode(TextWrappingMode mode);
    [[nodiscard]] auto wrappingMode() const noexcept -> TextWrappingMode {
        return style_.visual.wrapping;
    }

    void setTruncationMode(TextTruncationMode mode);
    [[nodiscard]] auto truncationMode() const noexcept -> TextTruncationMode {
        return style_.visual.truncation;
    }

    void setMaximumLines(std::size_t maximum_lines);
    [[nodiscard]] auto maximumLines() const noexcept -> std::size_t {
        return style_.visual.maximum_lines;
    }

    // Lines after wrapping and truncation for the current text, style, and width.
    [[nodiscard]] auto visibleLines() const noexcept -> const std::vector<std::string>& {
        return lines_;
    }

    Grain::Events::Emitter<> textChanged;

  protected:
    [[nodiscard]] auto visualStyleAffectsLayout(const LayoutComponentStyle& previous,
                                                const LayoutComponentStyle& next) const
        -> bool override;
    void onStyleChanged(const LayoutComponentStyle& previous) override;

  private:
    std::string text_;
    std::vector<std::string> lines_;
    double lines_width_ = -1.0;
    double line_height_ = 0.0;
    bool lines_dirty_ = true;

    void rebuildLines(double width);
};

} // namespace Grain
