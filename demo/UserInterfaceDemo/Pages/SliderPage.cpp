#include "PageFactories.hpp"

#include "ContentPage.hpp"
#include "DemoStyles.hpp"

#include <grain/UI/Label.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/View.hpp>

#include <cmath>
#include <string>
#include <vector>

namespace Grain::UserInterfaceDemo {
namespace {

auto sliderValueText(const std::string& name, double value) -> std::string {
    return name + ": " + std::to_string(std::lround(value));
}

void connectSliderFeedback(Slider& slider, Label& feedback, const std::string& name) {
    feedback.setText(sliderValueText(name, slider.valueAsDouble()));
    static_cast<void>(slider.valueChanged.connect([&feedback, name](FixValue value) {
        feedback.setText(sliderValueText(name, value.asDouble()));
    }));
}

class SliderPage final : public ContentPage {
  public:
    SliderPage()
        : ContentPage(
              "Slider",
              "Drag a slider or focus it and use arrows, Shift+arrows, Page Up/Down, Home, and End. "
              "Both examples use normal step 1 and big step 10; vertical values increase from bottom "
              "to top. Disabled and Hidden apply to both sliders."
          ) {}

  private:
    void buildBody(View& parent, const DemoStyles& styles) override {
        auto& horizontal_heading = parent.addChild<Label>("HORIZONTAL");
        horizontal_heading.setStyle(styles.section);

        auto& horizontal_preview = parent.addChild<View>();
        horizontal_preview.setStyle(styles.slider_horizontal_preview);
        auto& horizontal = horizontal_preview.addChild<Slider>(0, 100, 35);
        horizontal.setStyle(styles.preview_slider_horizontal);
        horizontal.setStep(FixValue(1), FixValue(10));
        horizontal.setPadding(8.0);
        horizontal.setTrackSize(6.0);
        horizontal.setHandleSize({18.0, 18.0});

        auto& horizontal_feedback = parent.addChild<Label>("");
        horizontal_feedback.setStyle(styles.status);
        connectSliderFeedback(horizontal, horizontal_feedback, "Horizontal");

        auto& vertical_heading = parent.addChild<Label>("VERTICAL");
        vertical_heading.setStyle(styles.section);

        auto& vertical_preview = parent.addChild<View>();
        vertical_preview.setStyle(styles.slider_vertical_preview);
        auto& vertical = vertical_preview.addChild<Slider>(0, 100, 60);
        vertical.setStyle(styles.preview_slider_vertical);
        vertical.setOrientation(Slider::Orientation::Vertical);
        vertical.setStep(FixValue(1), FixValue(10));
        vertical.setPadding(8.0);
        vertical.setTrackSize(6.0);
        vertical.setHandleSize({18.0, 18.0});

        auto& vertical_feedback = parent.addChild<Label>("");
        vertical_feedback.setStyle(styles.status);
        connectSliderFeedback(vertical, vertical_feedback, "Vertical");

        const std::vector<Component*> all{&horizontal, &vertical};
        addCommonStateControls(parent, styles, all);
    }
};

} // namespace

auto makeSliderPage() -> std::unique_ptr<ContentPage> {
    return std::make_unique<SliderPage>();
}

} // namespace Grain::UserInterfaceDemo
