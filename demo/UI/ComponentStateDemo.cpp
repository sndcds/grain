#include <Grain.hpp>

#include <grain/Image/Image.hpp>
#include <grain/UI/CheckBox.hpp>
#include <grain/UI/ComboBox.hpp>
#include <grain/UI/ImageView.hpp>
#include <grain/UI/PopUpButton.hpp>
#include <grain/UI/ProgressIndicator.hpp>
#include <grain/UI/RadioButton.hpp>
#include <grain/UI/SearchField.hpp>
#include <grain/UI/SelectionModel.hpp>

#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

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

struct DemoStyles {
    LayoutViewStyle root;
    LayoutViewStyle row;
    LayoutViewStyle editor_row;
    LayoutViewStyle content;
    LayoutViewStyle viewport;
    LayoutViewStyle editor;

    LayoutComponentStyle label;
    LayoutComponentStyle caption;
    LayoutComponentStyle button;
    LayoutComponentStyle slider;
    LayoutComponentStyle toggle;
    LayoutComponentStyle progress;
    LayoutComponentStyle image;
    LayoutComponentStyle field;
    LayoutComponentStyle search_field;
    LayoutComponentStyle menu_item;
    LayoutComponentStyle separator;

    DemoStyles() {
        root.direction = LayoutDirection::TopToBottom;
        root.element.padding = {18.0, 18.0, 18.0, 18.0};
        root.element.child_gap = 10.0;
        setGrow(root.element.sizing.width);
        setGrow(root.element.sizing.height);

        row.direction = LayoutDirection::LeftToRight;
        row.element.child_gap = 10.0;
        setGrow(row.element.sizing.width);
        setFixedSize(row.element.sizing.height, 42.0);

        editor_row.direction = LayoutDirection::LeftToRight;
        editor_row.element.child_gap = 12.0;
        setGrow(editor_row.element.sizing.width);
        setFixedSize(editor_row.element.sizing.height, 124.0);

        content.direction = LayoutDirection::TopToBottom;
        content.element.padding = {12.0, 12.0, 12.0, 12.0};
        content.element.child_gap = 10.0;
        setGrow(content.element.sizing.width);
        setGrow(content.element.sizing.height);

        setGrow(viewport.element.sizing.width);
        setGrow(viewport.element.sizing.height);

        editor.element.padding = {4.0, 4.0, 4.0, 4.0};
        setFixedSize(editor.element.sizing.width, 760.0);
        setFixedSize(editor.element.sizing.height, 112.0);

        label.visual = defaultLabelVisualStyle();
        label.element.sizing.width.type = LayoutSizingType::Grow;
        setFixedSize(label.element.sizing.height, 30.0);

        caption = label;
        setFixedSize(caption.element.sizing.width, 150.0);

        button.visual = defaultButtonVisualStyle();
        button.element.padding = {10.0, 10.0, 6.0, 6.0};
        setFixedSize(button.element.sizing.width, 150.0);
        setFixedSize(button.element.sizing.height, 34.0);

        slider.visual = defaultSliderVisualStyle();
        slider.element.padding = {8.0, 8.0, 8.0, 8.0};
        setFixedSize(slider.element.sizing.width, 190.0);
        setFixedSize(slider.element.sizing.height, 34.0);

        toggle.visual = defaultToggleVisualStyle();
        toggle.element.padding = {8.0, 8.0, 4.0, 4.0};
        setFixedSize(toggle.element.sizing.width, 180.0);
        setFixedSize(toggle.element.sizing.height, 34.0);

        progress.visual = defaultProgressIndicatorVisualStyle();
        progress.element.padding = {0.0, 0.0, 13.0, 13.0};
        setFixedSize(progress.element.sizing.width, 220.0);
        setFixedSize(progress.element.sizing.height, 34.0);

        image.visual = defaultImageViewVisualStyle();
        image.element.padding = {4.0, 4.0, 4.0, 4.0};
        setFixedSize(image.element.sizing.width, 180.0);
        setFixedSize(image.element.sizing.height, 100.0);

        field.visual = defaultTextFieldVisualStyle();
        field.element.padding = {8.0, 8.0, 6.0, 6.0};
        setFixedSize(field.element.sizing.width, 230.0);
        setFixedSize(field.element.sizing.height, 36.0);

        search_field = field;
        search_field.visual = defaultSearchFieldVisualStyle();

        menu_item.visual = defaultMenuItemVisualStyle();
        menu_item.element.padding = {8.0, 8.0, 4.0, 4.0};
        setFixedSize(menu_item.element.sizing.width, 175.0);
        setFixedSize(menu_item.element.sizing.height, 34.0);

        separator.visual = defaultMenuSeparatorVisualStyle();
        setFixedSize(separator.element.sizing.width, 60.0);
        setFixedSize(separator.element.sizing.height, 9.0);
    }
};

class FailingClipboard final : public TextEditorClipboard {
  public:
    auto write(const TextEditorClipboardContent& content) -> bool override {
        (void)content;
        return false;
    }

    auto read() const -> std::optional<TextEditorClipboardContent> override {
        return std::nullopt;
    }
};

auto addButton(View& row, const DemoStyles& styles, const std::string& title) -> Button& {
    auto& button = row.addChild<Button>(title);
    button.setStyle(styles.button);
    return button;
}

auto addField(View& row, const DemoStyles& styles, const std::string& text) -> TextField& {
    auto& field = row.addChild<TextField>();
    field.setStyle(styles.field);
    field.setText(text.c_str());
    return field;
}

auto demoItem(SelectionItemId id, const char* label, bool enabled = true) -> SelectionItem {
    SelectionItem result;
    result.id = id;
    result.label = label;
    result.enabled = enabled;
    return result;
}

auto addEditorRow(View& content, const DemoStyles& styles, const std::string& caption,
                  const std::string& text, bool editable = true) -> TextEditor& {
    auto& row = content.addChild<View>();
    row.setStyle(styles.editor_row);
    row.addChild<Label>(caption).setStyle(styles.caption);

    auto& editor = row.addChild<TextEditor>();
    editor.setStyle(styles.editor);
    Text::TextDocument document;
    document.assign(text);
    editor.setDocument(std::move(document));
    editor.setEditable(editable);
    return editor;
}

auto makeDemoImage() -> std::shared_ptr<const Image> {
    constexpr std::uint32_t width = 96;
    constexpr std::uint32_t height = 48;
    auto image = std::make_shared<Image>();
    if (!image->create(width, height, 4, Image::PixelType::UInt8)) {
        return nullptr;
    }

    for (std::uint32_t y = 0; y < height; ++y) {
        for (std::uint32_t x = 0; x < width; ++x) {
            const auto red = static_cast<std::uint8_t>(255 * x / (width - 1));
            const auto green = static_cast<std::uint8_t>(255 * y / (height - 1));
            const auto blue = static_cast<std::uint8_t>(255 - red / 2);
            static_cast<void>(image->setPixel(x, y, 0, red));
            static_cast<void>(image->setPixel(x, y, 1, green));
            static_cast<void>(image->setPixel(x, y, 2, blue));
            static_cast<void>(image->setPixel(x, y, 3, std::uint8_t{255}));
        }
    }
    return image;
}

auto zoomText(const Viewport& viewport) -> std::string {
    return "Zoom " + std::to_string(static_cast<int>(std::round(viewport.zoom() * 100.0))) + "%";
}

} // namespace

int main() {
    auto& app = App::instance();
    auto* window =
        app.addWindow("component_state_demo", "Grain Component State Demo", {0, 0, 1100, 760});
    if (window == nullptr) {
        return 1;
    }

    DemoStyles styles;
    auto& root = window->rootView();
    root.setStyle(styles.root);

    root.addChild<Label>("Component state gallery and interactive controls").setStyle(styles.label);
    auto& status = root.addChild<Label>("Ready");
    status.setStyle(styles.label);

    auto& toolbar = root.addChild<View>();
    toolbar.setStyle(styles.row);

    auto& viewport = root.addChild<Viewport>();
    viewport.setStyle(styles.viewport);
    viewport.setContentSize({1000.0, 2300.0});

    auto& zoom_out = addButton(toolbar, styles, "Zoom out");
    auto& zoom_label = toolbar.addChild<Label>(zoomText(viewport));
    zoom_label.setStyle(styles.caption);
    auto& zoom_in = addButton(toolbar, styles, "Zoom in");
    auto& zoom_reset = addButton(toolbar, styles, "Reset zoom");

    static_cast<void>(zoom_out.clicked.connect([&viewport, &zoom_label]() {
        viewport.setZoom(viewport.zoom() / 1.2);
        zoom_label.setText(zoomText(viewport));
    }));
    static_cast<void>(zoom_in.clicked.connect([&viewport, &zoom_label]() {
        viewport.setZoom(viewport.zoom() * 1.2);
        zoom_label.setText(zoomText(viewport));
    }));
    static_cast<void>(zoom_reset.clicked.connect([&viewport, &zoom_label]() {
        viewport.resetZoom();
        zoom_label.setText(zoomText(viewport));
    }));

    auto& content = viewport.contentView();
    content.setStyle(styles.content);

    content.addChild<Label>("Interactive: hover, click, Tab, edit, and scroll")
        .setStyle(styles.label);
    auto& interactive = content.addChild<View>();
    interactive.setStyle(styles.row);
    auto& click_me = addButton(interactive, styles, "Click me");
    static_cast<void>(click_me.clicked.connect([&status]() { status.setText("Button clicked"); }));

    auto& interactive_slider = interactive.addChild<Slider>(0, 100, 40);
    interactive_slider.setStyle(styles.slider);
    interactive_slider.setStep(FixValue(5));
    static_cast<void>(interactive_slider.valueChanged.connect([&status](FixValue value) {
        status.setText("Slider value: " +
                       std::to_string(static_cast<int>(value.asDouble())));
    }));
    auto& interactive_field = addField(interactive, styles, "Edit me");
    static_cast<void>(interactive_field.textChanged.connect([&status, &interactive_field]() {
        status.setText("TextField graphemes: " + std::to_string(interactive_field.textLength()));
    }));
    addButton(interactive, styles, "Disabled").setEnabled(false);

    content.addChild<Label>("Button states: normal, hovered, pressed, focused, disabled, hidden")
        .setStyle(styles.label);
    auto& button_states = content.addChild<View>();
    button_states.setStyle(styles.row);
    addButton(button_states, styles, "Normal");
    addButton(button_states, styles, "Hovered").setHovered(true);
    addButton(button_states, styles, "Pressed").setPressed(true);
    addButton(button_states, styles, "Focused").setFocused(true);
    addButton(button_states, styles, "Disabled").setEnabled(false);
    addButton(button_states, styles, "Hidden").setVisible(false);

    content.addChild<Label>("Label and TextField states").setStyle(styles.label);
    auto& label_states = content.addChild<View>();
    label_states.setStyle(styles.row);
    label_states.addChild<Label>("Normal label").setStyle(styles.label);
    label_states.addChild<Label>("").setStyle(styles.caption);
    label_states.addChild<Label>("Empty label above").setStyle(styles.label);

    auto& field_states = content.addChild<View>();
    field_states.setStyle(styles.row);
    addField(field_states, styles, "Normal");
    addField(field_states, styles, "");
    auto& password = addField(field_states, styles, "secret");
    password.setPasswordMode(true);

    auto& field_error_states = content.addChild<View>();
    field_error_states.setStyle(styles.row);
    addField(field_error_states, styles, "Disabled").setEnabled(false);
    addField(field_error_states, styles, "Read only").setEditable(false);
    auto& invalid_field = addField(field_error_states, styles, "Valid");
    invalid_field.setText("\xFF");
    field_error_states.addChild<Label>("Invalid UTF-8 rejected; text preserved")
        .setStyle(styles.label);

    content.addChild<Label>("SearchField: Enter submits, Escape cancels, and icons are clickable")
        .setStyle(styles.label);
    auto& search_states = content.addChild<View>();
    search_states.setStyle(styles.row);
    auto& search = search_states.addChild<SearchField>();
    search.setStyle(styles.search_field);
    search.setText("grain");
    static_cast<void>(search.searchSubmitted.connect([&status, &search]() {
        status.setText("Search submitted: " + std::string(search.text().view()));
    }));
    static_cast<void>(
        search.searchCleared.connect([&status]() { status.setText("Search cleared"); }));
    static_cast<void>(
        search.searchCancelled.connect([&status]() { status.setText("Search cancelled"); }));
    auto& search_placeholder = search_states.addChild<SearchField>();
    search_placeholder.setStyle(styles.search_field);
    auto& search_read_only = search_states.addChild<SearchField>();
    search_read_only.setStyle(styles.search_field);
    search_read_only.setText("Read only");
    search_read_only.setEditable(false);
    auto& search_disabled = search_states.addChild<SearchField>();
    search_disabled.setStyle(styles.search_field);
    search_disabled.setText("Disabled");
    search_disabled.setEnabled(false);

    content.addChild<Label>("PopUpButton and ComboBox: shared models, keyboard, and popup focus")
        .setStyle(styles.label);
    SelectionModel popup_model;
    static_cast<void>(
        popup_model.setItems({demoItem(1, "Small"), demoItem(2, "Medium"), demoItem(3, "Large")}));
    static_cast<void>(popup_model.select(2));
    SelectionModel combo_model;
    static_cast<void>(
        combo_model.setItems({demoItem(1, "Red"), demoItem(2, "Green"), demoItem(3, "Blue")}));
    static_cast<void>(combo_model.select(2));

    auto& popup_states = content.addChild<View>();
    popup_states.setStyle(styles.row);
    auto& popup_button = popup_states.addChild<PopUpButton>(popup_model, "Choose size");
    popup_button.setStyle(styles.button);
    static_cast<void>(popup_button.activated.connect([&status, &popup_model](SelectionItemId id) {
        const auto* selected = popup_model.findItem(id);
        status.setText("PopUpButton: " +
                       (selected != nullptr ? selected->label : std::string("Unknown")));
    }));
    auto& disabled_popup = popup_states.addChild<PopUpButton>(popup_model, "Size");
    disabled_popup.setStyle(styles.button);
    disabled_popup.setEnabled(false);

    auto& combo = popup_states.addChild<ComboBox>(combo_model);
    combo.setStyle(styles.field);
    static_cast<void>(combo.activated.connect([&status, &combo_model](SelectionItemId id) {
        const auto* selected = combo_model.findItem(id);
        status.setText("ComboBox: " +
                       (selected != nullptr ? selected->label : std::string("Unknown")));
    }));

    auto& combo_states = content.addChild<View>();
    combo_states.setStyle(styles.row);
    auto& read_only_combo = combo_states.addChild<ComboBox>(combo_model);
    read_only_combo.setStyle(styles.field);
    read_only_combo.setEditable(false);
    auto& disabled_combo = combo_states.addChild<ComboBox>(combo_model);
    disabled_combo.setStyle(styles.field);
    disabled_combo.setEnabled(false);
    combo_states.addChild<Label>("Edit text or use Alt+Down; read-only uses button activation")
        .setStyle(styles.label);

    content.addChild<Label>("Slider and menu item states").setStyle(styles.label);
    auto& slider_states = content.addChild<View>();
    slider_states.setStyle(styles.row);
    auto& normal_slider = slider_states.addChild<Slider>(0, 10, 5);
    normal_slider.setStyle(styles.slider);
    auto& focused_slider = slider_states.addChild<Slider>(0, 10, 5);
    focused_slider.setStyle(styles.slider);
    focused_slider.setFocused(true);
    auto& disabled_slider = slider_states.addChild<Slider>(0, 10, 5);
    disabled_slider.setStyle(styles.slider);
    disabled_slider.setEnabled(false);
    auto& invalid_slider = slider_states.addChild<Slider>(0, 1, FixValue(0.5));
    invalid_slider.setStyle(styles.slider);
    invalid_slider.setRange(FixValue(10), FixValue(0));
    slider_states.addChild<Label>("Reversed range normalized").setStyle(styles.label);

    auto& menu_states = content.addChild<View>();
    menu_states.setStyle(styles.row);
    auto& normal_item = menu_states.addChild<UIMenuItem>("Menu normal");
    normal_item.setStyle(styles.menu_item);
    auto& active_item = menu_states.addChild<UIMenuItem>("Menu active");
    active_item.setStyle(styles.menu_item);
    active_item.setActive(true);
    auto& selected_item = menu_states.addChild<UIMenuItem>("Selected", nullptr, true, true);
    selected_item.setStyle(styles.menu_item);
    auto& disabled_item = menu_states.addChild<UIMenuItem>("Disabled");
    disabled_item.setStyle(styles.menu_item);
    disabled_item.setEnabled(false);
    menu_states.addChild<UIMenuSeparator>().setStyle(styles.separator);

    content.addChild<Label>("ImageView states: shared pixels, empty, and disabled")
        .setStyle(styles.label);
    auto& image_states = content.addChild<View>();
    image_states.setStyle(styles.row);
    auto demo_image = makeDemoImage();
    auto& normal_image = image_states.addChild<ImageView>(demo_image);
    normal_image.setStyle(styles.image);
    normal_image.setAccessibilityLabel("Generated color gradient");
    auto& empty_image = image_states.addChild<ImageView>();
    empty_image.setStyle(styles.image);
    auto& disabled_image = image_states.addChild<ImageView>(demo_image);
    disabled_image.setStyle(styles.image);
    disabled_image.setAccessibilityLabel("Disabled gradient image");
    disabled_image.setEnabled(false);

    content.addChild<Label>("CheckBox states and activation").setStyle(styles.label);
    auto& checkbox_states = content.addChild<View>();
    checkbox_states.setStyle(styles.row);
    auto& unchecked_box = checkbox_states.addChild<CheckBox>("Unchecked");
    unchecked_box.setStyle(styles.toggle);
    auto& checked_box = checkbox_states.addChild<CheckBox>("Checked");
    checked_box.setStyle(styles.toggle);
    checked_box.setChecked(true);
    static_cast<void>(checked_box.clicked.connect([&status, &checked_box]() {
        status.setText(checked_box.checked() ? "Feature enabled" : "Feature disabled");
    }));
    auto& hovered_box = checkbox_states.addChild<CheckBox>("Hovered");
    hovered_box.setStyle(styles.toggle);
    hovered_box.setHovered(true);
    auto& pressed_box = checkbox_states.addChild<CheckBox>("Pressed");
    pressed_box.setStyle(styles.toggle);
    pressed_box.setPressed(true);

    auto& toggle_group_row = content.addChild<View>();
    toggle_group_row.setStyle(styles.row);
    auto& focused_box = toggle_group_row.addChild<CheckBox>("Focused");
    focused_box.setStyle(styles.toggle);
    focused_box.setFocused(true);
    auto& disabled_box = toggle_group_row.addChild<CheckBox>("Disabled");
    disabled_box.setStyle(styles.toggle);
    disabled_box.setChecked(true);
    disabled_box.setEnabled(false);
    auto& radio_a = toggle_group_row.addChild<RadioButton>("Radio A");
    radio_a.setStyle(styles.toggle);
    radio_a.setChecked(true);
    auto& radio_b = toggle_group_row.addChild<RadioButton>("Radio B");
    radio_b.setStyle(styles.toggle);
    auto& radio_c = toggle_group_row.addChild<RadioButton>("Radio C");
    radio_c.setStyle(styles.toggle);
    for (auto* radio : {&radio_a, &radio_b, &radio_c}) {
        static_cast<void>(radio->clicked.connect(
            [&status, radio]() { status.setText(radio->title() + " selected"); }));
    }

    content.addChild<Label>("ProgressIndicator: interactive, disabled, and invalid range")
        .setStyle(styles.label);
    auto& progress_states = content.addChild<View>();
    progress_states.setStyle(styles.row);
    auto& progress = progress_states.addChild<ProgressIndicator>(0.0, 100.0, 35.0);
    progress.setStyle(styles.progress);
    progress.setAccessibilityLabel("Interactive progress");
    auto& disabled_progress = progress_states.addChild<ProgressIndicator>(0.0, 100.0, 70.0);
    disabled_progress.setStyle(styles.progress);
    disabled_progress.setAccessibilityLabel("Disabled progress");
    disabled_progress.setEnabled(false);
    auto& invalid_progress = progress_states.addChild<ProgressIndicator>(0.0, 1.0, 0.5);
    invalid_progress.setStyle(styles.progress);
    invalid_progress.setAccessibilityLabel("Invalid range progress");
    invalid_progress.setAccessibilityHint("Invalid range rejected; previous value preserved");
    invalid_progress.setRange(10.0, 0.0);
    auto& increase_progress = addButton(progress_states, styles, "+10");
    static_cast<void>(increase_progress.clicked.connect([&status, &progress]() {
        progress.setValue(progress.value() + 10.0);
        status.setText("Progress: " + std::to_string(static_cast<int>(progress.value())) + "%");
    }));

    content.addChild<Label>("TextEditor, TextEditorView, and ParagraphLayoutView states")
        .setStyle(styles.label);
    addEditorRow(content, styles, "Editable", "Editable rich text\nSecond line");
    addEditorRow(content, styles, "Read only", "Read-only document", false);
    addEditorRow(content, styles, "Empty", "");

    auto& view_row = content.addChild<View>();
    view_row.setStyle(styles.editor_row);
    view_row.addChild<Label>("Document view").setStyle(styles.caption);
    auto& editor_view = view_row.addChild<TextEditorView>();
    editor_view.setStyle(styles.editor);
    Text::TextDocument view_document;
    view_document.assign("TextEditorView containing ParagraphLayoutView");
    editor_view.setDocument(std::move(view_document));
    editor_view.setLayoutWidth(740.0);

    content.addChild<Label>("Error handling uses deterministic doubles; no real clipboard is read")
        .setStyle(styles.label);
    auto& failing_editor = addEditorRow(content, styles, "Clipboard error", "Preserved");
    auto failing_clipboard = std::make_shared<FailingClipboard>();
    failing_editor.setClipboard(failing_clipboard);
    failing_editor.controller().selectAll();
    const bool cut_succeeded = failing_editor.cutSelection();
    content
        .addChild<Label>(cut_succeeded ? "Unexpected clipboard success"
                                       : "Simulated clipboard failure; document preserved")
        .setStyle(styles.label);

    content
        .addChild<Label>("Use the toolbar to zoom this Viewport and scroll to inspect every state.")
        .setStyle(styles.label);

    window->updateLayout();
    window->show();

    Event initial_tab;
    initial_tab.type_ = EventType::KeyDown;
    initial_tab.key_ = KeyCode::Tab;
    root.handleKeyEvent(initial_tab);

    app.run();

    // Popup controls borrow their models. Tear down the hierarchy while the
    // main-scope models and all demo callbacks are still alive.
    window->setRootView(nullptr);
    return 0;
}
