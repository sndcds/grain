#include "ContentPage.hpp"
#include "DemoStyles.hpp"

#include <grain/Color/Color.hpp>
#include <grain/Platform/App.hpp>
#include <grain/UI/AngleDial.hpp>
#include <grain/UI/CheckBox.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/RadioButton.hpp>
#include <grain/UI/View.hpp>

#include <cmath>
#include <memory>
#include <string>

namespace Grain::UserInterfaceDemo {
namespace {

auto roundedValue(FixValue value) -> std::string {
    return std::to_string(std::lround(value.asDouble()));
}

auto angleFeedbackText(const AngleDial& dial) -> std::string {
    return "Angle: " + roundedValue(dial.angle()) + "° | Normal step: " + roundedValue(dial.step())
        + "° | Big step: " + roundedValue(dial.bigStep()) + "°";
}

void updateAngleFeedback(const AngleDial& dial, Label& feedback) {
    feedback.setText(angleFeedbackText(dial));
}

void connectAngleFeedback(AngleDial& dial, Label& feedback) {
    updateAngleFeedback(dial, feedback);
    static_cast<void>(dial.valueChanged.connect([&dial, &feedback](FixValue) {
        updateAngleFeedback(dial, feedback);
    }));
}

void connectNormalStep(RadioButton& choice, AngleDial& dial, Label& feedback, int step) {
    static_cast<void>(choice.checkedChanged.connect([&dial, &feedback, step](bool checked) {
        if (!checked) {
            return;
        }
        dial.setStep(FixValue(step), dial.bigStep());
        updateAngleFeedback(dial, feedback);
    }));
}

void connectBigStep(RadioButton& choice, AngleDial& dial, Label& feedback, int step) {
    static_cast<void>(choice.checkedChanged.connect([&dial, &feedback, step](bool checked) {
        if (!checked) {
            return;
        }
        dial.setStep(dial.step(), FixValue(step));
        updateAngleFeedback(dial, feedback);
    }));
}

class AngleDialPage final : public ContentPage {
  public:
    AngleDialPage()
        : ContentPage(
              "AngleDial",
              "Drag the dial or focus it and use arrows, Shift+arrows, Page Up/Down, Home, and "
              "End. "
              "Choose normal and big step presets, then change the hue ring, handle size, and "
              "indicator color. Disabled and Hidden apply to the dial."
          ) {}

  private:
    void buildBody(View& parent, const DemoStyles& styles) override {
        auto& heading = parent.addChild<Label>("LIVE PREVIEW");
        heading.setStyle(styles.section);

        auto& preview = parent.addChild<View>();
        preview.setStyle(styles.angle_dial_preview);

        auto& dial = preview.addChild<AngleDial>(0, 360, 45);
        dial.setStyle(styles.preview_angle_dial);
        dial.setPadding(10.0);
        dial.setTrackSize(10.0);
        dial.setHandleSize(16.0);
        dial.setStep(FixValue(1), FixValue(10));
        const auto palette = App::instance().palette();
        const Color indicator_accent = palette.accent.value_or(Color::transparent());
        dial.setIndicatorColor(indicator_accent);

        auto& feedback = parent.addChild<Label>("");
        feedback.setStyle(styles.status);
        connectAngleFeedback(dial, feedback);

        auto& normal_heading = parent.addChild<Label>("NORMAL STEP");
        normal_heading.setStyle(styles.section);
        auto& normal_row = parent.addChild<View>();
        normal_row.setStyle(styles.radio_group);
        auto& normal_one = normal_row.addChild<RadioButton>("1°");
        auto& normal_five = normal_row.addChild<RadioButton>("5°");
        auto& normal_fifteen = normal_row.addChild<RadioButton>("15°");
        normal_one.setStyle(styles.preview_toggle);
        normal_five.setStyle(styles.preview_toggle);
        normal_fifteen.setStyle(styles.preview_toggle);
        normal_one.setChecked(true);
        connectNormalStep(normal_one, dial, feedback, 1);
        connectNormalStep(normal_five, dial, feedback, 5);
        connectNormalStep(normal_fifteen, dial, feedback, 15);

        auto& big_heading = parent.addChild<Label>("BIG STEP");
        big_heading.setStyle(styles.section);
        auto& big_row = parent.addChild<View>();
        big_row.setStyle(styles.radio_group);
        auto& big_ten = big_row.addChild<RadioButton>("10°");
        auto& big_thirty = big_row.addChild<RadioButton>("30°");
        auto& big_sixty = big_row.addChild<RadioButton>("60°");
        big_ten.setStyle(styles.preview_toggle);
        big_thirty.setStyle(styles.preview_toggle);
        big_sixty.setStyle(styles.preview_toggle);
        big_ten.setChecked(true);
        connectBigStep(big_ten, dial, feedback, 10);
        connectBigStep(big_thirty, dial, feedback, 30);
        connectBigStep(big_sixty, dial, feedback, 60);

        auto& appearance_heading = parent.addChild<Label>("APPEARANCE");
        appearance_heading.setStyle(styles.section);
        auto& appearance_row = parent.addChild<View>();
        appearance_row.setStyle(styles.radio_group);
        auto& hue_ring = appearance_row.addChild<CheckBox>("Hue ring");
        auto& large_handle = appearance_row.addChild<CheckBox>("Large handle");
        auto& blue_indicator = appearance_row.addChild<CheckBox>("Blue indicator");
        hue_ring.setStyle(styles.preview_toggle);
        large_handle.setStyle(styles.preview_toggle);
        blue_indicator.setStyle(styles.preview_toggle);
        hue_ring.setChecked(dial.hueRingVisible());
        blue_indicator.setChecked(true);

        static_cast<void>(hue_ring.checkedChanged.connect([&dial](bool checked) {
            dial.setHueRingVisible(checked);
        }));
        static_cast<void>(large_handle.checkedChanged.connect([&dial](bool checked) {
            dial.setTrackSize(checked ? 14.0 : 10.0);
            dial.setHandleSize(checked ? 24.0 : 16.0);
        }));
        static_cast<void>(blue_indicator.checkedChanged.connect([&dial,
                                                                 indicator_accent](bool checked) {
            dial.setIndicatorColor(checked ? indicator_accent : App::instance().palette().foreground.value_or(Color::transparent()));
        }));

        addCommonStateControls(parent, styles, dial);
    }
};

} // namespace

auto makeAngleDialPage() -> std::unique_ptr<ContentPage> {
    return std::make_unique<AngleDialPage>();
}

} // namespace Grain::UserInterfaceDemo
