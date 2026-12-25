#include <catch2/catch_test_macros.hpp>

#include <grain/UI/Button.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/TextField.hpp>
#include <grain/UI/UIMenuItem.hpp>
#include <grain/UI/UIStyle.hpp>
#include <grain/UI/View.hpp>

#include <limits>
#include <stdexcept>
#include <string>

using namespace Grain;

namespace {

void expectNoLayout(View& root, int& notifications) {
    const int before = notifications;
    root.updateLayoutIfNeeded();
    root.updateLayoutIfNeeded();
    root.updateLayoutIfNeeded();
    CHECK(notifications == before);
}

void expectLayoutAndStability(View& root, int& notifications) {
    const int before = notifications;
    root.updateLayoutIfNeeded();
    CHECK(notifications > before);
    root.updateLayoutIfNeeded();
    const int settled = notifications;
    root.updateLayoutIfNeeded();
    CHECK(notifications == settled);
}

} // namespace

TEST_CASE("FontCache shares ownership without keeping fonts alive", "[Style][Font]") {
    FontCache cache;
    FontStyle style;
    style.family = "Helvetica";
    style.size = 17.0F;

    auto first = cache.get(style);
    auto second = cache.get(style);
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    CHECK(first->isValid());
    CHECK(first == second);

    std::weak_ptr<const Font> weak = first;
    first.reset();
    second.reset();
    CHECK(weak.expired());

    auto invalid_size = style;
    invalid_size.size = std::numeric_limits<float>::quiet_NaN();
    CHECK(invalid_size == invalid_size);
    const auto fallback = cache.get(invalid_size);
    REQUIRE(fallback != nullptr);
    CHECK(fallback->size() == 15.0F);

    auto empty_family = style;
    empty_family.family.clear();
    const auto family_fallback = cache.get(empty_family);
    REQUIRE(family_fallback != nullptr);
    CHECK(family_fallback->isValid());
    CHECK(family_fallback->size() == 17.0F);
}

TEST_CASE("Components share cached fonts but copy their visual styles", "[Style][Font]") {
    Button button;
    Label label;
    TextField field;

    FontStyle font_style;
    font_style.family = "Helvetica";
    font_style.size = 19.0F;
    button.setFontStyle(font_style);
    label.setFontStyle(font_style);
    field.setFontStyle(font_style);

    REQUIRE(button.font() != nullptr);
    CHECK(button.font() == label.font());
    CHECK(button.font() == field.font());

    auto button_style = button.style();
    button_style.visual.normal.background = {1.0F, 0.0F, 0.0F, 1.0F};
    button.setStyle(button_style);

    CHECK(button.style().visual.normal.background == Color{1.0F, 0.0F, 0.0F, 1.0F});
    CHECK(label.style().visual.normal.background != button.style().visual.normal.background);
    CHECK(field.style().visual.normal.background != button.style().visual.normal.background);
}

TEST_CASE("Component style changes distinguish redraw from layout", "[Style][Invalidation]") {
    View root;
    auto& component = root.addChild<Component>();
    root.setLayoutBounds(Rectd{0.0, 0.0, 100.0, 60.0});
    root.updateLayoutIfNeeded();

    int notifications = 0;
    auto connection = root.layoutChanged.connect([&] { ++notifications; });

    auto style = component.style();
    style.visual.normal.background = {1.0F, 0.0F, 0.0F, 1.0F};
    component.setStyle(style);
    expectNoLayout(root, notifications);

    style = component.style();
    style.element.focus.color = {0.0F, 1.0F, 0.0F, 1.0F};
    component.setStyle(style);
    expectNoLayout(root, notifications);

    style = component.style();
    style.visual.font.size = 18.0F;
    component.setStyle(style);
    expectLayoutAndStability(root, notifications);

    style = component.style();
    style.element.padding.left = 4.0;
    component.setStyle(style);
    expectLayoutAndStability(root, notifications);

    component.setStyle(style);
    expectNoLayout(root, notifications);
}

TEST_CASE("View background and focus styles are redraw-only", "[Style][Invalidation]") {
    View root;
    root.setLayoutBounds(Rectd{0.0, 0.0, 100.0, 60.0});
    root.updateLayoutIfNeeded();

    int notifications = 0;
    auto connection = root.layoutChanged.connect([&] { ++notifications; });

    auto style = root.style();
    style.background = {0.1F, 0.2F, 0.3F, 1.0F};
    root.setStyle(style);
    expectNoLayout(root, notifications);
    CHECK(root.style().background == Color{0.1F, 0.2F, 0.3F, 1.0F});

    style = root.style();
    style.element.focus.line_width = 3.0;
    root.setStyle(style);
    expectNoLayout(root, notifications);

    style = root.style();
    style.element.padding.top = 5.0;
    root.setStyle(style);
    expectLayoutAndStability(root, notifications);
}

TEST_CASE("Label policies invalidate layout only when measurement can change",
          "[Style][Label][Invalidation]") {
    View root;
    auto& label = root.addChild<Label>("one two three");
    root.setLayoutBounds(Rectd{0.0, 0.0, 100.0, 60.0});
    root.updateLayoutIfNeeded();

    int notifications = 0;
    auto connection = root.layoutChanged.connect([&] { ++notifications; });

    label.setTextColor({1.0F, 0.0F, 0.0F, 1.0F});
    expectNoLayout(root, notifications);
    label.setAlignment(Alignment::Right);
    expectNoLayout(root, notifications);

    label.setWrappingMode(TextWrappingMode::Word);
    expectLayoutAndStability(root, notifications);
    label.setTruncationMode(TextTruncationMode::Tail);
    expectLayoutAndStability(root, notifications);
    label.setMaximumLines(2);
    expectLayoutAndStability(root, notifications);

    FontStyle font_style = label.fontStyle();
    font_style.size = 18.0F;
    label.setFontStyle(font_style);
    expectLayoutAndStability(root, notifications);
}

TEST_CASE("Slider color and geometry setters use their required invalidation",
          "[Style][Slider][Invalidation]") {
    View root;
    auto& slider = root.addChild<Slider>(0.0, 100.0, 50.0);
    root.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 40.0});
    root.updateLayoutIfNeeded();

    int notifications = 0;
    auto connection = root.layoutChanged.connect([&] { ++notifications; });

    slider.setTrackColor({0.1F, 0.1F, 0.1F, 1.0F});
    slider.setIndicatorColor({0.2F, 0.2F, 0.2F, 1.0F});
    slider.setHandleColor({0.3F, 0.3F, 0.3F, 1.0F});
    expectNoLayout(root, notifications);
    CHECK(slider.trackColor() == Color{0.1F, 0.1F, 0.1F, 1.0F});
    CHECK(slider.indicatorColor() == Color{0.2F, 0.2F, 0.2F, 1.0F});
    CHECK(slider.handleColor() == Color{0.3F, 0.3F, 0.3F, 1.0F});

    int orientation_notifications = 0;
    auto orientation_connection = slider.orientationChanged.connect(
        [&](Slider::Orientation) { ++orientation_notifications; });
    slider.setOrientation(Slider::Orientation::Vertical);
    expectLayoutAndStability(root, notifications);
    CHECK(orientation_notifications == 1);
    slider.setOrientation(Slider::Orientation::Vertical);
    expectNoLayout(root, notifications);
    CHECK(orientation_notifications == 1);

    slider.setHandleSize({20.0, 10.0});
    expectLayoutAndStability(root, notifications);
    slider.setPadding(3.0);
    expectLayoutAndStability(root, notifications);
    slider.setTrackSize(6.0);
    expectLayoutAndStability(root, notifications);
}

TEST_CASE("Content and mode notifications emit once after committed changes",
          "[Style][Notifications]") {
    Button button("A");
    int title_notifications = 0;
    auto title_connection = button.titleChanged.connect([&] { ++title_notifications; });
    button.setTitle("B");
    button.setTitle("B");
    CHECK(title_notifications == 1);

    Label label("A");
    int text_notifications = 0;
    auto text_connection = label.textChanged.connect([&] { ++text_notifications; });
    label.setText("B");
    label.setText("B");
    CHECK(text_notifications == 1);

    const std::string invalid{"\xC3\x28"};
    REQUIRE_THROWS_AS(label.setText(invalid), std::invalid_argument);
    CHECK(label.text() == "B");
    CHECK(text_notifications == 1);

    Component component;
    int editable_notifications = 0;
    int number_notifications = 0;
    auto editable_connection =
        component.editableChanged.connect([&](bool) { ++editable_notifications; });
    auto number_connection =
        component.numberModeChanged.connect([&](bool) { ++number_notifications; });
    component.setEditable(true);
    component.setEditable(true);
    component.setNumberMode(true);
    component.setNumberMode(true);
    CHECK(editable_notifications == 1);
    CHECK(number_notifications == 1);
}

TEST_CASE("TextField numeric mode emits the shared mode notification once",
          "[Style][TextField][Notifications]") {
    TextField field;
    int notifications = 0;
    auto connection = field.numberModeChanged.connect([&](bool) { ++notifications; });

    field.setNumberMode(true);
    field.setNumberMode(true);
    CHECK(notifications == 1);
    field.setNumberMode(false);
    field.setNumberMode(false);
    CHECK(notifications == 2);
}

TEST_CASE("One visual style can theme different standard widgets", "[Style][Theme]") {
    LayoutComponentStyle theme;
    theme.visual = defaultButtonVisualStyle();
    theme.visual.font.family = "Helvetica";
    theme.visual.font.size = 18.0F;
    theme.visual.normal.background = {0.2F, 0.4F, 0.6F, 1.0F};
    theme.visual.normal.foreground = {1.0F, 1.0F, 1.0F, 1.0F};
    theme.element.focus.color = {0.8F, 0.1F, 0.1F, 1.0F};

    Button button;
    Label label;
    UIMenuItem menu_item;
    TextField field;
    Slider slider;
    button.setStyle(theme);
    label.setStyle(theme);
    menu_item.setStyle(theme);
    field.setStyle(theme);
    slider.setStyle(theme);

    for (const auto* component :
         {static_cast<const Component*>(&button), static_cast<const Component*>(&label),
          static_cast<const Component*>(&menu_item), static_cast<const Component*>(&field),
          static_cast<const Component*>(&slider)}) {
        CHECK(component->style().visual.normal.background == theme.visual.normal.background);
        CHECK(component->style().visual.normal.foreground == theme.visual.normal.foreground);
        CHECK(component->style().element.focus.color == theme.element.focus.color);
        CHECK(component->fontStyle() == theme.visual.font);
    }

    LayoutViewStyle view_theme;
    view_theme.background = {0.3F, 0.3F, 0.3F, 1.0F};
    View view;
    view.setStyle(view_theme);
    CHECK(view.style().background == view_theme.background);
}
