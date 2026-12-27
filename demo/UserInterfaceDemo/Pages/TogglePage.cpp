#include "PageFactories.hpp"

#include "ContentPage.hpp"
#include "DemoStyles.hpp"

#include <grain/UI/Label.hpp>
#include <grain/UI/Toggle.hpp>
#include <grain/UI/View.hpp>

namespace Grain::UserInterfaceDemo {
namespace {

class TogglePage final : public ContentPage {
  public:
    TogglePage()
        : ContentPage(
              "Toggle",
              "A switch-style checked component. Click or press Enter, Return, and Space to "
              "toggle; Checked moves the thumb left and Unchecked moves it right. Disabled "
              "rejects interaction; Hidden preserves layout space."
          ) {}

  private:
    void buildBody(View& parent, const DemoStyles& styles) override {
        auto& heading = parent.addChild<Label>("LIVE PREVIEW");
        heading.setStyle(styles.section);

        auto& preview = parent.addChild<View>();
        auto preview_style = styles.preview;
        preview_style.child_horizontal_alignment = LayoutAlignment::Center;
        preview.setStyle(preview_style);

        auto& toggle = preview.addChild<Toggle>();
        toggle.setStyle(styles.preview_toggle_switch);
        toggle.setAccessibilityLabel("Toggle switch");
        toggle.setAccessibilityHint(
            "Click or press Enter, Return, or Space to toggle. Checked moves the thumb left; "
            "unchecked moves it right."
        );

        auto& feedback = parent.addChild<Label>("Checked: false");
        feedback.setStyle(styles.status);
        static_cast<void>(toggle.checkedChanged.connect([&feedback](bool checked) {
            feedback.setText(checked ? "Checked: true" : "Checked: false");
        }));

        addCommonStateControls(parent, styles, toggle);

        auto& note = parent.addChild<Label>(
            "The switch uses ToggleStyle and defaultToggleSwitchVisualStyle(), independently "
            "of the square CheckBox indicator."
        );
        note.setStyle(styles.description);
    }
};

} // namespace

auto makeTogglePage() -> std::unique_ptr<ContentPage> {
    return std::make_unique<TogglePage>();
}

} // namespace Grain::UserInterfaceDemo
