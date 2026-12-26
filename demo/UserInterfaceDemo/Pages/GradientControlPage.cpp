#include "ContentPage.hpp"
#include "DemoStyles.hpp"

#include <grain/UI/Button.hpp>
#include <grain/UI/GradientControl.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/View.hpp>

#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Grain::UserInterfaceDemo {
namespace {

class GradientControlPage final : public ContentPage {
  public:
    GradientControlPage()
        : ContentPage(
              "GradientControl",
              "Click the stop strip to insert a color stop, click a stop to select it, and "
              "Shift-click "
              "to toggle selection. Drag selected stops horizontally, or right-click for editing "
              "actions. "
              "Command/Control+A selects all, Delete removes selected stops, and Escape clears "
              "selection."
          ) {}

    void prepareForDestruction() override {
        control_ = nullptr;
        feedback_ = nullptr;
        step_slider_ = nullptr;
        ContentPage::prepareForDestruction();
    }

  private:
    void buildBody(View& parent, const DemoStyles& styles) override {
        auto& heading = parent.addChild<Label>("LIVE GRADIENT EDITOR");
        heading.setStyle(styles.section);

        auto& preview = parent.addChild<View>();
        preview.setStyle(styles.gradient_control_preview);
        auto& control = preview.addChild<GradientControl>();
        control.setStyle(styles.preview_gradient_control);
        control.setAccessibilityLabel("Gradient stops");
        control.setAccessibilityHint(
            "Click to insert and select stops, Shift-click to toggle selection, drag to move, "
            "and right-click for editing actions."
        );
        control_ = &control;
        control.resetGradient();

        auto& feedback = parent.addChild<Label>("");
        feedback.setStyle(styles.status);
        feedback_ = &feedback;

        auto& edit_heading = parent.addChild<Label>("EDITING");
        edit_heading.setStyle(styles.section);
        auto& edit_row = parent.addChild<View>();
        edit_row.setStyle(styles.radio_group);
        auto& select_all = edit_row.addChild<Button>("Select all");
        auto& flip = edit_row.addChild<Button>("Flip");
        auto& stretch = edit_row.addChild<Button>("Stretch");
        select_all.setStyle(styles.preview_button);
        flip.setStyle(styles.preview_button);
        stretch.setStyle(styles.preview_button);

        auto& second_edit_row = parent.addChild<View>();
        second_edit_row.setStyle(styles.radio_group);
        auto& distribute = second_edit_row.addChild<Button>("Distribute");
        auto& remove = second_edit_row.addChild<Button>("Delete selected");
        auto& reset = second_edit_row.addChild<Button>("Reset");
        distribute.setStyle(styles.preview_button);
        remove.setStyle(styles.preview_button);
        reset.setStyle(styles.preview_button);

        static_cast<void>(select_all.clicked.connect([this] {
            if (control_ != nullptr) {
                static_cast<void>(control_->selectAllStops());
            }
        }));
        static_cast<void>(flip.clicked.connect([this] {
            if (control_ != nullptr) {
                static_cast<void>(control_->flipStops());
            }
        }));
        static_cast<void>(stretch.clicked.connect([this] {
            if (control_ != nullptr) {
                static_cast<void>(control_->stretchStops());
            }
        }));
        static_cast<void>(distribute.clicked.connect([this] {
            if (control_ != nullptr) {
                static_cast<void>(control_->distributeSelectedStops());
            }
        }));
        static_cast<void>(remove.clicked.connect([this] {
            if (control_ != nullptr) {
                static_cast<void>(control_->removeSelectedStops());
            }
        }));
        static_cast<void>(reset.clicked.connect([this] {
            if (control_ != nullptr) {
                static_cast<void>(control_->resetGradient());
            }
        }));

        auto& color_heading = parent.addChild<Label>("SELECTED STOP COLOR");
        color_heading.setStyle(styles.section);
        auto& color_row = parent.addChild<View>();
        color_row.setStyle(styles.radio_group);
        auto& red = color_row.addChild<Button>("Red");
        auto& green = color_row.addChild<Button>("Green");
        auto& blue = color_row.addChild<Button>("Blue");
        red.setStyle(styles.preview_button);
        green.setStyle(styles.preview_button);
        blue.setStyle(styles.preview_button);

        const Color red_color{0.9F, 0.1F, 0.1F, 1.0F};
        const Color green_color{0.1F, 0.7F, 0.2F, 1.0F};
        const Color blue_color{0.1F, 0.3F, 0.95F, 1.0F};
        static_cast<void>(red.clicked.connect([this, red_color] {
            if (control_ != nullptr) {
                static_cast<void>(control_->setSelectedColor(red_color));
            }
        }));
        static_cast<void>(green.clicked.connect([this, green_color] {
            if (control_ != nullptr) {
                static_cast<void>(control_->setSelectedColor(green_color));
            }
        }));
        static_cast<void>(blue.clicked.connect([this, blue_color] {
            if (control_ != nullptr) {
                static_cast<void>(control_->setSelectedColor(blue_color));
            }
        }));

        auto& mode_row = parent.addChild<View>();
        mode_row.setStyle(styles.radio_group);
        auto& single = mode_row.addChild<Button>("Single color");
        auto& two = mode_row.addChild<Button>("Two colors");
        single.setStyle(styles.preview_button);
        two.setStyle(styles.preview_button);
        static_cast<void>(single.clicked.connect([this] {
            if (control_ != nullptr) {
                static_cast<void>(control_->setSelectedStopsTwoColored(false));
            }
        }));
        static_cast<void>(two.clicked.connect([this] {
            if (control_ != nullptr) {
                static_cast<void>(control_->setSelectedStopsTwoColored(true));
            }
        }));

        auto& step_heading = parent.addChild<Label>("STEP COUNT (0...32)");
        step_heading.setStyle(styles.section);
        auto& step_preview = parent.addChild<View>();
        step_preview.setStyle(styles.slider_horizontal_preview);
        auto& step_slider = step_preview.addChild<Slider>(0, 32, 0);
        step_slider.setStyle(styles.preview_slider_horizontal);
        step_slider.setStep(FixValue(1), FixValue(1));
        step_slider.setPadding(8.0);
        step_slider.setTrackSize(6.0);
        step_slider.setHandleSize({18.0, 18.0});
        step_slider_ = &step_slider;

        static_cast<void>(step_slider.valueChanged.connect([this](FixValue value) {
            if (updating_ || control_ == nullptr) {
                return;
            }
            updating_ = true;
            static_cast<void>(control_->setSelectedStepCount(
                static_cast<std::int32_t>(std::lround(value.asDouble()))
            ));
            updating_ = false;
            updateFeedback();
        }));
        static_cast<void>(control.gradientChanged.connect([this] { updateFeedback(); }));
        static_cast<void>(control.selectionChanged.connect([this] { updateFeedback(); }));

        const std::vector<Component*> targets{
            &control,
            &select_all,
            &flip,
            &stretch,
            &distribute,
            &remove,
            &reset,
            &red,
            &green,
            &blue,
            &single,
            &two,
            &step_slider
        };
        addCommonStateControls(parent, styles, targets);
        updateFeedback();
    }

    void updateFeedback() {
        if (control_ == nullptr || feedback_ == nullptr) {
            return;
        }

        const auto* gradient = control_->gradient();
        std::string text = "Stops: " + std::to_string(gradient->stopCount())
            + " | Selected: " + std::to_string(gradient->selectedStopCount());
        const std::int32_t active = control_->activeStopIndex();
        if (const auto* stop = gradient->stopPtrAtIndex(active); stop != nullptr) {
            text += " | Position: " + std::to_string(std::lround(stop->pos() * 100.0F)) + "%";
            text += " | Step: " + std::to_string(stop->stepCount());
            text += stop->isTwoColored() ? " | Two-color" : " | Single-color";
        } else {
            text += " | No active stop";
        }
        feedback_->setText(text);

        if (!updating_ && step_slider_ != nullptr) {
            const auto* stop = gradient->stopPtrAtIndex(active);
            updating_ = true;
            step_slider_->setValue(FixValue(stop != nullptr ? stop->stepCount() : 0));
            updating_ = false;
        }
    }

    GradientControl* control_ = nullptr;
    Label* feedback_ = nullptr;
    Slider* step_slider_ = nullptr;
    bool updating_ = false;
};

} // namespace

auto makeGradientControlPage() -> std::unique_ptr<ContentPage> {
    return std::make_unique<GradientControlPage>();
}

} // namespace Grain::UserInterfaceDemo
