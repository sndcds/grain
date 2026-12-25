#include <catch2/catch_test_macros.hpp>

#include "../../src/Platform/macOS/GrainAccessibilityElement.hpp"
#include "../../src/Platform/macOS/GrainRootView.hpp"

#include <grain/Platform/App.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/TextField.hpp>
#include <grain/UI/View.hpp>
#include <grain/UI/Viewport.hpp>

#include <AppKit/AppKit.h>
#include <mach-o/dyld.h>

#include <limits.h>
#include <sys/wait.h>
#include <unistd.h>

#include <condition_variable>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <new>
#include <stdexcept>
#include <string>
#include <thread>

using namespace Grain;

namespace {

void suppressNotifications(GrainAccessibilityElement* wrapper) {
    [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
      (void)target;
      (void)name;
    }];
}

void drainMainQueue() {
    for (int index = 0; index < 5; ++index) {
        static_cast<void>(CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.001, true));
    }
}

constexpr char destruction_mode_environment[] = "GRAIN_ACCESSIBILITY_DESTRUCTOR_MODE";
constexpr char destruction_test_name[] =
    "Native destructor entry contains throwing public callbacks";

auto shellQuote(const std::string& value) -> std::string {
    std::string result = "'";
    for (const char character : value) {
        if (character == '\'') {
            result += "'\\''";
        } else {
            result += character;
        }
    }
    result += "'";
    return result;
}

auto destructionLogPath(const std::string& mode) -> std::string {
    return "/tmp/grain-accessibility-destructor-" + mode + "-" + std::to_string(getpid()) + ".log";
}

auto testExecutablePath() -> std::string {
    char path[PATH_MAX];
    uint32_t size = sizeof(path);
    if (_NSGetExecutablePath(path, &size) != 0) {
        return {};
    }
    return path;
}

auto runDestructionSubprocess(const std::string& mode, const std::string& executable) -> int {
    const std::string command =
        "/usr/bin/env " + shellQuote(std::string(destruction_mode_environment) + "=" + mode) + " " +
        shellQuote(executable) + " " + shellQuote(destruction_test_name) + " --rng-seed 1 > " +
        shellQuote(destructionLogPath(mode)) + " 2>&1";
    const int status = std::system(command.c_str());
    if (status == -1) {
        return -1;
    }
    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status)) {
        return 128 + WTERMSIG(status);
    }
    return 125;
}

} // namespace

@interface LifetimeFakeAccessibilityRoot : NSObject <GrainAccessibilityRoot>
@end

@implementation LifetimeFakeAccessibilityRoot

- (NSRect)grainAccessibilityFrameForElement:(Grain::UIElement*)element {
    const auto& bounds = element->bounds();
    return NSMakeRect(bounds.x + 100.0, bounds.y + 200.0, bounds.width, bounds.height);
}

- (NSWindow*)grainAccessibilityWindow {
    return nil;
}

@end

@interface DeallocTrackedAccessibilityElement : GrainAccessibilityElement {
  @public
    int* dealloc_count_;
}
@end

@implementation DeallocTrackedAccessibilityElement

- (void)dealloc {
    if (dealloc_count_ != nullptr) {
        ++(*dealloc_count_);
    }
    [super dealloc];
}

@end

class ThrowingRoleButton : public Button {
  public:
    using Button::Button;

    auto accessibilityRole() const -> AccessibilityRole override {
        throw std::runtime_error("role failure");
    }
};

class ThrowingInfoButton : public Button {
  public:
    using Button::Button;

    auto accessibilityInfo() const -> AccessibilityInfo override {
        throw std::runtime_error("info failure");
    }
};

class FailInfoView : public View {
  public:
    auto accessibilityInfo() const -> AccessibilityInfo override {
        if (fail_info) {
            throw std::runtime_error("ancestor info failure");
        }
        auto info = View::accessibilityInfo();
        info.hidden = info.hidden || hide_info;
        return info;
    }

    bool fail_info = false;
    bool hide_info = false;
};

class IgnoredFailInfoView : public FailInfoView {
  public:
    auto accessibilityRole() const -> AccessibilityRole override {
        return AccessibilityRole::Ignored;
    }
};

class FailRoleView : public View {
  public:
    auto accessibilityRole() const -> AccessibilityRole override {
        if (fail_role) {
            throw std::runtime_error("role failure");
        }
        return ignored ? AccessibilityRole::Ignored : AccessibilityRole::Group;
    }

    auto accessibilityInfo() const -> AccessibilityInfo override {
        AccessibilityInfo info;
        info.role = AccessibilityRole::Group;
        info.label = "Root";
        info.hidden = false;
        info.enabled = true;
        return info;
    }

    bool fail_role = false;
    bool ignored = false;
};

class ThrowingBoundsButton : public Button {
  public:
    using Button::Button;

    auto bounds() const -> const Rectd& override {
        throw std::runtime_error("bounds failure");
    }
};

class ThrowingActionButton : public Button {
  public:
    using Button::Button;

    auto performAccessibilityAction(AccessibilityAction action) -> bool override {
        (void)action;
        throw std::runtime_error("action failure");
    }
};

struct DestructionObservation {
    GrainAccessibilityElement* wrapper = nil;
    bool destroyed = false;
    const UIElement* element_at_destruction = nullptr;
};

class DestructionTrackingView : public View {
  public:
    ~DestructionTrackingView() override {
        if (observation == nullptr) {
            return;
        }
        observation->destroyed = true;
        observation->element_at_destruction =
            observation->wrapper != nil ? observation->wrapper.element : nullptr;
    }

    DestructionObservation* observation = nullptr;
};

class ReusableButton : public Button {
  public:
    using Button::Button;

    static auto operator new(std::size_t size) -> void* {
        if (pool_size_ > 0) {
            return pool_[--pool_size_];
        }
        if (allocation_size_ >= capacity_) {
            std::abort();
        }

        void* memory = ::operator new(size);
        allocations_[allocation_size_++] = memory;
        return memory;
    }

    static void operator delete(void* memory) noexcept {
        if (pool_size_ >= capacity_) {
            std::abort();
        }
        pool_[pool_size_++] = memory;
    }

    static void operator delete(void* memory, std::size_t size) noexcept {
        (void)size;
        operator delete(memory);
    }

    static void cleanup() {
        for (std::size_t index = 0; index < allocation_size_; ++index) {
            ::operator delete(allocations_[index]);
        }
        allocation_size_ = 0;
        pool_size_ = 0;
    }

  private:
    static constexpr std::size_t capacity_ = 8;
    inline static void* pool_[capacity_]{};
    inline static void* allocations_[capacity_]{};
    inline static std::size_t pool_size_ = 0;
    inline static std::size_t allocation_size_ = 0;
};

class IgnoredRootView : public View {
  public:
    auto accessibilityRole() const -> AccessibilityRole override {
        return AccessibilityRole::Ignored;
    }
};

@interface GrainAccessibilityElement (GrainAccessibilityLifetimeTestActions)
- (BOOL)performSelectAllAction;
@end

@interface NSView (GrainAccessibilityLifetimeTests)
- (NSArray*)accessibilityChildren;
- (BOOL)flushGrainLayout;
- (BOOL)isAccessibilityElement;
- (id)accessibilityHitTest:(NSPoint)point;
- (id)accessibilityFocusedUIElement;
@end

namespace {

NSWindow* findNativeWindow(NSString* title) {
    for (NSWindow* window in [NSApplication sharedApplication].windows) {
        if ([window.title isEqualToString:title]) {
            return window;
        }
    }
    return nil;
}

} // namespace

TEST_CASE("Native destruction invalidates queued work before address reuse",
          "[Accessibility][Native][Lifetime]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    alignas(Button) std::byte storage[sizeof(Button)];
    auto* first = new (storage) Button("First");
    first->layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    const auto first_id = first->accessibilityInstanceId();

    GrainAccessibilityElement* retained = [[GrainAccessibilityElement alloc] initWithElement:first
                                                                                        root:root
                                                                                      parent:nil];
    int notification_count = 0;
    int* notification_count_ptr = &notification_count;
    [retained setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
      (void)target;
      (void)name;
      ++(*notification_count_ptr);
    }];

    first->setTitle("Queued");
    first->~Button();

    CHECK(retained.element == nullptr);
    CHECK([retained accessibilityNotifiesWhenDestroyed]);
    CHECK_FALSE([retained isAccessibilityEnabled]);
    CHECK([retained accessibilityLabel] == nil);
    CHECK_FALSE([retained accessibilityPerformPress]);
    CHECK(NSEqualRects([retained accessibilityFrame], NSZeroRect));
    [retained flushNotifications];
    CHECK(notification_count == 0);

    auto* second = new (storage) Button("Second");
    second->layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    REQUIRE(second == first);
    CHECK(second->accessibilityInstanceId() != first_id);

    GrainAccessibilityElement* replacement =
        [[GrainAccessibilityElement alloc] initWithElement:second root:root parent:nil];
    CHECK(replacement.element == second);
    CHECK(retained.element == nullptr);
    CHECK([replacement accessibilityPerformPress]);

    [replacement release];
    [retained release];
    second->~Button();
    [root release];
}

TEST_CASE("Native background change cannot revive a destroyed wrapper",
          "[Accessibility][Native][Lifetime][Threading]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    auto button = std::make_unique<Button>("Background");
    button->layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    GrainAccessibilityElement* wrapper =
        [[GrainAccessibilityElement alloc] initWithElement:button.get() root:root parent:nil];

    int notification_count = 0;
    int* notification_count_ptr = &notification_count;
    [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
      (void)target;
      (void)name;
      ++(*notification_count_ptr);
    }];

    Button* raw_button = button.get();
    std::thread emitter([raw_button]() { raw_button->setEnabled(false); });
    emitter.join();

    // The main queue has not run yet. Destruction must invalidate both the
    // wrapper and the already queued change before its block can execute.
    button.reset();
    CHECK(wrapper.element == nullptr);
    drainMainQueue();

    CHECK(notification_count == 0);
    CHECK_FALSE([wrapper accessibilityPerformPress]);
    [wrapper release];
    [root release];
}

TEST_CASE("Native wrappers fail closed for off-main queries",
          "[Accessibility][Native][Threading]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    Button button("Button");
    button.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&button
                                                                                       root:root
                                                                                     parent:nil];
    suppressNotifications(wrapper);

    const UIElement* queried_element = nullptr;
    bool exposed = true;
    bool enabled = true;
    bool performed = true;
    std::thread reader([&]() {
        queried_element = wrapper.element;
        exposed = [wrapper isAccessibilityElement];
        enabled = [wrapper isAccessibilityEnabled];
        performed = [wrapper accessibilityPerformPress];
    });
    reader.join();

    CHECK(queried_element == nullptr);
    CHECK_FALSE(exposed);
    CHECK_FALSE(enabled);
    CHECK_FALSE(performed);
    CHECK(wrapper.element == &button);
    CHECK([wrapper isAccessibilityElement]);
    CHECK([wrapper isAccessibilityEnabled]);

    [wrapper release];
    [root release];
}

TEST_CASE("Owner pre-delete drains active emissions and rejects new work",
          "[Accessibility][Native][Lifetime][Threading]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    Button button("Button");
    button.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&button
                                                                                       root:root
                                                                                     parent:nil];
    suppressNotifications(wrapper);

    std::mutex mutex;
    std::condition_variable condition;
    bool started = false;
    bool release = false;
    bool finished = false;
    int call_count = 0;
    auto connection = button.accessibilityChanged.connect([&]() {
        std::unique_lock lock(mutex);
        ++call_count;
        started = true;
        condition.notify_all();
        condition.wait(lock, [&]() { return release; });
        finished = true;
        condition.notify_all();
    });

    std::thread emitter([&]() { button.accessibilityChanged.emit(); });
    {
        std::unique_lock lock(mutex);
        condition.wait(lock, [&]() { return started; });
    }

    std::thread releaser([&]() {
        while (!button.accessibilityChanged.isShutdown()) {
            std::this_thread::yield();
        }
        {
            std::lock_guard lock(mutex);
            release = true;
        }
        condition.notify_all();
    });

    button.prepareForDestruction();
    emitter.join();
    releaser.join();

    CHECK(finished);
    CHECK(call_count == 1);
    CHECK(button.accessibilityChanged.isShutdown());
    CHECK(wrapper.element == nullptr);

    button.accessibilityChanged.emit();
    CHECK(call_count == 1);

    [wrapper release];
    [root release];
}

TEST_CASE("Native invalidation precedes a throwing public destruction slot",
          "[Accessibility][Native][Lifetime][Errors]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    View parent;
    parent.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    auto& child = parent.addChild<DestructionTrackingView>();
    child.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});

    int user_slot_calls = 0;
    auto user_connection = child.accessibilityWillBeDestroyed.connect([&]() {
        ++user_slot_calls;
        throw std::runtime_error("user destruction slot");
    });

    // Connect the throwing slot first. Critical native invalidation must not
    // depend on sigslot's unspecified order within the default group.
    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&child
                                                                                       root:root
                                                                                     parent:nil];
    REQUIRE(wrapper != nil);
    suppressNotifications(wrapper);

    DestructionObservation observation;
    observation.wrapper = wrapper;
    child.observation = &observation;

    CHECK_THROWS_AS(parent.removeChild(&child), std::runtime_error);
    CHECK(user_slot_calls == 1);
    CHECK(observation.destroyed);
    CHECK(observation.element_at_destruction == nullptr);
    CHECK(wrapper.element == nullptr);
    CHECK(parent.elementCount_() == 0);

    [wrapper release];
    [root release];
}

TEST_CASE("Native removeAllChildren invalidates every child after a callback throws",
          "[Accessibility][Native][Lifetime][Errors]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    View parent;
    parent.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    auto& first = parent.addChild<DestructionTrackingView>();
    auto& second = parent.addChild<DestructionTrackingView>();
    first.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    second.layoutPositioning(Rectd{0.0, 40.0, 100.0, 30.0});

    int user_slot_calls = 0;
    auto user_connection = first.accessibilityWillBeDestroyed.connect([&]() {
        ++user_slot_calls;
        throw std::runtime_error("first destruction slot");
    });

    GrainAccessibilityElement* first_wrapper =
        [[GrainAccessibilityElement alloc] initWithElement:&first root:root parent:nil];
    GrainAccessibilityElement* second_wrapper =
        [[GrainAccessibilityElement alloc] initWithElement:&second root:root parent:nil];
    REQUIRE(first_wrapper != nil);
    REQUIRE(second_wrapper != nil);
    suppressNotifications(first_wrapper);
    suppressNotifications(second_wrapper);

    DestructionObservation first_observation;
    first_observation.wrapper = first_wrapper;
    first.observation = &first_observation;
    DestructionObservation second_observation;
    second_observation.wrapper = second_wrapper;
    second.observation = &second_observation;

    CHECK_THROWS_AS(parent.removeAllChildren(), std::runtime_error);
    CHECK(user_slot_calls == 1);
    CHECK(parent.elementCount_() == 0);
    CHECK(first_observation.destroyed);
    CHECK(second_observation.destroyed);
    CHECK(first_observation.element_at_destruction == nullptr);
    CHECK(second_observation.element_at_destruction == nullptr);
    CHECK(first_wrapper.element == nullptr);
    CHECK(second_wrapper.element == nullptr);

    [second_wrapper release];
    [first_wrapper release];
    [root release];
}

TEST_CASE("Native wrapper initialization validates every emitter connection",
          "[Accessibility][Native][Lifetime][Errors]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];

    SECTION("changed emitter shutdown rejects initialization") {
        Button button("Changed");
        button.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
        button.accessibilityChanged.shutdown();
        GrainAccessibilityElement* wrapper =
            [[GrainAccessibilityElement alloc] initWithElement:&button root:root parent:nil];
        CHECK(wrapper == nil);
        if (wrapper != nil) {
            [wrapper release];
        }
    }

    SECTION("hierarchy emitter shutdown rejects initialization") {
        Button button("Hierarchy");
        button.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
        button.accessibilityHierarchyChanged.shutdown();
        GrainAccessibilityElement* wrapper =
            [[GrainAccessibilityElement alloc] initWithElement:&button root:root parent:nil];
        CHECK(wrapper == nil);
        if (wrapper != nil) {
            [wrapper release];
        }
    }

    SECTION("public destruction shutdown before initialization remains safe") {
        Button button("Late public shutdown");
        button.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
        button.accessibilityWillBeDestroyed.shutdown();
        GrainAccessibilityElement* wrapper =
            [[GrainAccessibilityElement alloc] initWithElement:&button root:root parent:nil];
        REQUIRE(wrapper != nil);
        suppressNotifications(wrapper);
        button.prepareForDestruction();
        CHECK(wrapper.element == nullptr);
        [wrapper release];
    }

    SECTION("public destruction shutdown after initialization remains safe") {
        Button button("Existing public shutdown");
        button.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
        GrainAccessibilityElement* wrapper =
            [[GrainAccessibilityElement alloc] initWithElement:&button root:root parent:nil];
        REQUIRE(wrapper != nil);
        suppressNotifications(wrapper);
        button.accessibilityWillBeDestroyed.shutdown();
        CHECK(wrapper.element == &button);
        button.prepareForDestruction();
        CHECK(wrapper.element == nullptr);
        [wrapper release];
    }

    SECTION("pre-deleted element rejects late initialization") {
        auto button = std::make_unique<Button>("Prepared");
        button->layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
        button->prepareForDestruction();
        GrainAccessibilityElement* wrapper =
            [[GrainAccessibilityElement alloc] initWithElement:button.get() root:root parent:nil];
        button.reset();
        CHECK(wrapper == nil);
        if (wrapper != nil) {
            CHECK(wrapper.element == nullptr);
            [wrapper release];
        }
    }

    [root release];
}

TEST_CASE("Native root detaches when a public destruction callback throws",
          "[Accessibility][Native][Lifetime][Root][Errors]") {
    const std::string tag = "native-accessibility-root-throwing-destruction-test";
    const std::string title = "Grain Native Accessibility Throwing Destruction Test";
    auto& app = App::instance();
    REQUIRE(app.getWindow(tag) == nullptr);
    Window* window = app.addWindow(tag, title, Recti{0, 0, 320, 240});
    REQUIRE(window != nullptr);

    NSString* native_title = [NSString stringWithUTF8String:title.c_str()];
    NSWindow* native_window = findNativeWindow(native_title);
    REQUIRE(native_window != nil);
    NSView* native_root = [native_window.contentView retain];
    REQUIRE(native_root != nil);

    View* root = &window->rootView();
    window->updateLayout();
    auto user_connection = root->accessibilityWillBeDestroyed.connect(
        []() { throw std::runtime_error("root destruction slot"); });

    CHECK_THROWS_AS(window->setRootView(nullptr), std::runtime_error);
    CHECK_FALSE([native_root flushGrainLayout]);
    CHECK([native_root accessibilityChildren] == nil);
    CHECK_FALSE([native_root isAccessibilityElement]);

    // The owner still holds the root after the exceptional first call. A
    // repeated pre-delete is idempotent and can finish the replacement.
    CHECK_NOTHROW(window->setRootView(nullptr));
    CHECK_FALSE([native_root flushGrainLayout]);

    [native_root release];
}

TEST_CASE("Native destructor entry contains throwing public callbacks",
          "[Accessibility][Native][Lifetime][Errors][Destructor]") {
    const char* raw_mode = std::getenv(destruction_mode_environment);
    if (raw_mode == nullptr) {
        const std::string executable = testExecutablePath();
        REQUIRE_FALSE(executable.empty());
        for (const char* mode : {"button", "view", "window"}) {
            INFO("destructor mode: " << mode);
            INFO("subprocess log: " << destructionLogPath(mode));
            CHECK(runDestructionSubprocess(mode, executable) == 0);
        }
        return;
    }

    const std::string mode = raw_mode;
    if (mode == "button") {
        auto button = std::make_unique<Button>("Boom");
        auto connection = button->accessibilityWillBeDestroyed.connect(
            []() { throw std::runtime_error("button destructor callback"); });
        (void)connection;
        button.reset();
        SUCCEED("Button reset completed");
        return;
    }

    if (mode == "view") {
        auto view = std::make_unique<View>();
        auto connection = view->accessibilityWillBeDestroyed.connect(
            []() { throw std::runtime_error("view destructor callback"); });
        (void)connection;
        view.reset();
        SUCCEED("View reset completed");
        return;
    }

    if (mode == "window") {
        auto& app = App::instance();
        Window* window =
            app.addWindow("native-destructor-callback-window",
                          "Grain Native Destructor Callback Test", Recti{0, 0, 320, 240});
        REQUIRE(window != nullptr);
        auto connection = window->rootView().accessibilityWillBeDestroyed.connect(
            []() { throw std::runtime_error("window destructor callback"); });
        (void)connection;

        // App's static owner destroys the live Window after Catch2 returns.
        // The parent checks that process teardown, not only this test case.
        SUCCEED("Window destruction armed");
        return;
    }

    FAIL("Unknown destructor subprocess mode: " << mode);
}

TEST_CASE("Owner pre-delete invalidates derived Views before destructor and older queued work",
          "[Accessibility][Native][Lifetime][Hierarchy]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    View view;
    view.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    auto& child = view.addChild<DestructionTrackingView>();
    view.updateLayoutIfNeeded();
    child.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});

    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&view
                                                                                       root:root
                                                                                     parent:nil];
    suppressNotifications(wrapper);
    NSArray* children = [wrapper accessibilityChildren];
    REQUIRE(children.count == 1);
    GrainAccessibilityElement* child_wrapper = [[children objectAtIndex:0] retain];

    int notification_count = 0;
    int* notification_count_ptr = &notification_count;
    [child_wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
      (void)target;
      (void)name;
      ++(*notification_count_ptr);
    }];

    DestructionObservation observation;
    observation.wrapper = child_wrapper;
    child.observation = &observation;

    DestructionTrackingView* raw_child = &child;
    std::thread emitter([raw_child]() { raw_child->accessibilityChanged.emit(); });
    emitter.join();
    CHECK(child_wrapper.element == raw_child);

    CHECK(view.removeChild(raw_child));
    CHECK(observation.destroyed);
    CHECK(observation.element_at_destruction == nullptr);
    CHECK(child_wrapper.element == nullptr);

    drainMainQueue();
    CHECK(notification_count == 0);
    CHECK(child_wrapper.element == nullptr);

    [child_wrapper release];
    [wrapper release];
    [root release];
}

TEST_CASE("Parent cache and lookup distinguish deterministic address reuse",
          "[Accessibility][Native][Lifetime][Hierarchy]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    ReusableButton::cleanup();

    {
        View view;
        view.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
        auto& first = view.addChild<ReusableButton>("First");
        first.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
        const auto first_id = first.accessibilityInstanceId();
        const UIElement* first_address = &first;

        GrainAccessibilityElement* wrapper =
            [[GrainAccessibilityElement alloc] initWithElement:&view root:root parent:nil];
        suppressNotifications(wrapper);
        NSArray* children = [wrapper accessibilityChildren];
        REQUIRE(children.count == 1);
        GrainAccessibilityElement* old_wrapper = [[children objectAtIndex:0] retain];
        suppressNotifications(old_wrapper);
        CHECK([wrapper findElement:&first] == old_wrapper);

        CHECK(view.removeChild(&first));
        CHECK(old_wrapper.element == nullptr);

        auto& second = view.addChild<ReusableButton>("Second");
        second.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
        CHECK(&second == first_address);
        CHECK(second.accessibilityInstanceId() != first_id);

        children = [wrapper accessibilityChildren];
        REQUIRE(children.count == 1);
        GrainAccessibilityElement* new_wrapper = [children objectAtIndex:0];
        CHECK(new_wrapper != old_wrapper);
        CHECK(new_wrapper.element == &second);
        CHECK([wrapper findElement:&second] == new_wrapper);
        CHECK([wrapper findElement:&second] != old_wrapper);
        CHECK(old_wrapper.element == nullptr);

        [old_wrapper release];
        [wrapper release];
    }

    ReusableButton::cleanup();
    [root release];
}

TEST_CASE("Native handler mode transition invalidates an already scheduled flush",
          "[Accessibility][Native][Notifications][Reentrancy]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    Button button("Button");
    button.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&button
                                                                                       root:root
                                                                                     parent:nil];

    button.setEnabled(false);

    int notification_count = 0;
    int* notification_count_ptr = &notification_count;
    [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
      (void)target;
      (void)name;
      ++(*notification_count_ptr);
    }];

    drainMainQueue();
    CHECK(notification_count == 0);
    [wrapper flushNotifications];
    CHECK(notification_count == 1);

    [wrapper release];
    [root release];
}

TEST_CASE("Native notification handler can clear itself without a retain cycle",
          "[Accessibility][Native][Notifications]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    Button button("Button");
    int dealloc_count = 0;
    auto* wrapper = [[DeallocTrackedAccessibilityElement alloc] initWithElement:&button
                                                                           root:root
                                                                         parent:nil];
    wrapper->dealloc_count_ = &dealloc_count;

    @autoreleasepool {
        [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
          (void)target;
          (void)name;
          [wrapper setNotificationHandler:nil];
        }];

        button.setEnabled(false);
        [wrapper flushNotifications];
        CHECK(button.enabled() == false);

        // Suppress the independent native destroyed notification so this test
        // measures only handler ownership and the flush autorelease.
        suppressNotifications(wrapper);

        // Invalidation breaks the wrapper -> handler -> wrapper cycle. Setter,
        // flush, and invalidation autoreleases drain with this pool.
        [wrapper invalidate];
        [wrapper release];
    }
    CHECK(dealloc_count == 1);
    [root release];
}

TEST_CASE("Native notification callback retains wrapper through self release",
          "[Accessibility][Native][Notifications][Reentrancy]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    Button button("Button");
    int callbacks = 0;
    int dealloc_count = 0;

    @autoreleasepool {
        auto* wrapper = [[DeallocTrackedAccessibilityElement alloc] initWithElement:&button
                                                                               root:root
                                                                             parent:nil];
        wrapper->dealloc_count_ = &dealloc_count;
        void* context = static_cast<void*>(wrapper);
        int* callbacks_ptr = &callbacks;
        [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
          (void)target;
          (void)name;
          ++(*callbacks_ptr);
          auto* current = static_cast<DeallocTrackedAccessibilityElement*>(context);
          [current invalidate];
          [current release];
        }];

        button.setEnabled(false);
        [wrapper flushNotifications];
        CHECK(callbacks == 1);
        CHECK(dealloc_count == 0);
    }

    CHECK(callbacks == 1);
    CHECK(dealloc_count == 1);
    [root release];
}

TEST_CASE("Native hierarchy rebuild reuses survivors and invalidates removed children immediately",
          "[Accessibility][Native][Hierarchy]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    View view;
    view.setLayoutBounds(Rectd{0.0, 0.0, 300.0, 200.0});
    auto& field = view.addChild<TextField>();
    auto& button = view.addChild<Button>("Remove");
    field.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    button.layoutPositioning(Rectd{0.0, 40.0, 100.0, 30.0});
    const auto removed_id = button.accessibilityInstanceId();

    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&view
                                                                                       root:root
                                                                                     parent:nil];
    int notification_count = 0;
    int* notification_count_ptr = &notification_count;
    [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
      (void)target;
      (void)name;
      ++(*notification_count_ptr);
    }];

    NSArray* initial = [wrapper accessibilityChildren];
    REQUIRE(initial.count == 2);
    GrainAccessibilityElement* surviving = [[initial objectAtIndex:0] retain];
    GrainAccessibilityElement* removed = [[initial objectAtIndex:1] retain];
    suppressNotifications(surviving);
    suppressNotifications(removed);
    REQUIRE([surviving accessibilityCustomActions].count == 1);

    NSMutableArray* mutable_snapshot = [initial mutableCopy];
    [mutable_snapshot removeAllObjects];
    CHECK(initial.count == 2);
    CHECK([wrapper accessibilityChildren].count == 2);
    [mutable_snapshot release];

    CHECK(view.removeChild(&button));
    CHECK(removed.element == nullptr);
    CHECK(surviving.element == &field);
    CHECK_FALSE([removed accessibilityPerformPress]);

    view.updateLayoutIfNeeded();
    [wrapper flushNotifications];
    NSArray* children = [wrapper accessibilityChildren];
    REQUIRE(children.count == 1);
    CHECK([children objectAtIndex:0] == surviving);
    CHECK([surviving accessibilityCustomActions].count == 1);
    CHECK(notification_count == 1);

    auto& added = view.addChild<Button>("Added");
    view.updateLayoutIfNeeded();
    [wrapper flushNotifications];
    children = [wrapper accessibilityChildren];
    REQUIRE(children.count == 2);
    CHECK([children objectAtIndex:0] == surviving);
    GrainAccessibilityElement* added_wrapper = [children objectAtIndex:1];
    CHECK(added_wrapper != removed);
    CHECK(added_wrapper.element == &added);
    CHECK(added.accessibilityInstanceId() != removed_id);
    CHECK(removed.element == nullptr);

    [surviving release];
    [removed release];
    [wrapper release];
    [root release];
}

TEST_CASE("Native failed hierarchy rebuild clears stale wrappers and can recover",
          "[Accessibility][Native][Hierarchy][Errors]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    View view;
    view.setLayoutBounds(Rectd{0.0, 0.0, 300.0, 200.0});
    auto& button = view.addChild<Button>("Valid");
    button.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&view
                                                                                       root:root
                                                                                     parent:nil];
    suppressNotifications(wrapper);

    NSArray* children = [wrapper accessibilityChildren];
    REQUIRE(children.count == 1);
    GrainAccessibilityElement* old_wrapper = [[children objectAtIndex:0] retain];

    auto& throwing = view.addChild<ThrowingRoleButton>("Invalid");
    children = [wrapper accessibilityChildren];
    CHECK(children.count == 0);
    CHECK(old_wrapper.element == nullptr);

    CHECK(view.removeChild(&throwing));
    children = [wrapper accessibilityChildren];
    REQUIRE(children.count == 1);
    CHECK([children objectAtIndex:0] != old_wrapper);
    CHECK([[children objectAtIndex:0] element] == &button);

    [old_wrapper release];
    [wrapper release];
    [root release];
}

TEST_CASE("Native retained wrappers respect hidden and clipped ancestry",
          "[Accessibility][Native][Geometry][Clipping]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    View view;
    auto& button = view.addChild<Button>("Clipped");
    view.setLayoutBounds(Rectd{0.0, 0.0, 100.0, 100.0});
    view.updateLayoutIfNeeded();
    button.layoutPositioning(Rectd{80.0, 80.0, 50.0, 50.0});

    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&view
                                                                                       root:root
                                                                                     parent:nil];
    suppressNotifications(wrapper);
    NSArray* children = [wrapper accessibilityChildren];
    REQUIRE(children.count == 1);
    GrainAccessibilityElement* child = [children objectAtIndex:0];
    suppressNotifications(child);

    const NSRect clipped = [child accessibilityFrame];
    CHECK(clipped.size.width == 20.0);
    CHECK(clipped.size.height == 20.0);

    int click_count = 0;
    auto connection = button.clicked.connect([&click_count]() { ++click_count; });
    button.layoutPositioning(Rectd{150.0, 150.0, 20.0, 20.0});
    CHECK(NSEqualRects([child accessibilityFrame], NSZeroRect));
    CHECK_FALSE([child isAccessibilityElement]);
    CHECK_FALSE([child accessibilityPerformPress]);
    CHECK(click_count == 0);
    CHECK([wrapper accessibilityHitTest:NSMakePoint(260.0, 360.0)] == nil);
    CHECK([child accessibilityLabel] == nil);
    CHECK([child accessibilityValue] == nil);
    CHECK([child accessibilityParent] == nil);
    CHECK([child findElement:&button] == nil);
    CHECK([wrapper findElement:&button] == nil);
    CHECK([wrapper accessibilityChildren].count == 0);

    button.layoutPositioning(Rectd{10.0, 10.0, 20.0, 20.0});
    NSArray* restored_children = [wrapper accessibilityChildren];
    REQUIRE(restored_children.count == 1);
    CHECK([restored_children objectAtIndex:0] == child);
    CHECK([child accessibilityLabel] != nil);
    CHECK([wrapper findElement:&button] == child);

    button.setVisible(false);
    CHECK_FALSE([child isAccessibilityElement]);
    CHECK([child accessibilityLabel] == nil);
    CHECK([child accessibilityParent] == nil);
    CHECK_FALSE([child accessibilityPerformPress]);
    CHECK([wrapper accessibilityChildren].count == 0);

    [wrapper release];
    [root release];
}

TEST_CASE("Native notification handler can remove children during delivery",
          "[Accessibility][Native][Notifications][Reentrancy]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    View view;
    view.setLayoutBounds(Rectd{0.0, 0.0, 300.0, 200.0});
    view.addChild<Button>("Remove").layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&view
                                                                                       root:root
                                                                                     parent:nil];

    NSArray* children = [wrapper accessibilityChildren];
    REQUIRE(children.count == 1);
    suppressNotifications([children objectAtIndex:0]);

    int notification_count = 0;
    int* notification_count_ptr = &notification_count;
    void* view_context = static_cast<void*>(&view);
    [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
      (void)target;
      (void)name;
      ++(*notification_count_ptr);
      if (*notification_count_ptr == 1) {
          auto* current = static_cast<View*>(view_context);
          current->removeAllChildren();
      }
    }];

    view.updateLayoutIfNeeded();
    CHECK(notification_count == 0);
    [wrapper flushNotifications];
    CHECK(notification_count == 1);
    CHECK(view.elementCount_() == 0);
    CHECK(wrapper.element == &view);
    CHECK([wrapper accessibilityChildren].count == 0);

    view.updateLayoutIfNeeded();
    [wrapper flushNotifications];
    CHECK(notification_count == 2);
    CHECK(wrapper.element == &view);

    [wrapper release];
    [root release];
}

TEST_CASE("Native visibility change notifies and rebuilds without a prior child query",
          "[Accessibility][Native][Hierarchy][Visibility]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    View view;
    view.setLayoutBounds(Rectd{0.0, 0.0, 300.0, 200.0});
    auto& button = view.addChild<Button>("Visible");
    button.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&view
                                                                                       root:root
                                                                                     parent:nil];
    NSArray* children = [wrapper accessibilityChildren];
    REQUIRE(children.count == 1);
    GrainAccessibilityElement* child = [[children objectAtIndex:0] retain];
    suppressNotifications(child);

    int notification_count = 0;
    int* notification_count_ptr = &notification_count;
    [wrapper setNotificationHandler:^(id target, NSAccessibilityNotificationName name) {
      (void)target;
      (void)name;
      ++(*notification_count_ptr);
    }];

    view.updateLayoutIfNeeded();
    [wrapper flushNotifications];
    CHECK(notification_count == 1);
    notification_count = 0;

    button.setVisible(false);
    CHECK(notification_count == 0);
    CHECK(child.element == &button);
    [wrapper flushNotifications];

    CHECK(notification_count == 1);
    CHECK(child.element == nullptr);
    CHECK([wrapper accessibilityChildren].count == 0);

    [child release];
    [wrapper release];
    [root release];
}

TEST_CASE("Native zero and failed geometry fail closed",
          "[Accessibility][Native][Geometry][Errors]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    Button button("Button");
    button.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&button
                                                                                       root:root
                                                                                     parent:nil];
    suppressNotifications(wrapper);

    int click_count = 0;
    auto connection = button.clicked.connect([&click_count]() { ++click_count; });
    REQUIRE([wrapper isAccessibilityElement]);
    CHECK([wrapper accessibilityPerformPress]);
    CHECK(click_count == 1);

    button.layoutPositioning(Rectd{0.0, 0.0, 0.0, 0.0});
    CHECK(NSEqualRects([wrapper accessibilityFrame], NSZeroRect));
    CHECK_FALSE([wrapper isAccessibilityElement]);
    CHECK_FALSE([wrapper accessibilityPerformPress]);
    CHECK(click_count == 1);

    ThrowingBoundsButton broken("Broken");
    GrainAccessibilityElement* broken_wrapper =
        [[GrainAccessibilityElement alloc] initWithElement:&broken root:root parent:nil];
    suppressNotifications(broken_wrapper);
    CHECK(NSEqualRects([broken_wrapper accessibilityFrame], NSZeroRect));
    CHECK_FALSE([broken_wrapper isAccessibilityElement]);
    CHECK_FALSE([broken_wrapper accessibilityPerformPress]);

    [broken_wrapper release];
    [wrapper release];
    [root release];
}

TEST_CASE("Native metadata and action exceptions fail closed", "[Accessibility][Native][Errors]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];

    ThrowingInfoButton broken_info("Info");
    broken_info.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    GrainAccessibilityElement* info_wrapper =
        [[GrainAccessibilityElement alloc] initWithElement:&broken_info root:root parent:nil];
    suppressNotifications(info_wrapper);
    CHECK_FALSE([info_wrapper isAccessibilityEnabled]);
    CHECK([info_wrapper accessibilityLabel] == nil);
    CHECK([info_wrapper accessibilityValue] == nil);
    CHECK([info_wrapper accessibilityCustomActions] == nil);
    CHECK_FALSE([info_wrapper isAccessibilityElement]);
    CHECK([info_wrapper accessibilityRole] == nil);
    CHECK(NSEqualRects([info_wrapper accessibilityFrame], NSZeroRect));
    CHECK(NSEqualPoints([info_wrapper accessibilityActivationPoint], NSZeroPoint));
    CHECK([info_wrapper findElement:&broken_info] == nil);
    int click_count = 0;
    auto connection = broken_info.clicked.connect([&click_count]() { ++click_count; });
    CHECK_FALSE([info_wrapper accessibilityPerformPress]);
    CHECK(click_count == 0);

    ThrowingActionButton broken_action("Action");
    broken_action.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    GrainAccessibilityElement* action_wrapper =
        [[GrainAccessibilityElement alloc] initWithElement:&broken_action root:root parent:nil];
    suppressNotifications(action_wrapper);
    CHECK_FALSE([action_wrapper accessibilityPerformPress]);

    [action_wrapper release];
    [info_wrapper release];
    [root release];
}

TEST_CASE("Native retained children fail closed for ancestor metadata",
          "[Accessibility][Native][Geometry][Errors]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    FailInfoView parent;
    parent.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    auto& button = parent.addChild<Button>("Child");
    parent.updateLayoutIfNeeded();
    button.layoutPositioning(Rectd{10.0, 10.0, 100.0, 30.0});

    GrainAccessibilityElement* parent_wrapper =
        [[GrainAccessibilityElement alloc] initWithElement:&parent root:root parent:nil];
    REQUIRE(parent_wrapper != nil);
    suppressNotifications(parent_wrapper);
    NSArray* initial_children = [parent_wrapper accessibilityChildren];
    REQUIRE(initial_children.count == 1);
    GrainAccessibilityElement* child_wrapper = [[initial_children objectAtIndex:0] retain];
    suppressNotifications(child_wrapper);

    int click_count = 0;
    auto click_connection = button.clicked.connect([&click_count]() { ++click_count; });

    SECTION("throwing ancestor metadata") {
        parent.fail_info = true;
    }

    SECTION("hidden ancestor metadata") {
        parent.hide_info = true;
    }

    CHECK_FALSE([parent_wrapper hasVisibleAccessibilityFrame]);
    CHECK([parent_wrapper accessibilityChildren] == nil);
    CHECK([parent_wrapper findElement:&button] == nil);
    CHECK_FALSE([child_wrapper hasVisibleAccessibilityFrame]);
    CHECK_FALSE([child_wrapper isAccessibilityElement]);
    CHECK([child_wrapper accessibilityLabel] == nil);
    CHECK([child_wrapper accessibilityRole] == nil);
    CHECK([child_wrapper accessibilityParent] == nil);
    CHECK(NSEqualRects([child_wrapper accessibilityFrame], NSZeroRect));
    CHECK(NSEqualPoints([child_wrapper accessibilityActivationPoint], NSZeroPoint));
    CHECK([child_wrapper findElement:&button] == nil);
    CHECK_FALSE([child_wrapper accessibilityPerformPress]);
    CHECK(click_count == 0);

    [child_wrapper release];
    [parent_wrapper release];
    [root release];
}

TEST_CASE("Native metadata failure prunes a promoted Ignored ancestor subtree",
          "[Accessibility][Native][Hierarchy][Errors]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    View parent;
    parent.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    auto& ignored = parent.addChild<IgnoredFailInfoView>();
    auto& button = ignored.addChild<Button>("Promoted");
    parent.updateLayoutIfNeeded();
    ignored.layoutPositioning(Rectd{0.0, 0.0, 200.0, 100.0});
    button.layoutPositioning(Rectd{10.0, 10.0, 100.0, 30.0});

    GrainAccessibilityElement* parent_wrapper =
        [[GrainAccessibilityElement alloc] initWithElement:&parent root:root parent:nil];
    REQUIRE(parent_wrapper != nil);
    suppressNotifications(parent_wrapper);
    NSArray* initial_children = [parent_wrapper accessibilityChildren];
    REQUIRE(initial_children.count == 1);
    GrainAccessibilityElement* child_wrapper = [[initial_children objectAtIndex:0] retain];
    suppressNotifications(child_wrapper);
    CHECK([child_wrapper isAccessibilityElement]);
    CHECK([child_wrapper accessibilityLabel] != nil);

    int click_count = 0;
    auto click_connection = button.clicked.connect([&click_count]() { ++click_count; });
    ignored.fail_info = true;

    CHECK([parent_wrapper accessibilityChildren].count == 0);
    CHECK([parent_wrapper findElement:&button] == nil);
    CHECK_FALSE([child_wrapper hasVisibleAccessibilityFrame]);
    CHECK_FALSE([child_wrapper isAccessibilityElement]);
    CHECK([child_wrapper accessibilityLabel] == nil);
    CHECK([child_wrapper accessibilityParent] == nil);
    CHECK(NSEqualRects([child_wrapper accessibilityFrame], NSZeroRect));
    CHECK(NSEqualPoints([child_wrapper accessibilityActivationPoint], NSZeroPoint));
    CHECK_FALSE([child_wrapper accessibilityPerformPress]);
    CHECK(click_count == 0);

    [child_wrapper release];
    [parent_wrapper release];
    [root release];
}

TEST_CASE("Native throwing roles never promote or retain an exposed subtree",
          "[Accessibility][Native][Hierarchy][Errors]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    FailRoleView parent;
    parent.ignored = true;
    parent.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    auto& button = parent.addChild<Button>("Child");
    parent.updateLayoutIfNeeded();
    button.layoutPositioning(Rectd{10.0, 10.0, 100.0, 30.0});

    GrainAccessibilityElement* parent_wrapper =
        [[GrainAccessibilityElement alloc] initWithElement:&parent root:root parent:nil];
    REQUIRE(parent_wrapper != nil);
    suppressNotifications(parent_wrapper);

    int click_count = 0;
    auto click_connection = button.clicked.connect([&click_count]() { ++click_count; });
    GrainAccessibilityElement* child_wrapper = nil;

    SECTION("role fails before promotion") {
        parent.fail_role = true;
    }

    SECTION("role fails after promotion") {
        NSArray* initial_children = [parent_wrapper accessibilityRootChildren];
        REQUIRE(initial_children.count == 1);
        child_wrapper = [[initial_children objectAtIndex:0] retain];
        suppressNotifications(child_wrapper);
        CHECK([child_wrapper isAccessibilityElement]);
        CHECK([child_wrapper accessibilityLabel] != nil);
        parent.fail_role = true;
    }

    CHECK_FALSE([parent_wrapper hasVisibleAccessibilityFrame]);
    CHECK_FALSE([parent_wrapper isAccessibilityElement]);
    CHECK([parent_wrapper accessibilityRole] == nil);
    CHECK([parent_wrapper accessibilityRootChildren] == nil);
    CHECK([parent_wrapper accessibilityChildren] == nil);
    CHECK(NSEqualRects([parent_wrapper accessibilityFrame], NSZeroRect));
    CHECK(NSEqualPoints([parent_wrapper accessibilityActivationPoint], NSZeroPoint));
    CHECK([parent_wrapper findElement:&button] == nil);

    if (child_wrapper != nil) {
        CHECK_FALSE([child_wrapper hasVisibleAccessibilityFrame]);
        CHECK_FALSE([child_wrapper isAccessibilityElement]);
        CHECK([child_wrapper accessibilityLabel] == nil);
        CHECK([child_wrapper accessibilityParent] == nil);
        CHECK(NSEqualRects([child_wrapper accessibilityFrame], NSZeroRect));
        CHECK(NSEqualPoints([child_wrapper accessibilityActivationPoint], NSZeroPoint));
        CHECK_FALSE([child_wrapper accessibilityPerformPress]);
        [child_wrapper release];
    }
    CHECK(click_count == 0);

    [parent_wrapper release];
    [root release];
}

TEST_CASE("Native custom actions fail closed for zero geometry and invalidated targets",
          "[Accessibility][Native][Actions][Lifetime]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    View view;
    view.setLayoutBounds(Rectd{0.0, 0.0, 200.0, 100.0});
    auto& field = view.addChild<TextField>();
    field.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});

    GrainAccessibilityElement* wrapper = [[GrainAccessibilityElement alloc] initWithElement:&view
                                                                                       root:root
                                                                                     parent:nil];
    suppressNotifications(wrapper);
    NSArray* children = [wrapper accessibilityChildren];
    REQUIRE(children.count == 1);
    GrainAccessibilityElement* child = [[children objectAtIndex:0] retain];
    suppressNotifications(child);

    NSArray<NSAccessibilityCustomAction*>* actions = [child accessibilityCustomActions];
    REQUIRE(actions.count == 1);
    NSAccessibilityCustomAction* retained_action = [actions[0] retain];
    CHECK(retained_action.target == child);

    field.layoutPositioning(Rectd{0.0, 0.0, 0.0, 0.0});
    CHECK_FALSE([child isAccessibilityElement]);
    CHECK([child accessibilityCustomActions] == nil);
    CHECK_FALSE([child performSelectAllAction]);

    field.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    CHECK([child accessibilityCustomActions].count == 1);
    CHECK(view.removeChild(&field));
    CHECK(child.element == nullptr);
    CHECK(retained_action.target == child);
    CHECK([child accessibilityCustomActions] == nil);
    CHECK_FALSE([child performSelectAllAction]);

    [retained_action release];
    [child release];
    [wrapper release];
    [root release];
}

TEST_CASE("Native custom action weak target zeros after wrapper deallocation",
          "[Accessibility][Native][Actions][Lifetime]") {
    LifetimeFakeAccessibilityRoot* root = [[LifetimeFakeAccessibilityRoot alloc] init];
    TextField field;
    field.layoutPositioning(Rectd{0.0, 0.0, 100.0, 30.0});
    int dealloc_count = 0;
    NSAccessibilityCustomAction* action = nil;

    @autoreleasepool {
        auto* target = [[DeallocTrackedAccessibilityElement alloc] initWithElement:&field
                                                                              root:root
                                                                            parent:nil];
        target->dealloc_count_ = &dealloc_count;
        suppressNotifications(target);
        NSArray<NSAccessibilityCustomAction*>* actions = [target accessibilityCustomActions];
        REQUIRE(actions.count == 1);
        action = [actions[0] retain];
        CHECK(action.target == target);

        [target invalidate];
        [target release];
    }

    CHECK(dealloc_count == 1);
    CHECK(action.target == nil);
    auto* target_after = static_cast<GrainAccessibilityElement*>(action.target);
    CHECK_FALSE([target_after performSelectAllAction]);

    [action release];
    [root release];
}

TEST_CASE("Real native root flushes layout clips viewport content and detaches on replacement",
          "[Accessibility][Native][Root][Geometry]") {
    const std::string tag = "native-accessibility-root-lifetime-test";
    const std::string title = "Grain Native Accessibility Root Lifetime Test";
    auto& app = App::instance();
    REQUIRE(app.getWindow(tag) == nullptr);
    Window* window = app.addWindow(tag, title, Recti{0, 0, 320, 240});
    REQUIRE(window != nullptr);

    NSString* native_title = [NSString stringWithUTF8String:title.c_str()];
    NSWindow* native_window = findNativeWindow(native_title);
    REQUIRE(native_window != nil);

    View* root = &window->rootView();
    window->updateLayout();
    auto& first = root->addChild<Button>("First");
    static_cast<void>(first);
    window->updateLayout();

    NSView* old_native = [native_window.contentView retain];
    REQUIRE(old_native != nil);
    id<GrainAccessibilityRoot> old_root = static_cast<id<GrainAccessibilityRoot>>(old_native);

    auto& second = root->addChild<Button>("Second");
    CHECK_FALSE(second.bounds().isValid());
    const NSRect second_frame = [old_root grainAccessibilityFrameForElement:&second];
    CHECK(second.bounds().isValid());
    CHECK_FALSE(NSIsEmptyRect(second_frame));

    auto& third = root->addChild<Button>("Third");
    CHECK_FALSE(third.bounds().isValid());
    CHECK([old_native accessibilityFocusedUIElement] == nil);
    CHECK(third.bounds().isValid());

    root->setVisible(false);
    CHECK_FALSE([old_native isAccessibilityElement]);
    CHECK([old_native accessibilityChildren] == nil);
    root->setVisible(true);
    CHECK([old_native isAccessibilityElement]);
    CHECK([old_native accessibilityChildren].count == 1);

    auto replacement = std::make_unique<Viewport>();
    Viewport* viewport = replacement.get();
    viewport->setContentSize(Sized{500.0, 500.0});
    auto& visible = viewport->contentView().addChild<Button>("Visible");
    auto& clipped = viewport->contentView().addChild<Button>("Clipped");
    window->setRootView(std::move(replacement));
    window->updateLayout();

    CHECK(native_window.contentView != old_native);
    CHECK([old_native accessibilityChildren] == nil);
    CHECK_FALSE([old_native isAccessibilityElement]);
    CHECK([old_native accessibilityHitTest:NSMakePoint(0.0, 0.0)] == nil);
    [old_native release];

    visible.layoutPositioning(Rectd{10.0, 10.0, 20.0, 20.0});
    clipped.layoutPositioning(Rectd{1000.0, 1000.0, 20.0, 20.0});
    NSView* new_native = [native_window.contentView retain];
    id<GrainAccessibilityRoot> new_root = static_cast<id<GrainAccessibilityRoot>>(new_native);
    CHECK_FALSE(NSIsEmptyRect([new_root grainAccessibilityFrameForElement:&visible]));
    const NSRect clipped_frame = [new_root grainAccessibilityFrameForElement:&clipped];
    CHECK(NSEqualRects(clipped_frame, NSZeroRect));

    window->setRootView(nullptr);
    CHECK([new_native accessibilityChildren] == nil);
    CHECK_FALSE([new_native isAccessibilityElement]);
    [new_native release];

    auto ignored = std::make_unique<IgnoredRootView>();
    IgnoredRootView* ignored_root = ignored.get();
    ignored_root->addChild<Button>("Promoted");
    window->setRootView(std::move(ignored));
    window->updateLayout();

    NSView* ignored_native = native_window.contentView;
    CHECK_FALSE([ignored_native isAccessibilityElement]);
    NSArray* promoted = [ignored_native accessibilityChildren];
    REQUIRE(promoted.count == 1);
    CHECK([promoted[0] accessibilityLabel] != nil);

    ignored_root->setVisible(false);
    CHECK([ignored_native accessibilityChildren] == nil);
    ignored_root->setVisible(true);
    CHECK([ignored_native accessibilityChildren].count == 1);
    window->setRootView(nullptr);
}
