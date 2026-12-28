#include "ContentPage.hpp"
#include "DemoStyles.hpp"

#include <grain/Color/Color.hpp>
#include <grain/Platform/App.hpp>
#include <grain/UI/CheckBox.hpp>
#include <grain/UI/Knob.hpp>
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

auto knobFeedbackText(const Knob& knob) -> std::string {
    return "Value: " + knob.valueText() + " | Offset: " + roundedValue(knob.offsetValue())
        + " | Gap: " + std::to_string(std::lround(360.0 - knob.trackAngleSpan()))
        + "° | Normal step: " + roundedValue(knob.step())
        + " | Big step: " + roundedValue(knob.bigStep());
}

void updateKnobFeedback(const Knob& knob, Label& feedback) {
    feedback.setText(knobFeedbackText(knob));
}

void connectGapChoice(RadioButton& choice, Knob& knob, Label& feedback, double offset) {
    static_cast<void>(choice.checkedChanged.connect([&knob, &feedback, offset](bool checked) {
        if (!checked) {
            return;
        }
        knob.setTrackAngleOffset(offset);
        updateKnobFeedback(knob, feedback);
    }));
}

class KnobPage final : public ContentPage {
  public:
    KnobPage()
        : ContentPage(
              "Knob",
              "Drag the outer track to set an absolute value, or drag inside the knob body "
              "vertically "
              "for precision adjustment. Double-click resets the default. Focus it and use arrows, "
              "Shift+arrows, Page Up/Down, Home, End, or Alt+Return. Disabled and Hidden apply to "
              "the knob."
          ) {}

  private:
    void buildBody(View& parent, const DemoStyles& styles) override {
        auto& heading = parent.addChild<Label>("LIVE PREVIEW");
        heading.setStyle(styles.section);

        auto& preview = parent.addChild<View>();
        preview.setStyle(styles.knob_preview);

        auto& knob = preview.addChild<Knob>(0, 100, 35);
        knob.setup(
            FixValue(0),
            FixValue(100),
            FixValue(20),
            FixValue(35),
            FixValue(1),
            FixValue(10)
        );
        knob.setStyle(styles.preview_knob);
        knob.setAccessibilityLabel("Knob value");
        knob.setAccessibilityHint(
            "Drag the outer track for an absolute value or drag vertically inside the body for "
            "precision. Use arrow keys to adjust and double-click to reset."
        );
        knob.setTrackSize(6.0);
        knob.setTrackAngleOffset(20.0);
        const auto palette = App::instance().palette();
        const Color indicator_accent = palette.accent.value_or(Color::transparent());
        knob.setIndicatorColor(indicator_accent);

        auto& feedback = parent.addChild<Label>("");
        feedback.setStyle(styles.status);
        updateKnobFeedback(knob, feedback);
        static_cast<void>(knob.valueChanged.connect([&knob, &feedback](FixValue) {
            updateKnobFeedback(knob, feedback);
        }));

        auto& gap_heading = parent.addChild<Label>("BOTTOM GAP");
        gap_heading.setStyle(styles.section);
        auto& gap_row = parent.addChild<View>();
        gap_row.setStyle(styles.radio_group);
        auto& gap_forty = gap_row.addChild<RadioButton>("40° gap");
        auto& gap_sixty = gap_row.addChild<RadioButton>("60° gap");
        auto& gap_ninety = gap_row.addChild<RadioButton>("90° gap");
        gap_forty.setStyle(styles.preview_toggle);
        gap_sixty.setStyle(styles.preview_toggle);
        gap_ninety.setStyle(styles.preview_toggle);
        gap_forty.setChecked(true);
        connectGapChoice(gap_forty, knob, feedback, 20.0);
        connectGapChoice(gap_sixty, knob, feedback, 30.0);
        connectGapChoice(gap_ninety, knob, feedback, 45.0);

        auto& appearance_heading = parent.addChild<Label>("APPEARANCE");
        appearance_heading.setStyle(styles.section);
        auto& appearance_row = parent.addChild<View>();
        appearance_row.setStyle(styles.radio_group);
        auto& value_display = appearance_row.addChild<CheckBox>("Value display");
        auto& wide_track = appearance_row.addChild<CheckBox>("Wide track");
        auto& blue_indicator = appearance_row.addChild<CheckBox>("Blue indicator");
        value_display.setStyle(styles.preview_toggle);
        wide_track.setStyle(styles.preview_toggle);
        blue_indicator.setStyle(styles.preview_toggle);
        value_display.setChecked(knob.valueDisplayVisible());
        blue_indicator.setChecked(true);

        static_cast<void>(value_display.checkedChanged.connect([&knob](bool checked) {
            knob.setValueDisplayVisible(checked);
        }));
        static_cast<void>(wide_track.checkedChanged.connect([&knob](bool checked) {
            knob.setTrackSize(checked ? 12.0 : 6.0);
        }));
        static_cast<void>(blue_indicator.checkedChanged.connect([&knob,
                                                                 indicator_accent](bool checked) {
            knob.setIndicatorColor(checked ? indicator_accent : App::instance().palette().foreground.value_or(Color::transparent()));
        }));

        addCommonStateControls(parent, styles, knob);
    }
};

} // namespace

auto makeKnobPage() -> std::unique_ptr<ContentPage> {
    return std::make_unique<KnobPage>();
}

} // namespace Grain::UserInterfaceDemo
