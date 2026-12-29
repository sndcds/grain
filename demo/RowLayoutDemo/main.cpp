#include <grain/Color/Color.hpp>
#include <grain/Platform/App.hpp>
#include <grain/UI/ContainerView.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/RowLayout.hpp>
#include <grain/UI/TextField.hpp>
#include <grain/UI/View.hpp>

#include <array>
#include <string>
#include <vector>

using namespace Grain;

namespace {

auto grow() -> LayoutSizingAxis {
    LayoutSizingAxis axis;
    axis.type = LayoutSizingType::Grow;
    axis.value = 1.0;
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

auto textFieldStyle(Color background, double height) -> LayoutComponentStyle {
    LayoutComponentStyle style;
    style.visual = defaultTextFieldVisualStyle();
    // style.visual.normal.background = background;
    style.visual.normal.foreground = Color::fromHex("#111827");
    style.visual.text_alignment = Alignment::Left;
    style.visual.font.size = 16.0;
    style.element.sizing.height = fixedHeight(height);
    style.element.padding.left = 12.0;
    style.element.padding.right = 12.0;
    style.element.padding.top = 4.0;
    style.element.padding.bottom = 4.0;

    return style;
}

constexpr std::array<const char*, 6> kPalette{
    "#F87171", "#FBBF24", "#34D399", "#60A5FA", "#A78BFA", "#F472B6",
};

} // namespace

int main() {
    auto& app = App::instance();
    auto* window = app.addWindow("row_layout_demo", "Row Layout Demo", {0, 0, 1000, 700});
    if (window == nullptr) {
        return 1;
    }

    auto& root = window->rootView();
    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.padding = {0.0, 0.0, 0.0, 0.0};
    root_style.background = Color::fromHex("#E5E7EB"); // makes row gaps visible
    root.setStyle(root_style);

    auto& container = root.addChild<ContainerView>();
    LayoutViewStyle container_style = container.style();
    container_style.element.sizing.width = grow();
    container_style.element.sizing.height = grow();
    container.setStyle(container_style);
    container.setScrollMode(ContainerScrollMode::Vertical);

    auto& row = container.addContent<RowLayout>();
    LayoutViewStyle row_style = row.style();
    // ContainerView assigns the visible content width; RowLayout computes its
    // own height from the arranged rows.
    row.setStyle(row_style);
    row.setColumns(12);
    row.setCellMinWidth(20.0);
    row.setCellMaxWidth(40.0);
    row.setHorizontalGap(6.0);
    row.setVerticalGap(12.0);

    int color = 0;
    std::vector<TextField*> labels;
    std::vector<std::string> base_texts;
    auto add = [&](int span, bool can_break, const std::string& text) {
        auto& label = row.add<TextField>(can_break, span);
        label.setText(text.c_str());
        label.setStyle(textFieldStyle(Color::fromHex(kPalette[color % kPalette.size()]), 32.0));
        labels.push_back(&label);
        base_texts.push_back(text);
        ++color;
    };

    add(12, false, "Venue name");
    add(6, false, "Type");
    add(6, true, "Company");
    row.nextRow();

    add(8, false, "Street");
    add(4, true, "Nr");
    row.nextRow();

    add(4, false, "Postal Code");
    add(8, true, "City");
    row.nextRow();

    add(6, false, "State");
    add(6, true, "Country");
    row.nextRow();

    add(6, true, "Language");
    add(3, true, "Language");
    add(3, true, "Language");

    row.nextRow();

    window->updateLayout();
    window->show();
    app.run();
    return 0;
}
