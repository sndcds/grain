#pragma once

#include <grain/Color/Color.hpp>

#include <cstdint>
#include <string_view>
#include <vector>

namespace Grain {

/**
 * @brief A named color with a lookup table.
 *
 * Provides fromName() to resolve a color name to a Color, plus built-in
 * Gretag-Macbeth and Crayola color charts.
 */
class NamedColor {
public:
    struct Entry {
        std::string_view name;
        Color color;
    };

    NamedColor() = default;
    constexpr NamedColor(std::string_view name, Color color) noexcept
        : name_(name), color_(color) {}
    constexpr NamedColor(std::string_view name, std::uint32_t rgb) noexcept
        : name_(name), color_(Color::fromRGBA32((rgb << 8) | 0xff)) {}

    [[nodiscard]] auto name() const noexcept -> std::string_view { return name_; }
    [[nodiscard]] auto color() const noexcept -> const Color& { return color_; }

    // Looks up a color by name (case-insensitive) in the given chart.
    [[nodiscard]] static auto fromName(std::string_view name,
                                      const std::vector<Entry>& chart) noexcept -> Color {
        auto lower = [](std::string_view s) {
            std::string out(s);
            for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return out;
        };
        const std::string target = lower(name);
        for (const auto& e : chart) {
            if (lower(e.name) == target) return e.color;
        }
        return Color::transparent();
    }

    // Built-in charts.
    [[nodiscard]] static auto gretagMacbeth() -> const std::vector<Entry>&;
    [[nodiscard]] static auto crayola() -> const std::vector<Entry>&;

private:
    std::string_view name_;
    Color color_{};
};

} // namespace Grain
