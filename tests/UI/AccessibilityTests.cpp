#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "../../src/UI/MenuPopupView.hpp"

#include <grain/UI/Button.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/ParagraphLayoutView.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/TextEditor.hpp>
#include <grain/UI/TextField.hpp>
#include <grain/UI/UIMenuItem.hpp>
#include <grain/UI/UIMenuSeparator.hpp>
#include <grain/UI/View.hpp>
#include <grain/UI/Viewport.hpp>

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

using namespace Grain;

using Catch::Approx;

TEST_CASE("Accessibility metadata belongs to the existing element", "[UI][Accessibility]") {
    View view;
    int change_count = 0;
    auto connection = view.accessibilityChanged.connect([&change_count]() { ++change_count; });

    view.setAccessibilityLabel("Document settings");
    view.setAccessibilityHint("Contains document controls");
    view.setAccessibilityHidden(true);
    view.setAccessibilityLabel("Document settings");
    CHECK(change_count == 3);

    view.setFocused(true);
    view.setVisible(false);
    CHECK(change_count == 5);

    auto info = view.accessibilityInfo();
    CHECK(info.role == AccessibilityRole::Group);
    CHECK(info.label == "Document settings");
    CHECK(info.hint == "Contains document controls");
    CHECK(info.hidden);
    CHECK(info.enabled);
    CHECK(info.focused);
    CHECK(info.value == nullptr);
    CHECK(info.actions == AccessibilityAction::None);
    CHECK_FALSE(view.performAccessibilityAction(AccessibilityAction::Press));

    view.setVisible(true);
    CHECK(change_count == 6);
    CHECK(view.accessibilityInfo().hidden);
}

TEST_CASE("Accessibility hierarchy access is polymorphic and bounds checked",
          "[UI][Accessibility][View]") {
    View view;
    auto& button = view.addChild<Button>("Child");

    UIElement& element = button;
    CHECK(&element.bounds() == &button.bounds());
    CHECK(view.elementAt(0) == &button);
    CHECK(view.elementAt(1) == nullptr);

    const View& const_view = view;
    CHECK(const_view.elementAt(0) == &button);
    CHECK(const_view.elementAt(1) == nullptr);
}

TEST_CASE("Accessibility tree prunes hidden subtrees", "[UI][Accessibility][View]") {
    View root;
    auto& group = root.addChild<View>();
    auto& button = group.addChild<Button>("Child");

    auto tree = collectAccessibilityTree(root);
    REQUIRE(tree.size() == 2);
    CHECK(tree[0].element == &group);
    CHECK(tree[0].depth == 0);
    CHECK(tree[1].element == &button);
    CHECK(tree[1].depth == 1);

    group.setVisible(false);
    CHECK(group.accessibilityInfo().hidden);
    CHECK(collectAccessibilityTree(root).empty());

    group.setVisible(true);
    group.setAccessibilityHidden(true);
    CHECK(collectAccessibilityTree(root).empty());

    group.setAccessibilityHidden(false);
    button.setVisible(false);
    tree = collectAccessibilityTree(root);
    REQUIRE(tree.size() == 1);
    CHECK(tree[0].element == &group);
}

TEST_CASE("Accessibility hierarchy mutations coalesce after the final tree state",
          "[UI][Accessibility][View]") {
    View root;
    int root_change_count = 0;
    auto root_connection =
        root.accessibilityChanged.connect([&root_change_count]() { ++root_change_count; });

    auto& group = root.addChild<View>();
    auto& button = group.addChild<Button>("Child");
    CHECK(root_change_count == 0);

    root.updateLayoutIfNeeded();
    CHECK(root_change_count == 1);

    bool removal_was_final = false;
    auto removal_connection = root.accessibilityChanged.connect([&]() {
        const auto tree = collectAccessibilityTree(root);
        removal_was_final = tree.size() == 1 && tree[0].element == &group;
    });

    CHECK(group.removeChild(&button));
    CHECK(root_change_count == 1);
    root.updateLayoutIfNeeded();
    CHECK(root_change_count == 2);
    CHECK(removal_was_final);

    root.removeAllChildren();
    root.updateLayoutIfNeeded();
    CHECK(root_change_count == 3);
    CHECK(collectAccessibilityTree(root).empty());
}

TEST_CASE("Accessibility hierarchy notification permits reentrant child removal",
          "[UI][Accessibility][View]") {
    View root;
    int emission_count = 0;
    auto connection = root.accessibilityChanged.connect([&]() {
        ++emission_count;
        if (root.elementCount_() > 0) {
            root.removeAllChildren();
        }
    });

    auto& child = root.addChild<Button>("Safe");
    CHECK(emission_count == 0);

    // The addition has returned before any observer can remove the child.
    child.setTitle("Still alive");
    CHECK(child.title() == "Still alive");

    root.updateLayoutIfNeeded();
    CHECK(emission_count == 1);
    CHECK(root.elementCount_() == 0);

    // Removal during the first callback remains pending for the next flush.
    root.updateLayoutIfNeeded();
    CHECK(emission_count == 2);
    CHECK(root.elementCount_() == 0);
}

TEST_CASE("Button accessibility uses its title and activates only when enabled",
          "[UI][Accessibility][Button]") {
    Button button("Save");
    int click_count = 0;
    auto connection = button.clicked.connect([&click_count]() { ++click_count; });

    auto info = button.accessibilityInfo();
    CHECK(info.role == AccessibilityRole::Button);
    CHECK(info.label == "Save");
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Press));

    button.setAccessibilityLabel("Save document");
    button.setPressed(true);
    button.setFocused(true);
    info = button.accessibilityInfo();
    CHECK(info.label == "Save document");
    CHECK(info.pressed);
    CHECK(info.focused);

    CHECK(button.performAccessibilityAction(AccessibilityAction::Press));
    CHECK(click_count == 1);
    CHECK_FALSE(button.performAccessibilityAction(AccessibilityAction::SelectAll));

    button.setEnabled(false);
    info = button.accessibilityInfo();
    CHECK_FALSE(info.enabled);
    CHECK(info.actions == AccessibilityAction::None);
    CHECK_FALSE(button.performAccessibilityAction(AccessibilityAction::Press));
    CHECK(click_count == 1);
}

TEST_CASE("Label accessibility exposes static text", "[UI][Accessibility][Label]") {
    Label label("First line");
    label.setAccessibilityLabel("Heading");
    label.setEnabled(false);

    auto info = label.accessibilityInfo();
    CHECK(info.role == AccessibilityRole::StaticText);
    CHECK(info.label == "Heading");
    REQUIRE(info.value != nullptr);
    CHECK(*info.value == "First line");
    CHECK_FALSE(info.enabled);
    CHECK_FALSE(info.editable.has_value());
    CHECK(info.actions == AccessibilityAction::None);

    int change_count = 0;
    auto connection = label.accessibilityChanged.connect([&change_count]() { ++change_count; });
    label.setText("Updated");
    CHECK(change_count == 1);
    info = label.accessibilityInfo();
    REQUIRE(info.value != nullptr);
    CHECK(*info.value == "Updated");
}

TEST_CASE("Slider accessibility exposes range and shares keyboard stepping",
          "[UI][Accessibility][Slider]") {
    Slider slider(0, 10, 5);
    slider.setStep(FixValue(0.5));

    auto info = slider.accessibilityInfo();
    REQUIRE(info.role == AccessibilityRole::Slider);
    REQUIRE(info.numeric_value.has_value());
    CHECK(info.numeric_value->value == Approx(5.0));
    CHECK(info.numeric_value->minimum == Approx(0.0));
    CHECK(info.numeric_value->maximum == Approx(10.0));
    CHECK(info.numeric_value->step == Approx(0.5));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Increment));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Decrement));

    CHECK(slider.performAccessibilityAction(AccessibilityAction::Increment));
    CHECK(slider.value() == FixValue(5.5));
    CHECK(slider.performAccessibilityAction(AccessibilityAction::Decrement));
    CHECK(slider.value() == FixValue(5));
    CHECK_FALSE(slider.performAccessibilityAction(AccessibilityAction::Press));

    slider.setValue(FixValue(10));
    CHECK(slider.performAccessibilityAction(AccessibilityAction::Increment));
    CHECK(slider.value() == FixValue(10));

    slider.setEnabled(false);
    CHECK_FALSE(slider.performAccessibilityAction(AccessibilityAction::Decrement));
    CHECK(slider.value() == FixValue(10));
    info = slider.accessibilityInfo();
    CHECK_FALSE(info.enabled);
    CHECK(info.actions == AccessibilityAction::None);
}

TEST_CASE("Slider accessibility reports the default keyboard step", "[UI][Accessibility][Slider]") {
    const Slider slider(10, 20, 15);
    const auto info = slider.accessibilityInfo();
    REQUIRE(info.numeric_value.has_value());
    CHECK(info.numeric_value->step == Approx(0.1));
}

TEST_CASE("TextField accessibility supports selection and numeric actions",
          "[UI][Accessibility][TextField]") {
    TextField field;
    field.setText("Editable text");

    auto info = field.accessibilityInfo();
    CHECK(info.role == AccessibilityRole::TextField);
    REQUIRE(info.value != nullptr);
    CHECK(*info.value == "Editable text");
    REQUIRE(info.editable.has_value());
    CHECK(*info.editable);
    CHECK_FALSE(info.numeric_value.has_value());
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::SelectAll));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::Increment));

    CHECK(field.performAccessibilityAction(AccessibilityAction::SelectAll));
    CHECK(field.hasSelection());
    CHECK(field.selectionBegin() == 0);
    CHECK(field.selectionEnd() == field.textLength());

    field.setNumberMode(true);
    field.setValueRangeReal64(0.0, 10.0);
    field.setStepReal64(0.5, 5.0);
    static_cast<void>(field.setValue(FixValue(2.0)));

    info = field.accessibilityInfo();
    REQUIRE(info.numeric_value.has_value());
    CHECK(info.numeric_value->value == Approx(2.0));
    CHECK(info.numeric_value->minimum == Approx(0.0));
    CHECK(info.numeric_value->maximum == Approx(10.0));
    CHECK(info.numeric_value->step == Approx(0.5));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Increment));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Decrement));

    CHECK(field.performAccessibilityAction(AccessibilityAction::Increment));
    CHECK(field.valueAsDouble() == Approx(2.5));
    CHECK(field.performAccessibilityAction(AccessibilityAction::Decrement));
    CHECK(field.valueAsDouble() == Approx(2.0));

    field.setEditable(false);
    info = field.accessibilityInfo();
    REQUIRE(info.editable.has_value());
    CHECK_FALSE(*info.editable);
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::SelectAll));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::Increment));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::Decrement));
    CHECK_FALSE(field.performAccessibilityAction(AccessibilityAction::Increment));
    field.stepNumber(false, false);
    CHECK(field.valueAsDouble() == Approx(2.0));
    CHECK(field.performAccessibilityAction(AccessibilityAction::SelectAll));

    field.setEditable(true);
    field.setEnabled(false);
    info = field.accessibilityInfo();
    CHECK(info.actions == AccessibilityAction::None);
    CHECK_FALSE(field.performAccessibilityAction(AccessibilityAction::Increment));
    CHECK_FALSE(field.performAccessibilityAction(AccessibilityAction::SelectAll));
    CHECK(field.valueAsDouble() == Approx(2.0));
}

TEST_CASE("Secure TextField transitions never expose plaintext during notifications",
          "[UI][Accessibility][TextField]") {
    TextField plain_field;
    plain_field.setText("secret");

    std::vector<AccessibilityRole> plain_roles;
    std::vector<bool> plain_values_empty;
    auto plain_connection = plain_field.accessibilityChanged.connect([&]() {
        const auto info = plain_field.accessibilityInfo();
        plain_roles.push_back(info.role);
        plain_values_empty.push_back(info.value == nullptr);
    });

    plain_field.setPasswordMode(true);
    REQUIRE(plain_roles.size() == 1);
    CHECK(plain_roles[0] == AccessibilityRole::SecureTextField);
    CHECK(plain_values_empty[0]);

    TextField numeric_field;
    numeric_field.setNumberMode(true);
    numeric_field.setValueRangeReal64(0.0, 10.0);
    static_cast<void>(numeric_field.setValue(FixValue(2.0)));

    std::vector<AccessibilityRole> number_roles;
    std::vector<bool> number_values_empty;
    auto number_connection = numeric_field.numberModeChanged.connect([&](bool) {
        const auto info = numeric_field.accessibilityInfo();
        number_roles.push_back(info.role);
        number_values_empty.push_back(info.value == nullptr);
    });

    std::vector<AccessibilityRole> accessibility_roles;
    std::vector<bool> accessibility_values_empty;
    auto accessibility_connection = numeric_field.accessibilityChanged.connect([&]() {
        const auto info = numeric_field.accessibilityInfo();
        accessibility_roles.push_back(info.role);
        accessibility_values_empty.push_back(info.value == nullptr);
    });

    numeric_field.setPasswordMode(true);
    REQUIRE(number_roles.size() == 1);
    CHECK(number_roles[0] == AccessibilityRole::SecureTextField);
    CHECK(number_values_empty[0]);
    REQUIRE(accessibility_roles.size() == 1);
    CHECK(accessibility_roles[0] == AccessibilityRole::SecureTextField);
    CHECK(accessibility_values_empty[0]);

    const auto info = numeric_field.accessibilityInfo();
    CHECK(info.role == AccessibilityRole::SecureTextField);
    CHECK(info.value == nullptr);
    CHECK_FALSE(info.numeric_value.has_value());
    CHECK(info.actions == AccessibilityAction::SelectAll);
    CHECK_FALSE(numeric_field.performAccessibilityAction(AccessibilityAction::Increment));
    CHECK(numeric_field.text().view() == "2");
}

TEST_CASE("Menu accessibility preserves selection and active descendant state",
          "[UI][Accessibility][Menu]") {
    MenuPopupView menu;
    MenuPopupLayout layout;

    auto* ordinary =
        menu.addMenuItem(PopupItem{.label = "Ordinary"}, layout.item, layout.separator);

    PopupItem disabled_item{.label = "Disabled"};
    disabled_item.status = PopupItemStatus::Disabled;
    auto* disabled = menu.addMenuItem(disabled_item, layout.item, layout.separator);

    PopupItem selectable_item{.label = "Selectable"};
    selectable_item.status = PopupItemStatus::Selectable;
    auto* selectable = menu.addMenuItem(selectable_item, layout.item, layout.separator);

    PopupItem separator_item;
    separator_item.type = PopupItemType::Separator;
    static_cast<void>(menu.addMenuItem(separator_item, layout.item, layout.separator));

    PopupItem selected_item{.label = "Selected"};
    selected_item.status = PopupItemStatus::Selectable | PopupItemStatus::Selected;
    auto* selected = menu.addMenuItem(selected_item, layout.item, layout.separator);

    REQUIRE(ordinary != nullptr);
    REQUIRE(disabled != nullptr);
    REQUIRE(selectable != nullptr);
    REQUIRE(selected != nullptr);

    CHECK(menu.accessibilityInfo().role == AccessibilityRole::Menu);
    CHECK(ordinary->accessibilityInfo().role == AccessibilityRole::MenuItem);
    CHECK_FALSE(ordinary->accessibilityInfo().selected.has_value());
    REQUIRE(selectable->accessibilityInfo().selected.has_value());
    CHECK_FALSE(*selectable->accessibilityInfo().selected);
    REQUIRE(selected->accessibilityInfo().selected.has_value());
    CHECK(*selected->accessibilityInfo().selected);
    CHECK(disabled->accessibilityInfo().actions == AccessibilityAction::None);

    menu.initializeActiveItem();
    CHECK(menu.accessibilityActiveDescendant() == ordinary);
    CHECK(ordinary->accessibilityInfo().active);

    bool active_state_consistent = true;
    auto connection = menu.accessibilityChanged.connect([&]() {
        const auto* active = menu.accessibilityActiveDescendant();
        active_state_consistent = active != nullptr && active->accessibilityInfo().active;
    });

    Event event;
    event.type_ = EventType::KeyDown;
    event.key_ = KeyCode::Down;
    menu.handleKeyEvent(event);
    CHECK(menu.accessibilityActiveDescendant() == selectable);
    CHECK_FALSE(ordinary->accessibilityInfo().active);
    CHECK(selectable->accessibilityInfo().active);
    CHECK(active_state_consistent);

    menu.handleKeyEvent(event);
    CHECK(menu.accessibilityActiveDescendant() == selected);
    menu.handleKeyEvent(event);
    CHECK(menu.accessibilityActiveDescendant() == ordinary);

    std::size_t activated_index = static_cast<std::size_t>(-1);
    menu.setActivateHandler([&](std::size_t index) { activated_index = index; });
    menu.handleKeyEvent(event);
    REQUIRE(menu.accessibilityActiveDescendant() == selectable);
    CHECK(selectable->performAccessibilityAction(AccessibilityAction::Press));
    CHECK(activated_index == 2);
}

TEST_CASE("Menu hierarchy notification follows complete item registration",
          "[UI][Accessibility][Menu]") {
    MenuPopupView menu;
    MenuPopupLayout layout;
    int notification_count = 0;
    bool observer_state_valid = false;

    auto connection = menu.accessibilityChanged.connect([&]() {
        ++notification_count;
        if (menu.elementCount_() != 1) {
            return;
        }

        auto* item = dynamic_cast<UIMenuItem*>(menu.elementAt(0));
        if (item == nullptr) {
            return;
        }

        // Reentrant activation must see the fully registered disabled item.
        item->setActive(true);
        observer_state_valid = !item->enabled() && !item->active() &&
                               item->accessibilityInfo().actions == AccessibilityAction::None &&
                               menu.accessibilityActiveDescendant() == nullptr;
    });

    PopupItem disabled_item{.label = "Disabled"};
    disabled_item.status = PopupItemStatus::Disabled;
    auto* item = menu.addMenuItem(disabled_item, layout.item, layout.separator);
    REQUIRE(item != nullptr);
    CHECK(notification_count == 0);
    CHECK_FALSE(observer_state_valid);

    menu.updateLayoutIfNeeded();
    CHECK(notification_count == 1);
    CHECK(observer_state_valid);
}

TEST_CASE("Menu active descendant follows direct item and ancestor state changes",
          "[UI][Accessibility][Menu]") {
    MenuPopupView menu;
    MenuPopupLayout layout;
    auto* first = menu.addMenuItem(PopupItem{.label = "First"}, layout.item, layout.separator);
    auto* second = menu.addMenuItem(PopupItem{.label = "Second"}, layout.item, layout.separator);
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);

    menu.initializeActiveItem();
    REQUIRE(menu.accessibilityActiveDescendant() == first);

    bool observer_state_consistent = true;
    auto connection = menu.accessibilityChanged.connect([&]() {
        const auto* active = menu.accessibilityActiveDescendant();
        if (active != nullptr && !active->accessibilityInfo().active) {
            observer_state_consistent = false;
        }
    });

    first->setActive(false);
    CHECK(menu.accessibilityActiveDescendant() == nullptr);
    CHECK_FALSE(first->accessibilityInfo().active);

    first->setActive(true);
    CHECK(menu.accessibilityActiveDescendant() == first);
    second->setActive(true);
    CHECK(menu.accessibilityActiveDescendant() == second);
    CHECK_FALSE(first->accessibilityInfo().active);
    CHECK(second->accessibilityInfo().active);

    int activation_count = 0;
    menu.setActivateHandler([&activation_count](std::size_t) { ++activation_count; });
    Event enter;
    enter.type_ = EventType::KeyDown;
    enter.key_ = KeyCode::Enter;

    second->setEnabled(false);
    CHECK(menu.accessibilityActiveDescendant() == nullptr);
    CHECK_FALSE(second->accessibilityInfo().active);
    menu.handleKeyEvent(enter);
    CHECK(activation_count == 0);

    second->setEnabled(true);
    second->setActive(true);
    second->setVisible(false);
    CHECK(menu.accessibilityActiveDescendant() == nullptr);
    menu.handleKeyEvent(enter);
    CHECK(activation_count == 0);

    second->setVisible(true);
    second->setActive(true);
    second->setAccessibilityHidden(true);
    CHECK(menu.accessibilityActiveDescendant() == nullptr);
    menu.handleKeyEvent(enter);
    CHECK(activation_count == 0);

    second->setAccessibilityHidden(false);
    second->setActive(true);
    menu.setVisible(false);
    CHECK(menu.accessibilityActiveDescendant() == nullptr);
    menu.handleKeyEvent(enter);
    CHECK(activation_count == 0);

    menu.setVisible(true);
    CHECK(menu.accessibilityActiveDescendant() == second);
    CHECK(observer_state_consistent);
}

TEST_CASE("Viewport accessibility promotes containers and scrolls both axes",
          "[UI][Accessibility][Viewport]") {
    Viewport viewport;
    viewport.setHorizontalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setVerticalScrollBarVisibility(ScrollBarVisibility::Never);
    auto& button = viewport.contentView().addChild<Button>("Inside");
    viewport.setContentSize({300.0, 200.0});
    viewport.setScrollStep(10.0);
    viewport.layoutPositioning(Rectd{0.0, 0.0, 100.0, 100.0});

    CHECK(viewport.accessibilityInfo().role == AccessibilityRole::ScrollArea);
    const auto children = collectAccessibilityChildren(viewport);
    REQUIRE(children.size() == 1);
    CHECK(children[0] == &button);

    const auto tree = collectAccessibilityTree(viewport);
    REQUIRE(tree.size() == 1);
    CHECK(tree[0].element == &button);
    CHECK(tree[0].depth == 0);

    auto info = viewport.accessibilityInfo();
    REQUIRE(info.scroll_value.has_value());
    CHECK(info.scroll_value->maximum_x == Approx(200.0));
    CHECK(info.scroll_value->maximum_y == Approx(100.0));
    CHECK(info.scroll_value->step == Approx(10.0));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::ScrollLeft));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::ScrollRight));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::ScrollUp));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::ScrollDown));

    CHECK(viewport.performAccessibilityAction(AccessibilityAction::ScrollRight));
    CHECK(viewport.performAccessibilityAction(AccessibilityAction::ScrollDown));
    CHECK(viewport.scrollPosition().x == Approx(10.0));
    CHECK(viewport.scrollPosition().y == Approx(10.0));
    CHECK(viewport.performAccessibilityAction(AccessibilityAction::ScrollLeft));
    CHECK(viewport.performAccessibilityAction(AccessibilityAction::ScrollUp));
    CHECK(viewport.scrollPosition().x == Approx(0.0));
    CHECK(viewport.scrollPosition().y == Approx(0.0));
    CHECK_FALSE(viewport.performAccessibilityAction(AccessibilityAction::ScrollLeft));
    CHECK_FALSE(viewport.performAccessibilityAction(AccessibilityAction::ScrollUp));

    viewport.setScrollPosition({200.0, 100.0});
    info = viewport.accessibilityInfo();
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::ScrollLeft));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::ScrollRight));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::ScrollUp));
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::ScrollDown));
    CHECK_FALSE(viewport.performAccessibilityAction(AccessibilityAction::ScrollRight));
    CHECK_FALSE(viewport.performAccessibilityAction(AccessibilityAction::ScrollDown));

    Viewport fitting_viewport;
    fitting_viewport.setHorizontalScrollBarVisibility(ScrollBarVisibility::Never);
    fitting_viewport.setVerticalScrollBarVisibility(ScrollBarVisibility::Never);
    fitting_viewport.setContentSize({50.0, 50.0});
    fitting_viewport.layoutPositioning(Rectd{0.0, 0.0, 100.0, 100.0});
    info = fitting_viewport.accessibilityInfo();
    REQUIRE(info.scroll_value.has_value());
    CHECK(info.scroll_value->maximum_x == Approx(0.0));
    CHECK(info.scroll_value->maximum_y == Approx(0.0));
    CHECK(info.actions == AccessibilityAction::None);
    CHECK_FALSE(fitting_viewport.performAccessibilityAction(AccessibilityAction::ScrollRight));
}

TEST_CASE("Integer viewport accessibility uses the effective scroll range",
          "[UI][Accessibility][Viewport]") {
    Viewport viewport;
    viewport.setHorizontalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setVerticalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setIntegerScrollPositionEnabled(true);
    viewport.setContentSize({100.5, 100.5});
    viewport.layoutPositioning(Rectd{0.0, 0.0, 100.0, 100.0});

    auto info = viewport.accessibilityInfo();
    REQUIRE(info.scroll_value.has_value());
    CHECK(info.scroll_value->maximum_x == Approx(0.0));
    CHECK(info.scroll_value->maximum_y == Approx(0.0));
    CHECK(info.actions == AccessibilityAction::None);
    CHECK_FALSE(viewport.performAccessibilityAction(AccessibilityAction::ScrollRight));
    CHECK_FALSE(viewport.performAccessibilityAction(AccessibilityAction::ScrollDown));
    CHECK(viewport.scrollPosition().x == Approx(0.0));
    CHECK(viewport.scrollPosition().y == Approx(0.0));

    viewport.setContentSize({101.5, 101.5});
    info = viewport.accessibilityInfo();
    REQUIRE(info.scroll_value.has_value());
    CHECK(info.scroll_value->maximum_x == Approx(1.0));
    CHECK(info.scroll_value->maximum_y == Approx(1.0));
    CHECK(viewport.performAccessibilityAction(AccessibilityAction::ScrollRight));
    CHECK(viewport.scrollPosition().x == Approx(1.0));
    CHECK_FALSE(viewport.performAccessibilityAction(AccessibilityAction::ScrollRight));
}

TEST_CASE("Viewport scrollbar geometry changes emit accessibility notifications",
          "[UI][Accessibility][Viewport]") {
    Viewport viewport;
    viewport.setHorizontalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setVerticalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setContentSize({300.0, 200.0});
    viewport.layoutPositioning(Rectd{0.0, 0.0, 100.0, 100.0});

    int change_count = 0;
    auto connection = viewport.accessibilityChanged.connect([&change_count]() { ++change_count; });

    viewport.setHorizontalScrollBarVisibility(ScrollBarVisibility::Always);
    CHECK(change_count == 1);
    viewport.setHorizontalScrollBarVisibility(ScrollBarVisibility::Always);
    CHECK(change_count == 1);

    viewport.setScrollBarThickness(20.0);
    CHECK(change_count == 2);
    viewport.setScrollBarThickness(20.0);
    CHECK(change_count == 2);
}

TEST_CASE("Text document accessibility shares snapshots and avoids duplicate content",
          "[UI][Accessibility][TextEditor]") {
    Text::TextDocument document;
    document.assign("First\nSecond");

    ParagraphLayoutView paragraph_view;
    int replacement_notification_count = 0;
    auto paragraph_connection = paragraph_view.accessibilityChanged.connect(
        [&replacement_notification_count]() { ++replacement_notification_count; });
    paragraph_view.setDocument(document);
    CHECK(replacement_notification_count == 1);

    const auto first_info = paragraph_view.accessibilityInfo();
    const auto second_info = paragraph_view.accessibilityInfo();
    CHECK(first_info.role == AccessibilityRole::TextDocument);
    REQUIRE(first_info.value != nullptr);
    CHECK(*first_info.value == document.plainText());
    CHECK(first_info.value == second_info.value);

    auto* first_paragraph = document.paragraph(0);
    REQUIRE(first_paragraph != nullptr);
    first_paragraph->setText("Edited directly");
    const auto paragraph_edit_info = paragraph_view.accessibilityInfo();
    REQUIRE(paragraph_edit_info.value != nullptr);
    CHECK(*paragraph_edit_info.value == document.plainText());
    CHECK(paragraph_edit_info.value != first_info.value);

    document.assign("Changed");
    const auto changed_info = paragraph_view.accessibilityInfo();
    REQUIRE(changed_info.value != nullptr);
    CHECK(*changed_info.value == "Changed");
    CHECK(changed_info.value != paragraph_edit_info.value);

    TextEditor editor;
    editor.setDocument(std::move(document));
    auto editor_info = editor.accessibilityInfo();
    CHECK(editor_info.role == AccessibilityRole::TextArea);
    REQUIRE(editor_info.value != nullptr);
    CHECK(*editor_info.value == "Changed");
    REQUIRE(editor_info.editable.has_value());
    CHECK(*editor_info.editable);
    CHECK(hasAccessibilityAction(editor_info.actions, AccessibilityAction::SelectAll));
    CHECK(editor.editorView().accessibilityHidden());

    const auto tree = collectAccessibilityTree(editor, true);
    REQUIRE(tree.size() == 1);
    CHECK(tree[0].element == &editor);
    CHECK(collectAccessibilityTree(editor).empty());

    editor.setEditable(false);
    editor_info = editor.accessibilityInfo();
    REQUIRE(editor_info.editable.has_value());
    CHECK_FALSE(*editor_info.editable);
    CHECK(hasAccessibilityAction(editor_info.actions, AccessibilityAction::SelectAll));
    CHECK(editor.performAccessibilityAction(AccessibilityAction::SelectAll));
    CHECK(editor.controller().state().hasSelection());

    const auto previous_value = editor_info.value;
    Text::TextDocument replacement;
    replacement.assign("Replacement");
    editor.setDocument(std::move(replacement));
    editor_info = editor.accessibilityInfo();
    REQUIRE(editor_info.value != nullptr);
    CHECK(*editor_info.value == "Replacement");
    CHECK(editor_info.value != previous_value);
    CHECK_FALSE(editor.performAccessibilityAction(AccessibilityAction::Press));
}
