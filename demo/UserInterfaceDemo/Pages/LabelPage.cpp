#include "PageFactories.hpp"

#include "ContentPage.hpp"
#include "DemoStyles.hpp"

#include <grain/UI/Label.hpp>
#include <grain/UI/View.hpp>

namespace Grain::UserInterfaceDemo {
namespace {

class LabelPage final : public ContentPage {
  public:
    LabelPage()
        : ContentPage(
              "Label",
              "Displays read-only text with shared font, color, alignment, wrapping, and "
              "truncation styles. Disabled changes its presentation; Hidden removes drawing "
              "while preserving layout space."
          ) {}

  private:
    void buildBody(View& parent, const DemoStyles& styles) override {
        auto& heading = parent.addChild<Label>("LIVE PREVIEW");
        heading.setStyle(styles.section);

        auto& preview = parent.addChild<View>();
        preview.setStyle(styles.preview);

        auto& label = preview.addChild<Label>("The quick brown fox jumps over the lazy dog");
        label.setStyle(styles.preview_label);

        addCommonStateControls(parent, styles, label);

        auto& note = parent.addChild<Label>(
            "Try both checkboxes together. The status text reads the Label's actual state."
        );
        note.setStyle(styles.description);
    }
};

} // namespace

auto makeLabelPage() -> std::unique_ptr<ContentPage> {
    return std::make_unique<LabelPage>();
}

} // namespace Grain::UserInterfaceDemo
