#include "Demo.hpp"

#include "ContentPage.hpp"
#include "PageFactories.hpp"

#include <grain/Platform/App.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/View.hpp>

#include <utility>

namespace Grain::UserInterfaceDemo {

Demo::Demo(App& app) : app_(&app) {
    window_ = app.addWindow("user_interface_demo", "Grain User Interface Demo", {0, 0, 1100, 720});
    if (window_ == nullptr) {
        return;
    }

    // This demo intentionally has no native close path. Fail explicitly on
    // backends that cannot enforce that policy instead of silently ignoring it.
    close_control_disabled_ = window_->setCloseEnabled(false);
    if (!close_control_disabled_) {
        return;
    }

    auto& root = window_->rootView();
    root.setStyle(styles_.root);

    sidebar_ = &root.addChild<View>();
    sidebar_->setStyle(styles_.sidebar);
    auto& separator = root.addChild<View>();
    separator.setStyle(styles_.window_separator);
    separator.setAccessibilityHidden(true);
    content_ = &root.addChild<View>();
    content_->setStyle(styles_.content);

    auto& heading = sidebar_->addChild<Label>("UI ELEMENTS");
    heading.setStyle(styles_.sidebar_title);

    addPage("Label", makeLabelPage);
    addPage("Button", makeButtonPage);
    addPage("CheckBox", makeCheckBoxPage);
    addPage("Toggle", makeTogglePage);
    addPage("RadioButton", makeRadioButtonPage);
    addPage("Slider", makeSliderPage);
    addPage("AngleDial", makeAngleDialPage);
    addPage("Knob", makeKnobPage);
    addPage("GradientControl", makeGradientControlPage);
    addPage("LevelCurveControl", makeLevelCurveControlPage);
    addPage("BezierCurveControl", makeBezierCurveControlPage);
    addPage("ProgressIndicator", makeProgressIndicatorPage);

    // Cross-axis Percent sizing is resolved when the vertical stack has a
    // flexible main-axis child. Keep the spacer invisible and out of accessibility.
    auto& spacer = sidebar_->addChild<View>();
    spacer.setStyle(styles_.sidebar_spacer);
    spacer.setAccessibilityHidden(true);

    auto& quit = sidebar_->addChild<Button>("Quit");
    quit.setStyle(styles_.sidebar_button);
    static_cast<void>(quit.clicked.connect([this] {
        if (app_ != nullptr) {
            app_->quit();
        }
    }));

    showPage(0);

    window_->updateLayout();
    window_->show();
}

Demo::~Demo() {
    // Destroy the hierarchy while this owner and all page factories are alive.
    if (current_page_ != nullptr) {
        current_page_->prepareForDestruction();
    }
    if (window_ != nullptr) {
        window_->setRootView(nullptr);
    }
    current_page_.reset();
}

void Demo::addPage(const std::string& title, PageFactory factory) {
    const auto index = pages_.size();
    pages_.push_back({title, std::move(factory)});

    auto& button = sidebar_->addChild<Button>(title);
    button.setStyle(styles_.sidebar_button);
    sidebar_buttons_.push_back(&button);
    static_cast<void>(button.clicked.connect([this, index] { showPage(index); }));
}

void Demo::showPage(std::size_t index) {
    if (content_ == nullptr || index >= pages_.size()) {
        return;
    }
    if (current_page_index_.has_value() && *current_page_index_ == index) {
        return;
    }

    if (current_page_ != nullptr) {
        current_page_->prepareForDestruction();
    }
    content_->removeAllChildren();
    current_page_.reset();
    current_page_index_.reset();

    auto page = pages_[index].factory();
    if (page == nullptr) {
        auto& error = content_->addChild<Label>("The requested content page is unavailable.");
        error.setStyle(styles_.description);
    } else {
        current_page_ = std::move(page);
        current_page_->build(*content_, styles_);
        current_page_index_ = index;
    }

    for (std::size_t button_index = 0; button_index < sidebar_buttons_.size(); ++button_index) {
        sidebar_buttons_[button_index]->setEnabled(
            !current_page_index_.has_value() || button_index != *current_page_index_
        );
    }

    window_->updateLayout();
}

} // namespace Grain::UserInterfaceDemo
