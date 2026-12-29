#include "PageFactories.hpp"

#include "ContentPage.hpp"
#include "DemoStyles.hpp"

#include <grain/UI/CheckBox.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/View.hpp>

namespace Grain::UserInterfaceDemo {
namespace {

class CheckBoxPage final : public ContentPage {
  public:
    CheckBoxPage()
        : ContentPage(
              "CheckBox",
              "Toggles a checked state on mouse click or Enter, Return, and Space. Disabled "
              "rejects interaction; Hidden removes drawing and interaction while preserving "
              "layout space."
          ) {}

  private:
    void buildBody(View& parent, const DemoStyles& styles) override {
        auto& heading = parent.addChild<Label>("LIVE PREVIEW");
        heading.setStyle(styles.section);

        auto& preview = parent.addChild<View>();
        preview.setStyle(styles.preview);

        auto& checkbox = preview.addChild<CheckBox>("Enable option");
/*
        auto checkbox_style = styles.preview_toggle;
        checkbox_style.visual.border_width = 3.0;
        checkbox_style.visual.corner_radius = 20.0;
        checkbox.setStyle(checkbox_style);
        checkbox.setChecked(true);
*/
        auto& feedback = parent.addChild<Label>("Checked: true");
        feedback.setStyle(styles.status);
        static_cast<void>(checkbox.checkedChanged.connect([&feedback](bool checked) {
            feedback.setText(checked ? "Checked: true" : "Checked: false");
        }));

        addCommonStateControls(parent, styles, checkbox);

        auto& note = parent.addChild<Label>(
            "Click the preview to toggle Checked. The controls below only change Disabled and "
            "Hidden."
        );
        note.setStyle(styles.description);
    }
};

} // namespace

auto makeCheckBoxPage() -> std::unique_ptr<ContentPage> {
    return std::make_unique<CheckBoxPage>();
}

} // namespace Grain::UserInterfaceDemo
