#include "PageFactories.hpp"

#include "ContentPage.hpp"
#include "DemoStyles.hpp"

#include <grain/UI/Label.hpp>
#include <grain/UI/RadioButton.hpp>
#include <grain/UI/View.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace Grain::UserInterfaceDemo {
namespace {

void updateRadioFeedback(
    const std::vector<RadioButton*>& group,
    const std::vector<std::string>& names,
    Label& feedback
) {
    for (std::size_t index = 0; index < group.size() && index < names.size(); ++index) {
        if (group[index]->checked()) {
            feedback.setText("Selected: " + names[index]);
            return;
        }
    }
    feedback.setText("Selected: none");
}

void connectRadioGroup(
    const std::vector<RadioButton*>& group,
    const std::vector<std::string>& names,
    Label& feedback
) {
    for (auto* radio : group) {
        static_cast<void>(radio->checkedChanged.connect([group, names, &feedback](bool) {
            updateRadioFeedback(group, names, feedback);
        }));
    }
    updateRadioFeedback(group, names, feedback);
}

class RadioButtonPage final : public ContentPage {
  public:
    RadioButtonPage()
        : ContentPage(
              "RadioButton",
              "Radio buttons in the same parent View form a group. Selecting one clears its "
              "siblings; separate parent Views create independent groups. Disabled and Hidden "
              "apply to all five buttons."
          ) {}

  private:
    void buildBody(View& parent, const DemoStyles& styles) override {
        auto& first_heading = parent.addChild<Label>("GROUP 1: THREE BUTTONS");
        first_heading.setStyle(styles.section);

        auto& first_group = parent.addChild<View>();
        first_group.setStyle(styles.radio_group);
        auto& alpha = first_group.addChild<RadioButton>("Alpha");
        // alpha.setStyle(styles.preview_toggle);
        auto& beta = first_group.addChild<RadioButton>("Beta");
        beta.setStyle(styles.preview_toggle);
        auto& gamma = first_group.addChild<RadioButton>("Gamma");
        // gamma.setStyle(styles.preview_toggle);
        beta.setChecked(true);

        auto& first_feedback = parent.addChild<Label>("");
        first_feedback.setStyle(styles.status);
        const std::vector<RadioButton*> first{&alpha, &beta, &gamma};
        connectRadioGroup(first, {"Alpha", "Beta", "Gamma"}, first_feedback);

        auto& second_heading = parent.addChild<Label>("GROUP 2: TWO BUTTONS");
        second_heading.setStyle(styles.section);

        auto& second_group = parent.addChild<View>();
        second_group.setStyle(styles.radio_group);
        auto& first_choice = second_group.addChild<RadioButton>("First");
        first_choice.setStyle(styles.preview_toggle);
        auto& second_choice = second_group.addChild<RadioButton>("Second");
        second_choice.setStyle(styles.preview_toggle);
        second_choice.setChecked(true);

        auto& second_feedback = parent.addChild<Label>("");
        second_feedback.setStyle(styles.status);
        const std::vector<RadioButton*> second{&first_choice, &second_choice};
        connectRadioGroup(second, {"First", "Second"}, second_feedback);

        const std::vector<Component*> all{&alpha, &beta, &gamma, &first_choice, &second_choice};
        addCommonStateControls(parent, styles, all);
    }
};

} // namespace

auto makeRadioButtonPage() -> std::unique_ptr<ContentPage> {
    return std::make_unique<RadioButtonPage>();
}

} // namespace Grain::UserInterfaceDemo
