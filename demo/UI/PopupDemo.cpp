#include <Grain.hpp>

#include <memory>
#include <string>
#include <utility>
#include <vector>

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

class PopupDemoWindow {
  public:
    explicit PopupDemoWindow(App& app) {
        createStyles();

        window_ = app.addWindow("popup_demo", "Grain Popup Demo", {0, 0, 820, 700});
        if (window_ == nullptr) {
            return;
        }

        auto& root = window_->rootView();
        root.setStyle(styles_.viewStyle("root"));

        root.addChild<Label>("Native popup focus, dismissal, and screen-edge placement")
            .setStyle(styles_.componentStyle("label"));

        root.addChild<Label>("Move the window near each screen edge, then open a popup. "
                             "It flips when the opposite side fits and otherwise clamps.")
            .setStyle(styles_.componentStyle("label"));

        auto& slider = root.addChild<Slider>(0.0, 100.0, 40.0);
        slider.setStyle(styles_.componentStyle("slider"));

        keyboard_button_ = &root.addChild<Button>("Open keyboard-accepting popup");
        keyboard_button_->setStyle(styles_.componentStyle("button"));
        static_cast<void>(keyboard_button_->clicked.connect(
            [this] { showPopup(keyboard_popup_, *keyboard_button_, true); }));

        passive_button_ = &root.addChild<Button>("Open passive popup");
        passive_button_->setStyle(styles_.componentStyle("button"));
        static_cast<void>(passive_button_->clicked.connect(
            [this] { showPopup(passive_popup_, *passive_button_, false); }));

        menu_button_ = &root.addChild<Button>("Open keyboard menu");
        menu_button_->setStyle(styles_.componentStyle("button"));

        result_label_ = &root.addChild<Label>("Focus the slider, then Tab to a popup button. "
                                              "Escape closes; closing restores prior focus.");
        result_label_->setStyle(styles_.componentStyle("label"));

        PopupOptions menu_options;
        menu_options.accepts_keyboard_focus = true;
        menu_options.dismiss_on_outside_click = true;
        menu_options.offset_y = 6.0;

        std::vector<PopupItem> items{
            {.label = "First action", .tag = 1},
            {.label = "Disabled action", .status = PopupItemStatus::Disabled, .tag = 2},
            {.type = PopupItemType::Separator},
            {.label = "Selectable action",
             .status = PopupItemStatus::Selectable | PopupItemStatus::Selected,
             .tag = 3},
            {.label = "Last action", .tag = 4},
        };

        menu_popup_ = std::make_unique<MenuPopup>(*window_, std::move(items), Rectd{},
                                                  Sized{280, 210}, MenuPopupLayout{}, menu_options);
        static_cast<void>(menu_popup_->selected.connect([this](std::uint64_t tag) {
            if (result_label_ != nullptr) {
                result_label_->setText("Menu action " + std::to_string(tag) + " activated.");
            }
        }));

        static_cast<void>(menu_button_->clicked.connect([this] {
            menu_popup_->reposition(menu_button_->bounds());
            menu_popup_->show();
        }));

        if (!menu_popup_->isSupported()) {
            result_label_->setText(
                "Native popups are unsupported on this platform; showing one is a no-op.");
        }

        window_->updateLayout();
        window_->show();
    }

  private:
    UIStyles styles_;
    Window* window_ = nullptr;

    Button* keyboard_button_ = nullptr;
    Button* passive_button_ = nullptr;
    Button* menu_button_ = nullptr;
    Label* result_label_ = nullptr;

    // Destroy native popups before the parent window and styles.
    std::unique_ptr<Popup> keyboard_popup_;
    std::unique_ptr<Popup> passive_popup_;
    std::unique_ptr<MenuPopup> menu_popup_;

    void createStyles() {
        LayoutViewStyle root;
        root.direction = LayoutDirection::TopToBottom;
        root.element.padding = {24.0, 24.0, 24.0, 24.0};
        root.element.child_gap = 12.0;
        setGrow(root.element.sizing.width);
        setGrow(root.element.sizing.height);
        styles_.defineViewStyle("root", root);

        LayoutComponentStyle label;
        label.element.sizing.width.type = LayoutSizingType::Grow;
        styles_.defineComponentStyle("label", label);

        LayoutComponentStyle button;
        button.element.padding = {12.0, 12.0, 8.0, 8.0};
        button.element.sizing.width.min_value = 300.0;
        setFixedSize(button.element.sizing.height, 38.0);
        styles_.defineComponentStyle("button", button);

        LayoutComponentStyle slider;
        slider.element.padding = {8.0, 8.0, 8.0, 8.0};
        setFixedSize(slider.element.sizing.width, 300.0);
        setFixedSize(slider.element.sizing.height, 36.0);
        styles_.defineComponentStyle("slider", slider);

        LayoutComponentStyle popup_button;
        popup_button.element.padding = {10.0, 10.0, 6.0, 6.0};
        setFixedSize(popup_button.element.sizing.height, 34.0);
        styles_.defineComponentStyle("popup-button", popup_button);

        LayoutComponentStyle popup_slider;
        popup_slider.element.padding = {8.0, 8.0, 8.0, 8.0};
        setFixedSize(popup_slider.element.sizing.height, 34.0);
        styles_.defineComponentStyle("popup-slider", popup_slider);
    }

    auto makePopup(const Rectd& anchor, bool accepts_keyboard_focus, std::unique_ptr<Popup>* owner)
        -> std::unique_ptr<Popup> {
        auto content = std::make_unique<View>();

        auto& label = content->addChild<Label>(
            accepts_keyboard_focus ? "Keyboard focus is inside this popup."
                                   : "This popup leaves keyboard focus in the parent.");
        label.setStyle(styles_.componentStyle("label"));

        auto& close = content->addChild<Button>("Close popup");
        close.setStyle(styles_.componentStyle("popup-button"));
        static_cast<void>(close.clicked.connect([owner] {
            if (*owner != nullptr) {
                (*owner)->hide();
            }
        }));

        auto& slider = content->addChild<Slider>(0.0, 100.0, 25.0);
        slider.setStyle(styles_.componentStyle("popup-slider"));

        PopupOptions options;
        options.accepts_keyboard_focus = accepts_keyboard_focus;
        options.dismiss_on_outside_click = true;
        options.placement = PopupPlacement::Below;
        options.alignment = PopupAlignment::Start;
        options.offset_y = 6.0;

        auto popup =
            std::make_unique<Popup>(*window_, std::move(content), anchor, Sized{360, 190}, options);

        LayoutViewStyle content_style;
        content_style.direction = LayoutDirection::TopToBottom;
        content_style.element.padding = {16.0, 16.0, 16.0, 16.0};
        content_style.element.child_gap = 10.0;
        popup->setContentStyle(content_style);

        return popup;
    }

    void showPopup(std::unique_ptr<Popup>& popup, const Button& anchor,
                   bool accepts_keyboard_focus) {
        if (popup == nullptr) {
            popup = makePopup(anchor.bounds(), accepts_keyboard_focus, &popup);
        }

        popup->reposition(anchor.bounds());
        popup->show();
    }
};

} // namespace

int main() {
    auto& app = App::instance();
    PopupDemoWindow demo(app);
    app.run();
    return 0;
}
