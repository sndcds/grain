#include "ContentPage.hpp"

#include "DemoStyles.hpp"

#include <grain/UI/CheckBox.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/View.hpp>

#include <algorithm>
#include <utility>

namespace Grain::UserInterfaceDemo {
namespace {

void updateStateLabel(const std::vector<Component*>& targets, Label& status) {
    if (targets.empty()) {
        status.setText("No demo elements");
        return;
    }

    const bool all_enabled =
        std::all_of(targets.begin(), targets.end(), [](const Component* target) {
            return target->enabled();
        });
    const bool any_enabled =
        std::any_of(targets.begin(), targets.end(), [](const Component* target) {
            return target->enabled();
        });
    const bool all_visible =
        std::all_of(targets.begin(), targets.end(), [](const Component* target) {
            return target->visible();
        });
    const bool any_visible =
        std::any_of(targets.begin(), targets.end(), [](const Component* target) {
            return target->visible();
        });

    std::string text = all_enabled ? "Enabled" : (any_enabled ? "Mixed enabled" : "Disabled");
    text += all_visible ? " | Visible" : (any_visible ? " | Mixed visibility" : " | Hidden");
    status.setText(text);
}

} // namespace

ContentPage::ContentPage(std::string title, std::string description)
    : title_(std::move(title)), description_(std::move(description)) {}

void ContentPage::build(View& parent, const DemoStyles& styles) {
    auto& title = parent.addChild<Label>(title_);
    title.setStyle(styles.page_title);

    if (!description_.empty()) {
        auto& description = parent.addChild<Label>(description_);
        description.setStyle(styles.description);
    }

    auto& body = parent.addChild<View>();
    body.setStyle(styles.page_body);
    buildBody(body, styles);
}

void ContentPage::prepareForDestruction() {}

void ContentPage::addCommonStateControls(
    View& parent,
    const DemoStyles& styles,
    Component& target
) {
    addCommonStateControls(parent, styles, std::vector<Component*>{&target});
}

void ContentPage::addCommonStateControls(
    View& parent,
    const DemoStyles& styles,
    const std::vector<Component*>& targets
) {
    auto& heading = parent.addChild<Label>("DEMO ELEMENT STATE");
    heading.setStyle(styles.section);

    auto& row = parent.addChild<View>();
    row.setStyle(styles.state_row);

    auto& disabled = row.addChild<CheckBox>("Disabled");
    disabled.setStyle(styles.toggle);
    auto& hidden = row.addChild<CheckBox>("Hidden");
    hidden.setStyle(styles.toggle);

    auto& status = parent.addChild<Label>("");
    status.setStyle(styles.status);

    static_cast<void>(disabled.checkedChanged.connect([targets, &status](bool checked) {
        for (auto* target : targets) {
            target->setEnabled(!checked);
        }
        updateStateLabel(targets, status);
    }));
    static_cast<void>(hidden.checkedChanged.connect([targets, &status](bool checked) {
        for (auto* target : targets) {
            target->setVisible(!checked);
        }
        updateStateLabel(targets, status);
    }));

    updateStateLabel(targets, status);
}

} // namespace Grain::UserInterfaceDemo
