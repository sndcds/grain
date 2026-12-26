#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "../../src/Platform/macOS/GrainAccessibilityElement.hpp"
#include "../../src/UI/MenuPopupView.hpp"

#include <grain/Image/Image.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/CheckBox.hpp>
#include <grain/UI/ImageView.hpp>
#include <grain/UI/ProgressIndicator.hpp>
#include <grain/UI/RadioButton.hpp>
#include <grain/UI/SearchField.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/TextField.hpp>
#include <grain/UI/View.hpp>
#include <grain/UI/Viewport.hpp>

#include <memory>
#include <string>
#include <vector>

using namespace Grain;

using Catch::Approx;

namespace {

std::string stringFromNSString(NSString* value) {
    return value != nil ? std::string(value.UTF8String) : std::string{};
}

void suppressNotifications(GrainAccessibilityElement* wrapper) {
    [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
      (void)target;
      (void)name;
    }];
}

} // namespace

@interface GrainAccessibilityElement (SearchFieldTestActions)
- (BOOL)performClearAction;
- (BOOL)performCancelAction;
@end

@interface FakeAccessibilityRoot : NSObject <GrainAccessibilityRoot>
@end

@implementation FakeAccessibilityRoot

- (NSRect)grainAccessibilityFrameForElement:(Grain::UIElement*)element {
    const auto& bounds = element->bounds();
    return NSMakeRect(bounds.x + 100.0, bounds.y + 200.0, bounds.width, bounds.height);
}

- (NSWindow*)grainAccessibilityWindow {
    return nil;
}

@end

TEST_CASE("Native accessibility wrapper maps Button state and actions",
          "[Accessibility][Native][Button]") {
    FakeAccessibilityRoot* root = [[FakeAccessibilityRoot alloc] init];
    View view;
    auto& button = view.addChild<Button>("Save");
    button.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});

    int click_count = 0;
    auto click_connection = button.clicked.connect([&click_count]() { ++click_count; });

    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&button
                                                                                       root:root
                                                                                     parent:nil];

    int notification_count = 0;
    int* notification_count_ptr = &notification_count;
    std::string last_notification;
    std::string* last_notification_ptr = &last_notification;
    [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
      (void)target;
      ++(*notification_count_ptr);
      *last_notification_ptr = stringFromNSString(name);
    }];

    CHECK(stringFromNSString([wrapper accessibilityRole]) ==
          stringFromNSString(NSAccessibilityButtonRole));
    CHECK(stringFromNSString([wrapper accessibilityLabel]) == "Save");
    CHECK([wrapper isAccessibilityElement]);
    CHECK([wrapper isAccessibilityEnabled]);
    CHECK([wrapper accessibilityPerformPress]);
    CHECK(click_count == 1);
    CHECK(notification_count == 0);

    button.setEnabled(false);
    CHECK(notification_count == 0);
    [wrapper flushNotifications];
    CHECK(notification_count == 1);
    CHECK(last_notification == stringFromNSString(NSAccessibilityLayoutChangedNotification));
    CHECK_FALSE([wrapper isAccessibilityEnabled]);
    CHECK_FALSE([wrapper accessibilityPerformPress]);
    CHECK(click_count == 1);

    [wrapper invalidate];
    CHECK(wrapper.element == nullptr);
    [wrapper release];
    [root release];
}

TEST_CASE("Native secure transition never exposes plaintext to notification clients",
          "[Accessibility][Native][TextField]") {
    FakeAccessibilityRoot* root = [[FakeAccessibilityRoot alloc] init];
    TextField field;
    field.setNumberMode(true);
    field.setValueRangeReal64(0.0, 10.0);
    static_cast<void>(field.setValue(FixValue(2.0)));
    field.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});

    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&field
                                                                                       root:root
                                                                                     parent:nil];

    int notification_count = 0;
    int* notification_count_ptr = &notification_count;
    bool value_was_nil = false;
    bool* value_was_nil_ptr = &value_was_nil;
    void* context = static_cast<void*>(wrapper);
    [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
      (void)target;
      (void)name;
      auto* current = static_cast<GrainAccessibilityElement*>(context);
      ++(*notification_count_ptr);
      *value_was_nil_ptr = [current accessibilityValue] == nil;
    }];

    field.setPasswordMode(true);
    CHECK(notification_count == 0);
    [wrapper flushNotifications];
    CHECK(notification_count == 1);
    CHECK(value_was_nil);
    CHECK([wrapper accessibilityValue] == nil);
    CHECK(stringFromNSString([wrapper accessibilityRole]) ==
          stringFromNSString(NSAccessibilityTextFieldRole));
    CHECK(stringFromNSString([wrapper accessibilitySubrole]) ==
          stringFromNSString(NSAccessibilitySecureTextFieldSubrole));
    CHECK([wrapper isAccessibilityProtectedContent]);

    [wrapper release];
    [root release];
}

TEST_CASE("Native wrapper invalidates externally retained children after C++ deletion",
          "[Accessibility][Native][Lifetime]") {
    FakeAccessibilityRoot* root = [[FakeAccessibilityRoot alloc] init];
    View view;
    view.setLayoutBounds(Rectd{0.0, 0.0, 300.0, 200.0});
    auto& first = view.addChild<Button>("First");
    first.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});

    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&view
                                                                                       root:root
                                                                                     parent:nil];
    suppressNotifications(wrapper);

    NSArray* children = [wrapper accessibilityChildren];
    REQUIRE(children.count == 1);
    GrainAccessibilityElement* first_wrapper = [[children objectAtIndex:0] retain];
    CHECK(first_wrapper.element == &first);
    CHECK([first_wrapper accessibilityParent] == wrapper);

    CHECK(view.removeChild(&first));
    children = [wrapper accessibilityChildren];
    CHECK(children.count == 0);
    CHECK(first_wrapper.element == nullptr);
    CHECK([first_wrapper accessibilityParent] == nil);
    CHECK_FALSE([first_wrapper accessibilityPerformPress]);
    CHECK(NSEqualRects([first_wrapper accessibilityFrame], NSZeroRect));
    [first_wrapper release];

    auto& second = view.addChild<Button>("Second");
    second.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    children = [wrapper accessibilityChildren];
    REQUIRE(children.count == 1);
    CHECK([[children objectAtIndex:0] element] == &second);

    [wrapper invalidate];
    [wrapper release];
    [root release];
}

TEST_CASE("Native wrapper maps frames hit testing and focused elements",
          "[Accessibility][Native][Geometry]") {
    FakeAccessibilityRoot* root = [[FakeAccessibilityRoot alloc] init];
    View view;
    auto& button = view.addChild<Button>("Hit");
    view.setLayoutBounds(Rectd{0.0, 0.0, 300.0, 200.0});
    view.updateLayoutIfNeeded();

    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&view
                                                                                       root:root
                                                                                     parent:nil];
    suppressNotifications(wrapper);

    NSArray* children = [wrapper accessibilityChildren];
    REQUIRE(children.count == 1);
    GrainAccessibilityElement* child = [children objectAtIndex:0];
    suppressNotifications(child);

    const auto& bounds = button.bounds();
    const NSRect expected =
        NSMakeRect(bounds.x + 100.0, bounds.y + 200.0, bounds.width, bounds.height);
    CHECK(NSEqualRects([child accessibilityFrame], expected));

    const NSPoint center = NSMakePoint(bounds.centerX() + 100.0, bounds.centerY() + 200.0);
    CHECK([wrapper accessibilityHitTest:center] == child);

    Event tab;
    tab.type_ = EventType::KeyDown;
    tab.key_ = KeyCode::Tab;
    view.handleKeyEvent(tab);
    REQUIRE(view.focusedElement() == &button);
    CHECK([wrapper findElement:&button] == child);
    CHECK([child isAccessibilityFocused]);

    [wrapper release];
    [root release];
}

TEST_CASE("Native wrapper keeps menu active and selected descendants distinct",
          "[Accessibility][Native][Menu]") {
    FakeAccessibilityRoot* root = [[FakeAccessibilityRoot alloc] init];
    MenuPopupView menu;
    MenuPopupLayout layout;

    auto* first = menu.addMenuItem(PopupItem{.label = "First"}, layout.item, layout.separator);
    PopupItem selectable_item{.label = "Selectable"};
    selectable_item.status = PopupItemStatus::Selectable;
    auto* second = menu.addMenuItem(selectable_item, layout.item, layout.separator);
    PopupItem selected_item{.label = "Selected"};
    selected_item.status = PopupItemStatus::Selectable | PopupItemStatus::Selected;
    auto* third = menu.addMenuItem(selected_item, layout.item, layout.separator);
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    REQUIRE(third != nullptr);
    menu.setLayoutBounds(Rectd{0.0, 0.0, 300.0, 200.0});
    first->layoutPositioning(Rectd{0.0, 0.0, 200.0, 30.0});
    second->layoutPositioning(Rectd{0.0, 40.0, 200.0, 30.0});
    third->layoutPositioning(Rectd{0.0, 80.0, 200.0, 30.0});
    menu.initializeActiveItem();

    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&menu
                                                                                       root:root
                                                                                     parent:nil];
    suppressNotifications(wrapper);

    NSArray* children = [wrapper accessibilityChildren];
    REQUIRE(children.count == 3);
    for (GrainAccessibilityElement* child in children) {
        suppressNotifications(child);
    }

    CHECK([wrapper accessibilityActiveDescendant] == [children objectAtIndex:0]);
    NSArray* selected = [wrapper accessibilitySelectedChildren];
    REQUIRE(selected.count == 1);
    CHECK([selected objectAtIndex:0] == [children objectAtIndex:2]);

    second->setActive(true);
    CHECK([wrapper accessibilityActiveDescendant] == [children objectAtIndex:1]);
    CHECK(second->accessibilityInfo().active);
    REQUIRE(second->accessibilityInfo().selected.has_value());
    CHECK_FALSE(*second->accessibilityInfo().selected);

    selected = [wrapper accessibilitySelectedChildren];
    REQUIRE(selected.count == 1);
    CHECK([selected objectAtIndex:0] == [children objectAtIndex:2]);

    [wrapper release];
    [root release];
}

TEST_CASE("Native wrapper maps Slider values and standard increment actions",
          "[Accessibility][Native][Slider]") {
    FakeAccessibilityRoot* root = [[FakeAccessibilityRoot alloc] init];
    Slider slider(0, 10, 5);
    slider.setStep(FixValue(1));
    slider.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});

    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&slider
                                                                                       root:root
                                                                                     parent:nil];
    suppressNotifications(wrapper);

    CHECK([[wrapper accessibilityValue] doubleValue] == Approx(5.0));
    CHECK([[wrapper accessibilityMinValue] doubleValue] == Approx(0.0));
    CHECK([[wrapper accessibilityMaxValue] doubleValue] == Approx(10.0));
    CHECK([wrapper accessibilityPerformIncrement]);
    CHECK(slider.value() == FixValue(6));
    CHECK([wrapper accessibilityPerformDecrement]);
    CHECK(slider.value() == FixValue(5));
    CHECK([wrapper accessibilityCustomActions] == nil);

    [wrapper release];
    [root release];
}

TEST_CASE("Native wrapper maps toggle progress and image accessibility",
          "[Accessibility][Native][Controls]") {
    FakeAccessibilityRoot* root = [[FakeAccessibilityRoot alloc] init];

    SECTION("CheckBox role value and Press notification") {
        CheckBox box("Check");
        box.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
        GrainAccessibilityElement* wrapper =
            [[GrainAccessibilityElement alloc] initWithElement:&box root:root parent:nil];

        struct Observation {
            int count = 0;
            std::string name;
            id target = nil;
        } observation;
        void* context = &observation;
        [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
          auto* current = static_cast<Observation*>(context);
          ++current->count;
          current->name = stringFromNSString(name);
          current->target = target;
        }];

        CHECK(stringFromNSString([wrapper accessibilityRole]) ==
              stringFromNSString(NSAccessibilityCheckBoxRole));
        REQUIRE([wrapper accessibilityValue] != nil);
        CHECK_FALSE([[wrapper accessibilityValue] boolValue]);
        CHECK_FALSE([wrapper isAccessibilitySelected]);
        CHECK([wrapper accessibilityPerformPress]);
        CHECK(box.checked());
        CHECK([wrapper isAccessibilitySelected]);
        REQUIRE([wrapper accessibilityValue] != nil);
        CHECK([[wrapper accessibilityValue] boolValue]);
        CHECK(observation.count == 0);

        [wrapper flushNotifications];
        CHECK(observation.count == 1);
        CHECK(observation.name == stringFromNSString(NSAccessibilityValueChangedNotification));
        CHECK(observation.target == wrapper);
        [wrapper release];
    }

    SECTION("RadioButton role value and notification") {
        RadioButton button("Radio");
        button.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
        GrainAccessibilityElement* wrapper =
            [[GrainAccessibilityElement alloc] initWithElement:&button root:root parent:nil];

        struct Observation {
            int count = 0;
            std::string name;
            id target = nil;
        } observation;
        void* context = &observation;
        [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
          auto* current = static_cast<Observation*>(context);
          ++current->count;
          current->name = stringFromNSString(name);
          current->target = target;
        }];

        CHECK(stringFromNSString([wrapper accessibilityRole]) ==
              stringFromNSString(NSAccessibilityRadioButtonRole));
        REQUIRE([wrapper accessibilityValue] != nil);
        CHECK_FALSE([[wrapper accessibilityValue] boolValue]);
        button.setChecked(true);
        [wrapper flushNotifications];

        REQUIRE([wrapper accessibilityValue] != nil);
        CHECK([[wrapper accessibilityValue] boolValue]);
        CHECK([wrapper isAccessibilitySelected]);
        CHECK(observation.count == 1);
        CHECK(observation.name == stringFromNSString(NSAccessibilityValueChangedNotification));
        CHECK(observation.target == wrapper);
        [wrapper release];
    }

    SECTION("Coalesced title and checked changes deliver both notifications") {
        CheckBox box("Before");
        box.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
        GrainAccessibilityElement* wrapper =
            [[GrainAccessibilityElement alloc] initWithElement:&box root:root parent:nil];

        std::vector<std::string> names;
        void* context = &names;
        [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
          (void)target;
          auto* current = static_cast<std::vector<std::string>*>(context);
          current->push_back(stringFromNSString(name));
        }];

        box.setTitle("After");
        box.setChecked(true);
        [wrapper flushNotifications];

        REQUIRE(names.size() == 2);
        CHECK(names[0] == stringFromNSString(NSAccessibilityValueChangedNotification));
        CHECK(names[1] == stringFromNSString(NSAccessibilityTitleChangedNotification));
        [wrapper release];
    }

    SECTION("Invalidation during coalesced delivery cancels remaining notifications") {
        CheckBox box("Before");
        box.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
        GrainAccessibilityElement* wrapper =
            [[GrainAccessibilityElement alloc] initWithElement:&box root:root parent:nil];

        struct Observation {
            GrainAccessibilityElement* wrapper;
            std::vector<std::string> names;
        } observation{wrapper, {}};
        void* context = &observation;
        [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
          (void)target;
          auto* current = static_cast<Observation*>(context);
          current->names.push_back(stringFromNSString(name));
          [current->wrapper invalidate];
        }];

        box.setTitle("After");
        box.setChecked(true);
        [wrapper flushNotifications];

        REQUIRE(observation.names.size() == 1);
        CHECK(observation.names[0] == stringFromNSString(NSAccessibilityValueChangedNotification));
        CHECK(wrapper.element == nullptr);
        [wrapper release];
    }

    SECTION("Handler transition preserves undelivered coalesced notifications") {
        CheckBox box("Before");
        box.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
        GrainAccessibilityElement* wrapper =
            [[GrainAccessibilityElement alloc] initWithElement:&box root:root parent:nil];

        struct Observation {
            GrainAccessibilityElement* wrapper;
            std::vector<std::string> first_names;
            std::vector<std::string> second_names;
            bool transitioned = false;
        } observation{wrapper, {}, {}};
        void* context = &observation;
        [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
          (void)target;
          auto* current = static_cast<Observation*>(context);
          current->first_names.push_back(stringFromNSString(name));
          if (!current->transitioned) {
              current->transitioned = true;
              [current->wrapper setNotificationHandler:nil];
          }
        }];

        box.setTitle("After");
        box.setChecked(true);
        [wrapper flushNotifications];

        REQUIRE(observation.first_names.size() == 1);
        CHECK(observation.first_names[0] ==
              stringFromNSString(NSAccessibilityValueChangedNotification));
        CHECK(observation.second_names.empty());

        [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
          (void)target;
          auto* current = static_cast<Observation*>(context);
          current->second_names.push_back(stringFromNSString(name));
        }];
        [wrapper flushNotifications];

        REQUIRE(observation.second_names.size() == 1);
        CHECK(observation.second_names[0] ==
              stringFromNSString(NSAccessibilityTitleChangedNotification));
        [wrapper release];
    }

    SECTION("Indicator geometry notifies after layout") {
        View view;
        view.setLayoutBounds(Rectd{0.0, 0.0, 240.0, 80.0});
        auto& box = view.addChild<CheckBox>("Layout");
        view.updateLayoutIfNeeded();
        const double initial_preferred = box.preferredSize().width;

        GrainAccessibilityElement* wrapper =
            [[GrainAccessibilityElement alloc] initWithElement:&view root:root parent:nil];
        struct Observation {
            const CheckBox* box;
            double preferred_width = 0.0;
            int count = 0;
            std::string name;
        } observation{&box, 0.0, 0, {}};
        void* context = &observation;
        [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
          (void)target;
          auto* current = static_cast<Observation*>(context);
          ++current->count;
          current->name = stringFromNSString(name);
          current->preferred_width = current->box->preferredSize().width;
        }];

        box.setIndicatorSize(box.indicatorSize() + 16.0);
        CHECK(observation.count == 0);
        view.updateLayoutIfNeeded();
        [wrapper flushNotifications];

        CHECK(observation.count == 1);
        CHECK(observation.name == stringFromNSString(NSAccessibilityLayoutChangedNotification));
        CHECK(observation.preferred_width > initial_preferred);
        [wrapper release];
    }

    SECTION("Standalone indicator geometry notifies after explicit layout") {
        CheckBox box("Standalone");
        box.layoutSizing();
        box.layoutPreferredSizing();
        box.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
        const double initial_preferred = box.preferredSize().width;

        GrainAccessibilityElement* wrapper =
            [[GrainAccessibilityElement alloc] initWithElement:&box root:root parent:nil];
        struct Observation {
            const CheckBox* box;
            double preferred_width = 0.0;
            int count = 0;
            std::string name;
        } observation{&box, 0.0, 0, {}};
        void* context = &observation;
        [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
          (void)target;
          auto* current = static_cast<Observation*>(context);
          ++current->count;
          current->name = stringFromNSString(name);
          current->preferred_width = current->box->preferredSize().width;
        }];

        box.setIndicatorSize(box.indicatorSize() + 16.0);
        CHECK(observation.count == 0);
        box.layoutSizing();
        box.layoutPreferredSizing();
        [wrapper flushNotifications];

        CHECK(observation.count == 1);
        CHECK(observation.name == stringFromNSString(NSAccessibilityLayoutChangedNotification));
        CHECK(observation.preferred_width > initial_preferred);
        [wrapper release];
    }

    SECTION("ProgressIndicator role and numeric value") {
        ProgressIndicator progress(0.0, 100.0, 25.0);
        progress.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
        GrainAccessibilityElement* wrapper =
            [[GrainAccessibilityElement alloc] initWithElement:&progress root:root parent:nil];
        suppressNotifications(wrapper);

        CHECK(stringFromNSString([wrapper accessibilityRole]) ==
              stringFromNSString(NSAccessibilityProgressIndicatorRole));
        CHECK([[wrapper accessibilityValue] doubleValue] == Approx(25.0));
        CHECK([[wrapper accessibilityMinValue] doubleValue] == Approx(0.0));
        CHECK([[wrapper accessibilityMaxValue] doubleValue] == Approx(100.0));
        [wrapper release];
    }

    SECTION("ImageView changes from pruned empty to exposed image") {
        ImageView view;
        view.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
        GrainAccessibilityElement* wrapper =
            [[GrainAccessibilityElement alloc] initWithElement:&view root:root parent:nil];
        suppressNotifications(wrapper);
        CHECK_FALSE([wrapper isAccessibilityElement]);
        CHECK([wrapper accessibilityRole] == nil);

        auto image = std::make_shared<Image>();
        REQUIRE(image->create(2, 2, 4, Image::PixelType::UInt8));
        view.setImage(image);
        CHECK([wrapper isAccessibilityElement]);
        CHECK(stringFromNSString([wrapper accessibilityRole]) ==
              stringFromNSString(NSAccessibilityImageRole));
        [wrapper release];
    }

    [root release];
}

TEST_CASE("Native wrapper maps SearchField role subrole and custom actions",
          "[Accessibility][Native][SearchField]") {
    FakeAccessibilityRoot* root = [[FakeAccessibilityRoot alloc] init];
    SearchField field;
    field.setText("query");
    field.layoutPositioning(Rectd{0.0, 0.0, 240.0, 30.0});
    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&field
                                                                                       root:root
                                                                                     parent:nil];
    suppressNotifications(wrapper);

    int submissions = 0;
    int cleared = 0;
    int cancellations = 0;
    auto submit_connection = field.searchSubmitted.connect([&]() { ++submissions; });
    auto clear_connection = field.searchCleared.connect([&]() { ++cleared; });
    auto cancel_connection = field.searchCancelled.connect([&]() { ++cancellations; });
    CHECK(stringFromNSString([wrapper accessibilityRole]) ==
          stringFromNSString(NSAccessibilityTextFieldRole));
    CHECK(stringFromNSString([wrapper accessibilitySubrole]) ==
          stringFromNSString(NSAccessibilitySearchFieldSubrole));
    CHECK([wrapper accessibilityPerformPress]);
    CHECK(submissions == 1);

    NSArray<NSAccessibilityCustomAction*>* actions = [wrapper accessibilityCustomActions];
    bool found_clear = false;
    bool found_cancel = false;
    bool found_select_all = false;
    for (NSAccessibilityCustomAction* action in actions) {
        if ([action.name isEqualToString:@"Clear"]) {
            found_clear = true;
            CHECK(action.target == wrapper);
            CHECK(action.selector == @selector(performClearAction));
        }
        if ([action.name isEqualToString:@"Cancel"]) {
            found_cancel = true;
            CHECK(action.target == wrapper);
            CHECK(action.selector == @selector(performCancelAction));
        }
        if ([action.name isEqualToString:@"Select All"]) {
            found_select_all = true;
        }
    }
    CHECK(found_clear);
    CHECK(found_cancel);
    CHECK(found_select_all);

    CHECK([wrapper performCancelAction]);
    CHECK(cancellations == 1);
    CHECK(field.text() == "query");
    CHECK([wrapper performClearAction]);
    CHECK(cleared == 1);
    CHECK(cancellations == 1);
    CHECK(field.text().empty());
    [wrapper flushNotifications];
    actions = [wrapper accessibilityCustomActions];
    for (NSAccessibilityCustomAction* action in actions) {
        CHECK_FALSE([action.name isEqualToString:@"Clear"]);
    }

    [wrapper release];
    [root release];
}

TEST_CASE("Native wrapper exposes currently available Viewport scroll actions",
          "[Accessibility][Native][Viewport]") {
    FakeAccessibilityRoot* root = [[FakeAccessibilityRoot alloc] init];
    Viewport viewport;
    viewport.setHorizontalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setVerticalScrollBarVisibility(ScrollBarVisibility::Never);
    viewport.setContentSize({200.0, 100.0});
    viewport.layoutPositioning(Rectd{0.0, 0.0, 100.0, 100.0});

    GrainAccessibilityElement* wrapper =
        [[GrainAccessibilityElement alloc] initWithElement:&viewport root:root parent:nil];
    suppressNotifications(wrapper);

    NSArray<NSAccessibilityCustomAction*>* actions = [wrapper accessibilityCustomActions];
    REQUIRE(actions.count == 1);
    CHECK(stringFromNSString(actions[0].name) == "Scroll Right");

    viewport.setScrollPosition({100.0, 0.0});
    actions = [wrapper accessibilityCustomActions];
    REQUIRE(actions.count == 1);
    CHECK(stringFromNSString(actions[0].name) == "Scroll Left");

    [wrapper release];
    [root release];
}
