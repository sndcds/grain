#include <Grain.hpp>

#include <string>

using namespace Grain;

namespace {

void setFixedSize(LayoutSizingAxis& axis, double value) {
    axis.type = LayoutSizingType::Fixed;
    axis.value = value;
    axis.min_value = value;
    axis.max_value = value;
}

void setGrow(LayoutSizingAxis& axis) {
    axis.type = LayoutSizingType::Grow;
    axis.value = 1.0;
}

} // namespace

int main() {
    auto& app = App::instance();
    auto* window = app.addWindow("text_field_demo", "Grain TextField Demo", {0, 0, 900, 620});
    if (window == nullptr) {
        return 1;
    }

    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.padding = {24.0, 24.0, 24.0, 24.0};
    root_style.element.child_gap = 12.0;
    setGrow(root_style.element.sizing.width);
    setGrow(root_style.element.sizing.height);

    LayoutComponentStyle label_style;
    label_style.element.sizing.width.type = LayoutSizingType::Grow;

    LayoutComponentStyle field_style;
    field_style.element.padding = {8.0, 8.0, 8.0, 8.0};
    setFixedSize(field_style.element.sizing.width, 560.0);
    setFixedSize(field_style.element.sizing.height, 40.0);

    auto& root = window->rootView();
    root.setStyle(root_style);

    root.addChild<Label>("Grapheme editing, undo/redo, blinking, password, and IME")
        .setStyle(label_style);
    root.addChild<Label>("Arrows move by grapheme. Shift selects. Command/Ctrl+Z undoes; "
                         "Shift+Command/Ctrl+Z or Ctrl+Y redoes. Consecutive typing is grouped.")
        .setStyle(label_style);
    root.addChild<Label>("Try dead keys or another input method: marked text is underlined. "
                         "Enter commits one undo step; Escape cancels without a net change.")
        .setStyle(label_style);

    auto& text = root.addChild<TextField>();
    text.setStyle(field_style);
    text.setText("Ame\u0301lie 👨‍👩‍👧‍👦🇫🇷");

    auto& password = root.addChild<TextField>();
    password.setStyle(field_style);
    password.setInfoText("Password (copy/cut disabled)");
    password.setText("");
    password.enablePasswordMode();

    auto& numeric = root.addChild<TextField>();
    numeric.setStyle(field_style);
    numeric.setValueRangeReal64(0.0, 100.0);
    numeric.setStepReal64(1.0, 5.0);
    numeric.setValue(FixValue(10));

    auto& status = root.addChild<Label>("Ready");
    status.setStyle(label_style);

    static_cast<void>(text.textChanged.connect([&text, &status] {
        status.setText("Grapheme clusters: " + std::to_string(text.textLength()));
    }));

    root.addChild<Label>("The password field masks one bullet per grapheme and denies copy/cut. "
                         "The numeric field keeps range, step, and big-step behavior.")
        .setStyle(label_style);

    window->updateLayout();
    window->show();

    Event initial_tab;
    initial_tab.type_ = EventType::KeyDown;
    initial_tab.key_ = KeyCode::Tab;
    root.handleKeyEvent(initial_tab);

    app.run();
    return 0;
}
