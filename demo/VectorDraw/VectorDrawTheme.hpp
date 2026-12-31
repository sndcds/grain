#pragma once

#include <grain/Color/Color.hpp>
#include <grain/UI/UIStyle.hpp>

#include <string>

namespace VectorDraw {

// Central theme for the vector drawing demo: all UI colors and fonts.
class Theme {
public:
    // Colors
    Grain::Color windowBackground() const { return bg_window_; }
    Grain::Color menuBackground() const { return bg_menu_; }
    Grain::Color sidebarBackground() const { return bg_sidebar_; }
    Grain::Color drawingBackground() const { return bg_drawing_; }
    Grain::Color toolPanelBackground() const { return bg_toolpanel_; }
    Grain::Color foreground() const { return fg_; }
    Grain::Color foregroundMuted() const { return fg_muted_; }
    Grain::Color accent() const { return accent_; }
    Grain::Color border() const { return border_; }
    Grain::Color hoverFill() const { return hover_fill_; }
    Grain::Color selectedFill() const { return selected_fill_; }

    // Fonts
    Grain::FontStyle menuFont() const { return font_menu_; }
    Grain::FontStyle labelFont() const { return font_label_; }
    Grain::FontStyle smallFont() const { return font_small_; }

    // Singleton access.
    static auto instance() -> Theme& {
        static Theme t;
        return t;
    }

private:
    Theme() = default;

    Grain::Color bg_window_{0.96f, 0.96f, 0.97f, 1.0f};
    Grain::Color bg_menu_{1.0f, 1.0f, 1.0f, 1.0f};
    Grain::Color bg_sidebar_{0.93f, 0.93f, 0.95f, 1.0f};
    Grain::Color bg_drawing_{1.0f, 1.0f, 1.0f, 1.0f};
    Grain::Color bg_toolpanel_{0.98f, 0.98f, 0.99f, 1.0f};
    Grain::Color fg_{0.12f, 0.12f, 0.14f, 1.0f};
    Grain::Color fg_muted_{0.45f, 0.45f, 0.48f, 1.0f};
    Grain::Color accent_{0.20f, 0.46f, 0.95f, 1.0f};
    Grain::Color border_{0.82f, 0.82f, 0.85f, 1.0f};
    Grain::Color hover_fill_{0.20f, 0.46f, 0.95f, 0.10f};
    Grain::Color selected_fill_{0.20f, 0.46f, 0.95f, 0.20f};

    Grain::FontStyle font_menu_{"Helvetica", 13.0f, true, false};
    Grain::FontStyle font_label_{"Helvetica", 13.0f, false, false};
    Grain::FontStyle font_small_{"Helvetica", 11.0f, false, false};
};

} // namespace VectorDraw
