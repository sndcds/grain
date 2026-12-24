#include <Grain.hpp>

#include <algorithm>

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

class FocusCanvasView final : public View {
  public:
    FocusCanvasView() {
        // Views opt in when they have meaningful keyboard interaction.
        setCanGetFocus(true);
    }

    void drawContent(GraphicContext& gc, const Rectd& dirty_rect) override {
        (void)dirty_rect;

        const Rectd local_bounds{0.0, 0.0, bounds().width, bounds().height};

        gc.setFillColor(focused() ? Color{0.88f, 0.94f, 1.0f, 1.0f}
                                  : Color{1.0f, 1.0f, 1.0f, 1.0f});
        gc.fillRect(local_bounds);

        const Vec2d center{local_bounds.centerX() + offset_.x, local_bounds.centerY() + offset_.y};

        gc.setFillColor({0.12f, 0.35f, 0.75f, 1.0f});
        gc.fillCircle(center, 18.0);
    }

    auto onKeyEvent(const Event& event) -> bool override {
        if (event.type_ != EventType::KeyDown) {
            return false;
        }

        double dx = 0.0;
        double dy = 0.0;

        switch (event.key_) {
        case KeyCode::Left:
            dx = -12.0;
            break;
        case KeyCode::Right:
            dx = 12.0;
            break;
        case KeyCode::Up:
            dy = -12.0;
            break;
        case KeyCode::Down:
            dy = 12.0;
            break;
        case KeyCode::Home:
            offset_ = {};
            requestRedraw();
            return true;
        default:
            return false;
        }

        const double max_x = std::max(0.0, bounds().width * 0.5 - 24.0);
        const double max_y = std::max(0.0, bounds().height * 0.5 - 24.0);

        offset_.x = std::clamp(offset_.x + dx, -max_x, max_x);
        offset_.y = std::clamp(offset_.y + dy, -max_y, max_y);

        requestRedraw();
        return true;
    }

  private:
    Vec2d offset_{};
};

void createStyles(UIStyles& styles) {
    LayoutViewStyle root;
    root.direction = LayoutDirection::TopToBottom;
    root.element.padding = {24.0, 24.0, 24.0, 24.0};
    root.element.child_gap = 12.0;
    setGrow(root.element.sizing.width);
    setGrow(root.element.sizing.height);
    styles.defineViewStyle("root", root);

    LayoutViewStyle row;
    row.direction = LayoutDirection::LeftToRight;
    row.element.child_gap = 12.0;
    setGrow(row.element.sizing.width);
    setFixedSize(row.element.sizing.height, 48.0);
    styles.defineViewStyle("row", row);

    LayoutComponentStyle label;
    label.element.sizing.width.type = LayoutSizingType::Grow;
    styles.defineComponentStyle("label", label);

    LayoutComponentStyle button;
    button.element.padding = {12.0, 12.0, 8.0, 8.0};
    button.element.sizing.width.min_value = 120.0;
    setFixedSize(button.element.sizing.height, 36.0);
    styles.defineComponentStyle("button", button);

    LayoutComponentStyle slider;
    slider.element.padding = {8.0, 8.0, 8.0, 8.0};
    setFixedSize(slider.element.sizing.width, 280.0);
    setFixedSize(slider.element.sizing.height, 36.0);
    styles.defineComponentStyle("slider", slider);

    LayoutComponentStyle text_field;
    text_field.element.padding = {8.0, 8.0, 8.0, 8.0};
    setFixedSize(text_field.element.sizing.width, 320.0);
    setFixedSize(text_field.element.sizing.height, 36.0);
    styles.defineComponentStyle("text-field", text_field);

    LayoutViewStyle canvas;
    canvas.element.padding = {8.0, 8.0, 8.0, 8.0};
    setGrow(canvas.element.sizing.width);
    setFixedSize(canvas.element.sizing.height, 180.0);
    canvas.element.focus.color = {1.0f, 0.45f, 0.08f, 1.0f};
    canvas.element.focus.line_width = 3.0;
    canvas.element.focus.inset = 2.0;
    styles.defineViewStyle("canvas", canvas);
}

class FocusDemoWindow {
  public:
    explicit FocusDemoWindow(App& app) {
        createStyles(styles_);

        window_ = app.addWindow("focus_demo", "Grain Focus Demo", {0, 0, 960, 640});

        if (window_ == nullptr) {
            return;
        }

        auto& root = window_->rootView();
        root.setStyle(styles_.viewStyle("root"));

        root.addChild<Label>("Keyboard focus and Tab navigation")
            .setStyle(styles_.componentStyle("label"));

        root.addChild<Label>(
                "Tab / Shift+Tab moves focus. Labels and disabled controls are skipped.")
            .setStyle(styles_.componentStyle("label"));

        root.addChild<Label>(
                "focusOrder (lowest first): Second -> First -> Slider -> Text field -> View; "
                "equal values retain tree order.")
            .setStyle(styles_.componentStyle("label"));

        auto& button_row = root.addChild<View>();
        button_row.setStyle(styles_.viewStyle("row"));

        auto& first_button = button_row.addChild<Button>("First button");
        first_button.setStyle(styles_.componentStyle("button"));
        first_button.setFocusOrder(20);

        auto& second_button = button_row.addChild<Button>("Second button");
        second_button.setStyle(styles_.componentStyle("button"));
        second_button.setFocusOrder(10);

        auto& disabled_button = button_row.addChild<Button>("Disabled button");
        disabled_button.setStyle(styles_.componentStyle("button"));
        disabled_button.setFocusOrder(25);
        disabled_button.setEnabled(false);

        auto& input_row = root.addChild<View>();
        input_row.setStyle(styles_.viewStyle("row"));

        auto& slider = input_row.addChild<Slider>(0.0, 100.0, 35.0);
        slider.setStyle(styles_.componentStyle("slider"));
        slider.setFocusOrder(30);

        auto& text_field = input_row.addChild<TextField>();
        text_field.setStyle(styles_.componentStyle("text-field"));
        text_field.setFocusOrder(40);
        text_field.setText("Editable text");

        root.addChild<Label>("Focusable View: use the arrow keys to move the dot; Home resets it.")
            .setStyle(styles_.componentStyle("label"));

        auto& canvas = root.addChild<FocusCanvasView>();
        canvas.setStyle(styles_.viewStyle("canvas"));
        canvas.setFocusOrder(50);

        root.addChild<Label>("Blue outline: Component focus   |   Orange outline: View focus")
            .setStyle(styles_.componentStyle("label"));

        window_->updateLayout();
        window_->show();

        // Start with a visible example of the focus indication. The second
        // button has the lowest order among the eligible elements.
        Event initial_tab;
        initial_tab.type_ = EventType::KeyDown;
        initial_tab.key_ = KeyCode::Tab;
        root.handleKeyEvent(initial_tab);
    }

  private:
    // Styles must outlive all Views and Components using them.
    UIStyles styles_;
    Window* window_ = nullptr;
};

} // namespace

int main() {
    auto& app = App::instance();
    FocusDemoWindow demo(app);
    app.run();
    return 0;
}
