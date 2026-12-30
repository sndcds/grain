#include "IconDemoWindow.hpp"

#include <grain/UI/Button.hpp>
#include <grain/UI/Icon.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/LayoutStyle.hpp>
#include <grain/UI/RowLayout.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/View.hpp>
#include <grain/UI/Viewport.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>
#include <system_error>

using namespace Grain;

namespace {

constexpr int kColumns = 14;
constexpr double kCellWidth = 48.0;
constexpr double kCellHeight = 48.0;
constexpr double kIconSize = 28.0;
constexpr double kIconPadding = 10.0;
constexpr double kCellGap = 6.0;

constexpr std::size_t kDefaultMaxIcons = 196;

auto resolveIconDir(const std::filesystem::path& path)
    -> std::optional<std::filesystem::path> {
    std::error_code error;
    if (std::filesystem::is_directory(path, error)) return path;
    const auto from_repo = std::filesystem::path("..") / path;
    if (std::filesystem::is_directory(from_repo, error)) return from_repo;
    return std::nullopt;
}

auto collectSvgFiles(const std::filesystem::path& dir)
    -> std::vector<std::filesystem::path> {
    std::vector<std::filesystem::path> files;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(dir, error)) {
        if (entry.is_regular_file() && entry.path().extension() == ".svg") {
            files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

auto createStyles(UIStyles& styles) -> void {
    LayoutViewStyle root;
    root.direction = LayoutDirection::TopToBottom;
    root.element.padding = {0, 0, 0, 0};
    root.element.child_gap = 0;
    styles.defineViewStyle("root", root);

    LayoutViewStyle header;
    header.direction = LayoutDirection::LeftToRight;
    header.element.padding = {12, 12, 8, 8};
    header.element.child_gap = 8;
    header.element.sizing.width.type = LayoutSizingType::Grow;
    header.element.sizing.height.type = LayoutSizingType::Fixed;
    header.element.sizing.height.min_value = 40;
    header.element.sizing.height.max_value = 40;
    styles.defineViewStyle("header", header);

    LayoutViewStyle viewport_style;
    viewport_style.direction = LayoutDirection::TopToBottom;
    viewport_style.element.padding = {8, 8, 8, 8};
    viewport_style.element.sizing.width.type = LayoutSizingType::Grow;
    viewport_style.element.sizing.height.type = LayoutSizingType::Grow;
    styles.defineViewStyle("viewport", viewport_style);

    LayoutViewStyle grid;
    grid.direction = LayoutDirection::TopToBottom;
    grid.element.padding = {0, 0, 0, 0};
    grid.element.child_gap = kCellGap;
    grid.element.sizing.width.type = LayoutSizingType::Fixed;
    grid.element.sizing.width.min_value = kColumns * kCellWidth + (kColumns - 1) * kCellGap;
    grid.element.sizing.width.max_value = kColumns * kCellWidth + (kColumns - 1) * kCellGap;
    grid.element.sizing.height.type = LayoutSizingType::Fit;
    styles.defineViewStyle("grid", grid);

    // Icon style: fixed cell size, 10px padding around the icon.
    LayoutComponentStyle icon_style;
    icon_style.element.padding = {kIconPadding, kIconPadding, kIconPadding, kIconPadding};
    icon_style.element.sizing.width.type = LayoutSizingType::Fixed;
    icon_style.element.sizing.width.min_value = kCellWidth;
    icon_style.element.sizing.width.max_value = kCellWidth;
    icon_style.element.sizing.height.type = LayoutSizingType::Fixed;
    icon_style.element.sizing.height.min_value = kCellHeight;
    icon_style.element.sizing.height.max_value = kCellHeight;
    icon_style.visual.corner_radius = 10.0;
    styles.defineComponentStyle("icon", icon_style);

    LayoutComponentStyle header_label;
    header_label.element.padding = {4, 4, 4, 4};
    header_label.element.sizing.width.type = LayoutSizingType::Grow;
    header_label.element.sizing.height.type = LayoutSizingType::Grow;
    header_label.visual.text_alignment = Alignment::Left;
    header_label.visual.font.size = 14.0F;
    header_label.visual.font.bold = true;
    styles.defineComponentStyle("header-label", header_label);

    LayoutComponentStyle slider_label;
    slider_label.element.padding = {4, 4, 4, 4};
    slider_label.element.sizing.width.type = LayoutSizingType::Fit;
    slider_label.element.sizing.height.type = LayoutSizingType::Grow;
    slider_label.visual.text_alignment = Alignment::Right;
    slider_label.visual.font.size = 12.0F;
    styles.defineComponentStyle("slider-label", slider_label);

    LayoutComponentStyle slider_style;
    slider_style.element.padding = {4, 4, 4, 4};
    slider_style.element.sizing.width.type = LayoutSizingType::Fixed;
    slider_style.element.sizing.width.min_value = 160;
    slider_style.element.sizing.width.max_value = 160;
    slider_style.element.sizing.height.type = LayoutSizingType::Grow;
    styles.defineComponentStyle("line-width-slider", slider_style);

    // Footer bar with icon buttons.
    LayoutViewStyle footer;
    footer.direction = LayoutDirection::LeftToRight;
    footer.element.padding = {8, 8, 8, 8};
    footer.element.child_gap = 8;
    footer.element.sizing.width.type = LayoutSizingType::Grow;
    footer.element.sizing.height.type = LayoutSizingType::Fixed;
    footer.element.sizing.height.min_value = 54;
    footer.element.sizing.height.max_value = 54;
    styles.defineViewStyle("footer", footer);

    LayoutComponentStyle button_style;
    button_style.element.padding = {8, 8, 2, 2};
    button_style.element.sizing.width.type = LayoutSizingType::Fit;
    button_style.element.sizing.height.type = LayoutSizingType::Grow;
    styles.defineComponentStyle("footer-button", button_style);
}

} // namespace

namespace Demo {

IconDemoWindow::IconDemoWindow(
    App& app,
    const std::filesystem::path& icon_dir,
    std::size_t max_icons
) {
    createStyles(styles_);

    window_ = app.addWindow("icon_demo", "Grain Icon Demo — Lucide Icons",
                            {0, 0, 900, 750});

    auto& root = window_->rootView();
    root.setStyle(styles_.viewStyle("root"));

    auto& header = root.addChild<View>();
    header.setStyle(styles_.viewStyle("header"));

    loadIcons(icon_dir);

    const std::size_t total = std::min(icon_files_.size(), max_icons);
    const std::string title = "Lucide Icons (" + std::to_string(total) + " of " +
                              std::to_string(icon_files_.size()) + ")";
    header.addChild<Label>(title).setStyle(styles_.componentStyle("header-label"));

    header.addChild<Label>("Line width:").setStyle(styles_.componentStyle("slider-label"));
    auto& lw_slider = header.addChild<Slider>(FixValue(0.0), FixValue(6.0), FixValue(0.0));
    lw_slider.setStyle(styles_.componentStyle("line-width-slider"));

    auto& sel_label = header.addChild<Label>("");
    sel_label.setStyle(styles_.componentStyle("slider-label"));

    auto& viewport = root.addChild<Viewport>();
    viewport.setStyle(styles_.viewStyle("viewport"));
    viewport_ = &viewport;

    auto& grid = viewport.contentView().addChild<RowLayout>();
    grid.setStyle(styles_.viewStyle("grid"));
    grid.setColumns(kColumns);
    grid.setHorizontalGap(kCellGap);
    grid.setVerticalGap(kCellGap);
    grid.setCellMinWidth(kCellWidth);
    grid.setCellMaxWidth(kCellWidth);

    // Each icon is a real, focusable Icon component — no cell wrapper, no label.
    icons_.reserve(total);
    for (std::size_t i = 0; i < total; ++i) {
        const auto& file = icon_files_[i];
        auto& icon = grid.add<Icon>(true, 1);
        icon.setStyle(styles_.componentStyle("icon"));
        icon.setUseForegroundColor(true);
        static_cast<void>(icon.loadFile(file));
        icons_.push_back(&icon);

        // Disable every 13th icon to show the disabled state.
        if (i % 13 == 12) {
            icon.setEnabled(false);
        }

        const std::string name = file.stem().string();
        static_cast<void>(icon.clicked.connect([&sel_label, name, &icon]() {
            sel_label.setText(icon.selected() ? name : "");
        }));
    }

    static_cast<void>(lw_slider.valueChanged.connect([this](FixValue value) {
        for (auto* icon : icons_) icon->setLineWidth(value.asDouble());
    }));

    const int rows = static_cast<int>((total + kColumns - 1) / kColumns);
    const double gw = kColumns * kCellWidth + (kColumns - 1) * kCellGap;
    const double gh = rows * kCellHeight + (rows - 1) * kCellGap;
    viewport.setContentSize({gw, gh});

    // Footer: 9 icon-only buttons, one per alignment.
    auto& footer = root.addChild<View>();
    footer.setStyle(styles_.viewStyle("footer"));

    const std::filesystem::path icon_base = resolveIconDir(icon_dir).value_or("");
    const std::pair<const char*, Alignment> icon_align_demos[] = {
        {"TopLeft",     Alignment::TopLeft},
        {"Left",        Alignment::Left},
        {"BottomLeft",  Alignment::BottomLeft},
        {"Top",         Alignment::Top},
        {"Center",      Alignment::Center},
        {"Bottom",      Alignment::Bottom},
        {"TopRight",    Alignment::TopRight},
        {"Right",       Alignment::Right},
        {"BottomRight", Alignment::BottomRight},
    };
    const char* icon_files[] = {
        "arrow-up-left.svg", "arrow-left.svg", "arrow-down-left.svg",
        "arrow-up.svg", "star.svg", "arrow-down.svg",
        "arrow-up-right.svg", "arrow-right.svg", "arrow-down-right.svg",
    };
    for (int i = 0; i < 9; ++i) {
        const auto& [name, align] = icon_align_demos[i];
        auto& btn = footer.addChild<Button>(name);
        auto s = styles_.componentStyle("footer-button");
        s.visual.text_alignment = align;
        s.element.sizing.width.type = LayoutSizingType::Fit;
        s.element.sizing.width.min_value = 100;
        s.element.sizing.width.max_value = 180;
        btn.setStyle(s);
        static_cast<void>(btn.setIconFile(icon_base / icon_files[i]));
        btn.setIconSize(20.0);
        static_cast<void>(btn.clicked.connect([&sel_label, name]() {
            sel_label.setText(std::string("Alignment: ") + name);
        }));
    }

    window_->updateLayout();
    window_->show();
}

void IconDemoWindow::loadIcons(const std::filesystem::path& icon_dir) {
    const auto resolved = resolveIconDir(icon_dir);
    if (!resolved.has_value()) { icon_files_.clear(); return; }
    icon_files_ = collectSvgFiles(*resolved);
}

} // namespace Demo
