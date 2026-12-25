#pragma once

#include <grain/Geometry/Rect.hpp>
#include <grain/Math/Vec2.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace Grain {

class TextField;

struct TextInputRange {
    static constexpr std::size_t npos = std::string_view::npos;

    std::size_t location = 0;
    std::size_t length = 0;
};

// Internal portable adapter used by native text-input clients and direct tests.
// Ranges at this boundary are UTF-16 code-unit offsets. Internally all editing
// ranges are snapped outward to extended grapheme-cluster boundaries.
class TextFieldInputClient {
  public:
    explicit TextFieldInputClient(TextField& field) : field_(field) {}

    auto insertText(std::string_view text, TextInputRange replacement) -> bool;
    auto insertText(std::string_view text) -> bool;

    auto setMarkedText(std::string_view marked, TextInputRange selected, TextInputRange replacement)
        -> bool;
    void unmarkText();
    void cancelMarkedText();

    [[nodiscard]] auto hasMarkedText() const noexcept -> bool;
    [[nodiscard]] auto selectedRange() const -> TextInputRange;
    [[nodiscard]] auto markedRange() const -> TextInputRange;

    [[nodiscard]] auto substringForRange(TextInputRange proposed,
                                         TextInputRange* actual = nullptr) const
        -> std::optional<std::string>;

    [[nodiscard]] auto characterIndexAtPoint(Vec2d point) -> std::size_t;
    [[nodiscard]] auto firstRectForRange(TextInputRange range,
                                         TextInputRange* actual = nullptr) const -> Rectd;

  private:
    struct GraphemeRange {
        int32_t begin = 0;
        int32_t end = 0;
    };

    TextField& field_;

    [[nodiscard]] auto graphemeRange(TextInputRange range) const -> GraphemeRange;
    [[nodiscard]] auto makeRange(int32_t begin, int32_t end) const -> TextInputRange;
    [[nodiscard]] auto utf16Offset(int32_t grapheme_index) const -> std::size_t;
};

} // namespace Grain
