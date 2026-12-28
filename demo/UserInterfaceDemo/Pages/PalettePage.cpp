#include "ContentPage.hpp"
#include "DemoStyles.hpp"

#include <grain/Platform/App.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/UIPalette.hpp>
#include <grain/UI/View.hpp>

#include <array>
#include <iomanip>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace Grain::UserInterfaceDemo {
namespace {

auto hex(const Color& color) -> std::string {
    std::ostringstream out;
    out << '#' << std::hex << std::uppercase << std::setfill('0')
        << std::setw(2) << static_cast<int>(color.red * 255.0F)
        << std::setw(2) << static_cast<int>(color.green * 255.0F)
        << std::setw(2) << static_cast<int>(color.blue * 255.0F)
        << std::setw(2) << static_cast<int>(color.alpha * 255.0F);
    return out.str();
}

auto fixedAxis(double value) -> LayoutSizingAxis {
    LayoutSizingAxis axis;
    axis.type = LayoutSizingType::Fixed;
    axis.value = value;
    return axis;
}

class PalettePage final : public ContentPage {
  public:
    PalettePage()
        : ContentPage(
              "Palette",
              "All app palette colors with their role names. Change App::setPalette() or add a "
              "Window/View/Component palette override to restyle the UI globally or locally."
          ) {}

  private:
    void buildBody(View& parent, const DemoStyles& styles) override {
        auto& heading = parent.addChild<Label>("APP PALETTE COLORS");
        heading.setStyle(styles.section);

        const auto palette = App::instance().palette();
        const std::array<std::pair<const char*, std::optional<Color>>, 15> entries{{
            {"background", palette.background},
            {"surface", palette.surface},
            {"foreground", palette.foreground},
            {"foreground_selected", palette.foreground_selected},
            {"muted", palette.muted},
            {"border", palette.border},
            {"focus", palette.focus},
            {"accent", palette.accent},
            {"track", palette.track},
            {"fill", palette.fill},
            {"fill_hover", palette.fill_hover},
            {"fill_pressed", palette.fill_pressed},
            {"fill_selected", palette.fill_selected},
            {"fill_disabled", palette.fill_disabled},
            {"danger", palette.danger},
        }};

        for (const auto& [name, color] : entries) {
            auto& row = parent.addChild<View>();
            LayoutViewStyle row_style;
            row_style.direction = LayoutDirection::LeftToRight;
            row_style.element.padding = {4.0, 8.0, 4.0, 8.0};
            row_style.child_vertical_alignment = LayoutAlignment::Center;
            row.setStyle(row_style);

            auto& swatch = row.addChild<View>();
            LayoutViewStyle swatch_style;
            swatch_style.element.sizing.width = fixedAxis(56.0);
            swatch_style.element.sizing.height = fixedAxis(24.0);
            swatch_style.background = color.value_or(Color{1.0F, 1.0F, 1.0F, 1.0F});
            swatch.setStyle(swatch_style);
            swatch.setAccessibilityHidden(true);

            auto& label = row.addChild<Label>(std::string{name});
            label.setStyle(styles.status);
            const auto text_color = palette.foreground.value_or(Color::black());
            label.setTextColor(text_color);
            if (color.has_value()) {
                label.setText(std::string{name} + "  " + hex(*color));
            } else {
                label.setText(std::string{name} + "  unset");
            }
        }
    }
};

} // namespace

auto makePalettePage() -> std::unique_ptr<ContentPage> {
    return std::make_unique<PalettePage>();
}

} // namespace Grain::UserInterfaceDemo
