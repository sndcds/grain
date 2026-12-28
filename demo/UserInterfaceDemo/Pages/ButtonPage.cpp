#include "PageFactories.hpp"

#include "ContentPage.hpp"
#include "DemoStyles.hpp"

#include <grain/UI/Button.hpp>
#include <grain/UI/CheckBox.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/View.hpp>

#include <cstddef>
#include <memory>
#include <string>

namespace Grain::UserInterfaceDemo {
namespace {

class ButtonPage final : public ContentPage {
  public:
    ButtonPage()
        : ContentPage(
              "Button",
              "Activates on mouse click or Enter, Return, and Space. Selected and Primary "
              "drive the component style; hover and keyboard focus are rendered independently. "
              "Disabled rejects activation; Hidden preserves layout space."
          ) {}

  private:
    void buildBody(View& parent, const DemoStyles& styles) override {
        auto& heading = parent.addChild<Label>("Live Preview");
        heading.setStyle(styles.section);

        auto& preview = parent.addChild<View>();
        preview.setStyle(styles.preview);

        auto& button = preview.addChild<Button>("Click me");
        // Keep widget geometry, but clear explicit color overrides so the App
        // palette drives the button colors through effectivePalette().

        auto& feedback = parent.addChild<Label>("Clicks: 0");
        feedback.setStyle(styles.status);
        auto click_count = std::make_shared<std::size_t>(0);
        static_cast<void>(button.clicked.connect([&feedback, click_count] {
            ++(*click_count);
            feedback.setText("Clicks: " + std::to_string(*click_count));
        }));

        auto& state_heading = parent.addChild<Label>("BUTTON STATE");
        state_heading.setStyle(styles.section);

        auto& state_row = parent.addChild<View>();
        state_row.setStyle(styles.state_row);

        auto& selected = state_row.addChild<CheckBox>("Selected");
        selected.setStyle(styles.toggle);
        auto& primary = state_row.addChild<CheckBox>("Primary");
        primary.setStyle(styles.toggle);

        static_cast<void>(selected.checkedChanged.connect([&button](bool checked) {
            button.setSelected(checked);
        }));
        static_cast<void>(primary.checkedChanged.connect([&button](bool checked) {
            button.setPrimary(checked);
        }));

        addCommonStateControls(parent, styles, button);
    }
};

} // namespace

auto makeButtonPage() -> std::unique_ptr<ContentPage> {
    return std::make_unique<ButtonPage>();
}

} // namespace Grain::UserInterfaceDemo
