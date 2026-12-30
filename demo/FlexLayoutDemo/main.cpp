#include <grain/Color/Color.hpp>
#include <grain/Platform/App.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/CheckBox.hpp>
#include <grain/UI/ContainerView.hpp>
#include <grain/UI/FlexLayout.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/RadioButton.hpp>
#include <grain/UI/TextField.hpp>
#include <grain/UI/Toggle.hpp>
#include <grain/UI/View.hpp>

#include <cstddef>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using namespace Grain;

namespace {

auto grow() -> LayoutSizingAxis {
    LayoutSizingAxis axis;
    axis.type = LayoutSizingType::Grow;
    axis.value = 1.0;
    return axis;
}

auto percent(double value) -> LayoutSizingAxis {
    LayoutSizingAxis axis;
    axis.type = LayoutSizingType::Percent;
    axis.value = value;
    return axis;
}

auto fixedHeight(double height) -> LayoutSizingAxis {
    LayoutSizingAxis axis;
    axis.type = LayoutSizingType::Fixed;
    axis.value = height;
    axis.min_value = height;
    axis.max_value = height;
    return axis;
}

auto cellLabelStyle() -> LayoutComponentStyle {
    LayoutComponentStyle style;
    style.visual = defaultLabelVisualStyle();
    style.visual.font.size = 13.0F;
    style.visual.font.bold = true;
    // style.visual.normal.foreground =
    style.visual.disabled.foreground = Color::fromHex("#9CA3AF");
    style.element.padding.left = 10.0F;
    return style;
}

inline std::vector<std::pair<std::size_t, double>> g_cells;

template <typename T>
void fullWidth(T& element) {
    auto style = element.style();
    style.element.sizing.width = grow();
    element.setStyle(style);
}

template <typename T, typename... Args>
auto addCell(FlexLayout& flex, std::size_t row, double columns, Args&&... args) -> T& {
    FlexItem item;
    item.cell.row = row;
    item.cell.size = columns;
    item.cell.x = Alignment::Left;
    item.cell.y = Alignment::Center;
    g_cells.emplace_back(row, columns);
    return flex.add<T>(item, std::forward<Args>(args)...);
}

// Each grid cell is a vertical View: 100% width, auto/grow height, 6 px
// spacing, containing one Label followed by one control.
template <typename Control>
void addFieldCell(FlexLayout& flex, std::size_t row, double columns,
                  const std::string& label_text, const std::string& control_text) {
    auto& cell = addCell<View>(flex, row, columns);

    LayoutViewStyle cell_style;
    cell_style.direction = LayoutDirection::TopToBottom;
    cell_style.element.child_gap = 6.0;
    cell_style.element.sizing.width = percent(1.0);
    cell_style.element.sizing.height = grow();
    cell_style.background = Color::transparent();
    cell.setStyle(cell_style);

    auto& label = cell.addChild<Label>(label_text); // styled via theme Label default
    fullWidth(label);

    if constexpr (std::is_same_v<Control, TextField>) {
        auto& control = cell.addChild<TextField>();
        control.setText(control_text.c_str());
        auto style = control.style();
        style.element.sizing.width = grow();
        style.element.sizing.height = fixedHeight(32.0);
        style.visual.border_width = 3.0F;
        // style.visual.normal.border = {1, 0, 0, 1};

        control.setStyle(style);
    } else if constexpr (std::is_same_v<Control, Toggle>) {
        auto& control = cell.addChild<Toggle>();
        control.setTitle(control_text);
        fullWidth(control);
    } else {
        auto& control = cell.addChild<Control>(control_text);
        fullWidth(control);
    }
}

} // namespace

int main() {
    auto& app = App::instance();

    // Global theme configuration: the cell label style is the Label default
    // for the whole app, applied automatically when a Label is added to a view.
    app.configure([](Theme& theme) {
        theme.defaults<Label>() = cellLabelStyle();
    });

    auto* window = app.addWindow("flex_layout_demo", "Flex Layout Demo", {0, 0, 1000, 760});
    if (window == nullptr) {
        return 1;
    }

    auto& root = window->rootView();
    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.padding = {40.0, 40.0, 40.0, 40.0};
    root_style.background = App::backgroundColor();
    root.setStyle(root_style);

    auto& container = root.addChild<ContainerView>();
    LayoutViewStyle container_style = container.style();
    container_style.element.sizing.width = grow();
    container_style.element.sizing.height = grow();
    container_style.background = App::backgroundColor();
    container.setStyle(container_style);
    container.setScrollMode(ContainerScrollMode::Vertical);

    auto& flex = container.addContent<FlexLayout>();
    flex.setStyle(container_style);
    flex.setHorizontalGap(8.0);
    flex.setVerticalGap(10.0);

    // 12-column grid: row index is explicit, cell sizes sum to 12 per row.
    addFieldCell<TextField>(flex, 0, 12.0, "Venue", "Value");

    addFieldCell<TextField>(flex, 1, 4.0, "Type (optional)", "Value");
    addFieldCell<TextField>(flex, 1, 4.0, "Company", "Value");
    addFieldCell<TextField>(flex, 1, 4.0, "Owner", "Value");

    addFieldCell<Button>(flex, 2, 3.0, "Button", "Save");
    addFieldCell<CheckBox>(flex, 2, 3.0, "Enabled", "Check");
    addFieldCell<RadioButton>(flex, 2, 3.0, "Choice", "Radio");
    addFieldCell<Toggle>(flex, 2, 3.0, "Toggle", "Switch");

    addFieldCell<Label>(flex, 3, 6.0, "Note", "Text only");
    addFieldCell<Button>(flex, 3, 6.0, "Action", "Go");

    addFieldCell<TextField>(flex, 4, 12.0, "Address", "Street 1");

    addFieldCell<CheckBox>(flex, 5, 4.0, "Subscribe", "Check");
    addFieldCell<RadioButton>(flex, 5, 4.0, "Plan", "Radio");
    addFieldCell<Label>(flex, 5, 4.0, "Info", "Label");

    addFieldCell<Toggle>(flex, 6, 6.0, "Notifications", "Switch");
    addFieldCell<TextField>(flex, 6, 6.0, "Email", "a@b.c");

    addFieldCell<Button>(flex, 7, 2.0, "A", "A");
    addFieldCell<Button>(flex, 7, 2.0, "B", "B");
    addFieldCell<Button>(flex, 7, 2.0, "C", "C");
    addFieldCell<Button>(flex, 7, 6.0, "Wide", "Wide");

    addFieldCell<Label>(flex, 8, 3.0, "L", "Label");
    addFieldCell<TextField>(flex, 8, 3.0, "F", "Field");
    addFieldCell<CheckBox>(flex, 8, 3.0, "C", "Check");
    addFieldCell<RadioButton>(flex, 8, 3.0, "R", "Radio");

    addFieldCell<Toggle>(flex, 9, 4.0, "Mode", "Switch");
    addFieldCell<Label>(flex, 9, 8.0, "Description", "Label");

    addFieldCell<RadioButton>(flex, 10, 6.0, "Option", "Radio");
    addFieldCell<CheckBox>(flex, 10, 6.0, "Flag", "Check");

    addFieldCell<TextField>(flex, 11, 6.0, "Code", "123");
    addFieldCell<Button>(flex, 11, 6.0, "Apply", "Apply");

    // Smaller-width arrangements generated from the recorded grid cells.
    std::vector<FlexCell> medium;
    std::vector<FlexCell> compact;
    compact.reserve(g_cells.size());
    for (std::size_t i = 0; i < g_cells.size(); ++i) {
        compact.push_back(FlexCell{.row = i, .size = 12.0, .x = Alignment::Left, .y = Alignment::Center});
    }

    std::size_t medium_row = 0;
    for (std::size_t i = 0; i < g_cells.size();) {
        const std::size_t original_row = g_cells[i].first;
        std::size_t j = i;
        while (j < g_cells.size() && g_cells[j].first == original_row) {
            ++j;
        }
        for (std::size_t k = i; k < j;) {
            const bool has_pair = k + 1 < j;
            medium.push_back(FlexCell{
                .row = medium_row,
                .size = has_pair ? 6.0 : 12.0,
                .x = Alignment::Left,
                .y = Alignment::Center,
            });
            ++k;
            if (has_pair) {
                medium.push_back(FlexCell{
                    .row = medium_row,
                    .size = 6.0,
                    .x = Alignment::Left,
                    .y = Alignment::Center,
                });
                ++k;
            }
        }
        ++medium_row;
        i = j;
    }

    flex.addArrangement(FlexArrangement{.name = "medium", .max_width = 900.0, .cells = medium});
    flex.addArrangement(FlexArrangement{.name = "compact", .max_width = 640.0, .cells = compact});

    window->updateLayout();
    window->show();
    app.run();
    return 0;
}
