#import "GrainAccessibilityElement.hpp"

#import <dispatch/dispatch.h>

#include <grain/Events/Emitter.hpp>
#include <grain/UI/Accessibility.hpp>
#include <grain/UI/UIElement.hpp>
#include <grain/UI/View.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace Grain {

class AccessibilityAdapter {
  public:
    template <typename F> static auto connectDestruction(UIElement& element, F&& slot) {
        return element.accessibility_adapter_will_be_destroyed_.connect(std::forward<F>(slot));
    }
};

} // namespace Grain

namespace {

auto stringFromStd(const std::string& value) -> NSString* {
    if (value.empty()) {
        return @"";
    }

    return [[[NSString alloc] initWithBytes:value.data()
                                     length:value.size()
                                   encoding:NSUTF8StringEncoding] autorelease];
}

auto nonEmptyStringFromStd(const std::string& value) -> NSString* {
    return value.empty() ? nil : stringFromStd(value);
}

auto isElementExposed(const Grain::UIElement* element) noexcept -> bool {
    if (element == nullptr || !NSThread.isMainThread) {
        return false;
    }

    try {
        for (const auto* current = element; current != nullptr; current = current->parent()) {
            if (current->accessibilityHidden() || !current->visible()) {
                return false;
            }
        }
    } catch (...) {
        return false;
    }
    return true;
}

auto isElementFullyExposed(const Grain::UIElement* element) noexcept -> bool {
    if (!isElementExposed(element)) {
        return false;
    }

    // Wrapper parents are not sufficient here: promoting an Ignored container
    // skips that container in the native parent chain. Validate the complete C++
    // ancestry so failed or hidden metadata and throwing roles fail closed.
    try {
        for (const auto* current = element; current != nullptr; current = current->parent()) {
            const auto info = current->accessibilityInfo();
            if (info.hidden) {
                return false;
            }
            (void)current->accessibilityRole();
        }
    } catch (...) {
        return false;
    }
    return true;
}

auto failedInfoForElement() noexcept -> Grain::AccessibilityInfo {
    Grain::AccessibilityInfo info;
    info.role = Grain::AccessibilityRole::Ignored;
    info.hidden = true;
    info.enabled = false;
    info.editable = false;
    info.selected = false;
    return info;
}

auto infoForElement(Grain::UIElement* element) noexcept -> Grain::AccessibilityInfo {
    if (element == nullptr || !NSThread.isMainThread) {
        return failedInfoForElement();
    }

    try {
        auto info = element->accessibilityInfo();
        if (!isElementExposed(element)) {
            info.hidden = true;
            info.enabled = false;
            info.actions = Grain::AccessibilityAction::None;
        }
        return info;
    } catch (...) {
        return failedInfoForElement();
    }
}

auto roleForElement(const Grain::UIElement* element) noexcept -> Grain::AccessibilityRole {
    if (element == nullptr || !NSThread.isMainThread) {
        return Grain::AccessibilityRole::Ignored;
    }

    try {
        return element->accessibilityRole();
    } catch (...) {
        return Grain::AccessibilityRole::Ignored;
    }
}

auto activeDescendantForElement(const Grain::UIElement* element) noexcept
    -> const Grain::UIElement* {
    if (element == nullptr || !NSThread.isMainThread) {
        return nullptr;
    }

    try {
        return element->accessibilityActiveDescendant();
    } catch (...) {
        return nullptr;
    }
}

auto sharedStringEquals(const std::shared_ptr<const std::string>& lhs,
                        const std::shared_ptr<const std::string>& rhs) -> bool {
    if (lhs == nullptr || rhs == nullptr) {
        return lhs == rhs;
    }
    return *lhs == *rhs;
}

auto numericEquals(const std::optional<Grain::AccessibilityNumericValue>& lhs,
                   const std::optional<Grain::AccessibilityNumericValue>& rhs) -> bool {
    if (lhs.has_value() != rhs.has_value()) {
        return false;
    }
    if (!lhs.has_value()) {
        return true;
    }
    return lhs->value == rhs->value && lhs->minimum == rhs->minimum &&
           lhs->maximum == rhs->maximum && lhs->step == rhs->step;
}

auto scrollEquals(const std::optional<Grain::AccessibilityScrollValue>& lhs,
                  const std::optional<Grain::AccessibilityScrollValue>& rhs) -> bool {
    if (lhs.has_value() != rhs.has_value()) {
        return false;
    }
    if (!lhs.has_value()) {
        return true;
    }
    return lhs->x == rhs->x && lhs->y == rhs->y && lhs->maximum_x == rhs->maximum_x &&
           lhs->maximum_y == rhs->maximum_y && lhs->step == rhs->step;
}

auto nativeRole(Grain::AccessibilityRole role) -> NSAccessibilityRole {
    using Grain::AccessibilityRole;
    switch (role) {
    case AccessibilityRole::Button:
        return NSAccessibilityButtonRole;
    case AccessibilityRole::StaticText:
        return NSAccessibilityStaticTextRole;
    case AccessibilityRole::TextField:
    case AccessibilityRole::SecureTextField:
    case AccessibilityRole::SearchField:
        return NSAccessibilityTextFieldRole;
    case AccessibilityRole::Slider:
        return NSAccessibilitySliderRole;
    case AccessibilityRole::TextDocument:
    case AccessibilityRole::TextArea:
        return NSAccessibilityTextAreaRole;
    case AccessibilityRole::ScrollArea:
        return NSAccessibilityScrollAreaRole;
    case AccessibilityRole::Menu:
        return NSAccessibilityMenuRole;
    case AccessibilityRole::MenuItem:
        return NSAccessibilityMenuItemRole;
    case AccessibilityRole::CheckBox:
        return NSAccessibilityCheckBoxRole;
    case AccessibilityRole::RadioButton:
        return NSAccessibilityRadioButtonRole;
    case AccessibilityRole::ProgressIndicator:
        return NSAccessibilityProgressIndicatorRole;
    case AccessibilityRole::Image:
        return NSAccessibilityImageRole;
    case AccessibilityRole::PopUpButton:
        return NSAccessibilityPopUpButtonRole;
    case AccessibilityRole::ComboBox:
        return NSAccessibilityComboBoxRole;
    case AccessibilityRole::Ignored:
    case AccessibilityRole::Group:
    case AccessibilityRole::Separator:
        return NSAccessibilityGroupRole;
    }
    return NSAccessibilityGroupRole;
}

auto isFiniteRect(NSRect rect) -> bool {
    return std::isfinite(rect.origin.x) && std::isfinite(rect.origin.y) &&
           std::isfinite(rect.size.width) && std::isfinite(rect.size.height);
}

} // namespace

@interface GrainAccessibilityElement ()

- (void)invalidateChildren;
- (NSRect)rawAccessibilityFrame;
- (void)appendSelectedChildrenTo:(NSMutableArray*)selection;
- (void)purgeSecureValueIfNeeded;
- (void)accessibilityDidChange;
- (void)accessibilityHierarchyDidChange;
- (void)scheduleNotificationFlush;
- (void)flushNotificationsIfGeneration:(std::uint64_t)generation;
- (void)postAccessibilityChange;
- (void)rebuildAccessibilityTree;
- (void)postNotification:(NSAccessibilityNotificationName)name target:(id)target;
- (void)deliverNotification:(NSAccessibilityNotificationName)name target:(id)target;
- (BOOL)performAction:(Grain::AccessibilityAction)action;
- (BOOL)performSelectAllAction;
- (BOOL)performClearAction;
- (BOOL)performCancelAction;
- (BOOL)performShowMenuAction;
- (BOOL)performDismissAction;
- (BOOL)performUndoAction;
- (BOOL)performRedoAction;
- (BOOL)performScrollLeftAction;
- (BOOL)performScrollRightAction;
- (BOOL)performScrollUpAction;
- (BOOL)performScrollDownAction;
- (NSAccessibilityCustomAction*)customActionWithName:(NSString*)name selector:(SEL)selector;
- (void)updateParent:(GrainAccessibilityElement*)parent root:(id<GrainAccessibilityRoot>)root;

@end

namespace {

struct WrapperState {
    // Accessed on the main thread only. Queued blocks share ownership of this
    // state, never of a raw C++ element pointer.
    __unsafe_unretained GrainAccessibilityElement* wrapper = nil;
    std::uint64_t generation = 0;
};

enum class WrapperEvent { Change, Hierarchy, Destroy };

void dispatchWrapperEvent(const std::shared_ptr<WrapperState>& state, std::uint64_t generation,
                          WrapperEvent event) {
    // Block literals capture reference variables by reference. Capture an
    // owning local instead so queued delivery keeps the state alive.
    const std::shared_ptr<WrapperState> shared_state = state;
    dispatch_block_t delivery = ^{
      GrainAccessibilityElement* wrapper = shared_state->wrapper;
      if (wrapper == nil || shared_state->generation != generation) {
          return;
      }

      switch (event) {
      case WrapperEvent::Change:
          [wrapper accessibilityDidChange];
          break;
      case WrapperEvent::Hierarchy:
          [wrapper accessibilityHierarchyDidChange];
          break;
      case WrapperEvent::Destroy:
          [wrapper invalidate];
          break;
      }
    };

    if (event == WrapperEvent::Destroy && !NSThread.isMainThread) {
        // Derived teardown may already have started. There is no safe sync
        // point here; the portable owner pre-delete contract forbids this path.
        std::abort();
    }
    if (NSThread.isMainThread) {
        delivery();
    } else {
        dispatch_async(dispatch_get_main_queue(), delivery);
    }
}

} // namespace

@implementation GrainAccessibilityElement {
    Grain::UIElement* element_;
    std::uint64_t element_id_;
    __unsafe_unretained id<GrainAccessibilityRoot> root_;
    __unsafe_unretained GrainAccessibilityElement* parent_;
    NSMutableArray<GrainAccessibilityElement*>* children_;
    NSMutableArray<NSDictionary*>* pending_notifications_;

    std::shared_ptr<WrapperState> state_;
    std::vector<Grain::Events::ThreadSafeEmitter<>::ScopedConnection> connections_;
    Grain::AccessibilityInfo last_info_;
    GrainAccessibilityNotificationHandler notification_handler_;
    std::uint64_t flush_generation_;
    BOOL change_pending_;
    BOOL hierarchy_pending_;
    BOOL notification_flush_scheduled_;
    BOOL notification_flushing_;
    BOOL deallocating_;
}

- (instancetype)initWithElement:(Grain::UIElement*)element
                           root:(id<GrainAccessibilityRoot>)root
                         parent:(GrainAccessibilityElement*)parent {
    self = [super init];
    if (self == nil) {
        return nil;
    }
    if (!NSThread.isMainThread) {
        std::abort();
    }
    if (element == nullptr || root == nil) {
        [self release];
        return nil;
    }

    element_ = element;
    element_id_ = element->accessibilityInstanceId();
    root_ = root;
    parent_ = parent;
    children_ = [[NSMutableArray alloc] init];
    pending_notifications_ = [[NSMutableArray alloc] init];
    flush_generation_ = 0;
    change_pending_ = NO;
    hierarchy_pending_ = NO;
    notification_flush_scheduled_ = NO;
    notification_flushing_ = NO;
    deallocating_ = NO;

    if (children_ == nil || pending_notifications_ == nil) {
        element_ = nullptr;
        [self release];
        return nil;
    }

    try {
        last_info_ = infoForElement(element_);
        state_ = std::make_shared<WrapperState>();
        state_->wrapper = self;

        const auto generation = state_->generation;
        using ScopedConnection = Grain::Events::ThreadSafeEmitter<>::ScopedConnection;
        ScopedConnection changed_connection =
            element_->accessibilityChanged.connect([state = state_, generation]() {
                dispatchWrapperEvent(state, generation, WrapperEvent::Change);
            });
        ScopedConnection hierarchy_connection =
            element_->accessibilityHierarchyChanged.connect([state = state_, generation]() {
                dispatchWrapperEvent(state, generation, WrapperEvent::Hierarchy);
            });
        ScopedConnection destruction_connection = Grain::AccessibilityAdapter::connectDestruction(
            *element_, [state = state_, generation]() {
                dispatchWrapperEvent(state, generation, WrapperEvent::Destroy);
            });

        if (!changed_connection.connected() || !hierarchy_connection.connected() ||
            !destruction_connection.connected()) {
            element_ = nullptr;
            element_id_ = 0;
            root_ = nil;
            parent_ = nil;
            [self invalidate];
            [self release];
            return nil;
        }

        connections_.emplace_back(std::move(changed_connection));
        connections_.emplace_back(std::move(hierarchy_connection));
        connections_.emplace_back(std::move(destruction_connection));
    } catch (...) {
        element_ = nullptr;
        element_id_ = 0;
        root_ = nil;
        parent_ = nil;
        [self invalidate];
        [self release];
        return nil;
    }

    return self;
}

- (void)setNotificationHandler:(GrainAccessibilityNotificationHandler)handler {
    if (!NSThread.isMainThread) {
        std::abort();
    }
    if (notification_handler_ == handler) {
        return;
    }

    [[self retain] autorelease];
    ++flush_generation_;
    notification_flush_scheduled_ = NO;

    GrainAccessibilityNotificationHandler copied_handler = [handler copy];
    GrainAccessibilityNotificationHandler old_handler = notification_handler_;
    notification_handler_ = copied_handler;
    [old_handler release];

    if (notification_handler_ == nil &&
        (change_pending_ || hierarchy_pending_ || pending_notifications_.count > 0)) {
        [self scheduleNotificationFlush];
    }
}

- (void)dealloc {
    deallocating_ = YES;
    [self invalidate];
    [children_ release];
    children_ = nil;
    [pending_notifications_ release];
    pending_notifications_ = nil;
    state_.reset();
    [super dealloc];
}

- (void)invalidateChildren {
    NSArray<GrainAccessibilityElement*>* snapshot = [[children_ copy] autorelease];
    for (GrainAccessibilityElement* child in snapshot) {
        [child invalidate];
    }
    [children_ removeAllObjects];
}

- (void)invalidate {
    if (!NSThread.isMainThread) {
        std::abort();
    }

    if (!deallocating_) {
        // Pending targets and handlers may retain self. Keep the wrapper alive
        // while those ownership edges are cleared.
        [[self retain] autorelease];
    }

    const BOOL notify_destroyed = element_ != nullptr && notification_handler_ == nil;
    if (state_ != nullptr) {
        ++state_->generation;
        state_->wrapper = nil;
    }
    ++flush_generation_;
    connections_.clear();

    change_pending_ = NO;
    hierarchy_pending_ = NO;
    notification_flush_scheduled_ = NO;
    [pending_notifications_ removeAllObjects];

    [self invalidateChildren];

    element_ = nullptr;
    element_id_ = 0;
    root_ = nil;
    parent_ = nil;
    last_info_ = Grain::AccessibilityInfo{};

    GrainAccessibilityNotificationHandler old_handler = notification_handler_;
    notification_handler_ = nil;
    [old_handler release];

    if (notify_destroyed) {
        if (deallocating_) {
            @try {
                NSAccessibilityPostNotification(self,
                                                NSAccessibilityUIElementDestroyedNotification);
            } @catch (NSException* exception) {
                (void)exception;
            }
        } else {
            GrainAccessibilityElement* wrapper = self;
            dispatch_async(dispatch_get_main_queue(), ^{
              @try {
                  NSAccessibilityPostNotification(wrapper,
                                                  NSAccessibilityUIElementDestroyedNotification);
              } @catch (NSException* exception) {
                  (void)exception;
              }
            });
        }
    }
}

- (Grain::UIElement*)element {
    return NSThread.isMainThread ? element_ : nullptr;
}

- (void)updateParent:(GrainAccessibilityElement*)parent root:(id<GrainAccessibilityRoot>)root {
    if (element_ == nullptr) {
        return;
    }
    parent_ = parent;
    root_ = root;
}

+ (BOOL)updateChildren:(NSMutableArray<GrainAccessibilityElement*>*)storage
                  view:(Grain::View*)view
                  root:(id<GrainAccessibilityRoot>)root
                parent:(GrainAccessibilityElement*)parent {
    if (storage == nil || !NSThread.isMainThread) {
        return NO;
    }

    NSMutableArray<GrainAccessibilityElement*>* updated = [NSMutableArray array];
    BOOL success = YES;

    try {
        std::vector<Grain::UIElement*> desired;
        if (view != nullptr && root != nil && isElementExposed(view)) {
            desired = Grain::collectAccessibilityChildren(*view);
            desired.erase(std::remove_if(desired.begin(), desired.end(),
                                         [](Grain::UIElement* element) {
                                             return roleForElement(element) ==
                                                    Grain::AccessibilityRole::Separator;
                                         }),
                          desired.end());
        }

        for (Grain::UIElement* element : desired) {
            GrainAccessibilityElement* child = nil;
            for (GrainAccessibilityElement* candidate in storage) {
                if (candidate->element_ == element &&
                    candidate->element_id_ == element->accessibilityInstanceId()) {
                    child = candidate;
                    break;
                }
            }

            if (child != nil) {
                [child updateParent:parent root:root];
                [updated addObject:child];
                continue;
            }

            child = [[GrainAccessibilityElement alloc] initWithElement:element
                                                                  root:root
                                                                parent:parent];
            if (child == nil) {
                success = NO;
                break;
            }
            [updated addObject:child];
            [child release];
        }
    } catch (...) {
        success = NO;
    }

    if (!success) {
        for (GrainAccessibilityElement* child in storage) {
            [child invalidate];
        }
        for (GrainAccessibilityElement* child in updated) {
            if ([storage indexOfObjectIdenticalTo:child] == NSNotFound) {
                [child invalidate];
            }
        }
        [storage removeAllObjects];
        return NO;
    }

    for (GrainAccessibilityElement* child in storage) {
        if ([updated indexOfObjectIdenticalTo:child] == NSNotFound) {
            [child invalidate];
        }
    }
    [storage setArray:updated];
    return YES;
}

- (NSArray*)accessibilityChildren {
    if (element_ == nullptr || !NSThread.isMainThread) {
        return nil;
    }

    auto* view = element_->asView();
    if (view == nullptr || ![self hasVisibleAccessibilityFrame]) {
        return nil;
    }

    const BOOL updated = [GrainAccessibilityElement updateChildren:children_
                                                              view:view
                                                              root:root_
                                                            parent:self];
    if (!updated) {
        return @[];
    }

    NSMutableArray<GrainAccessibilityElement*>* exposed =
        [NSMutableArray arrayWithCapacity:children_.count];
    for (GrainAccessibilityElement* child in children_) {
        if ([child hasVisibleAccessibilityFrame]) {
            [exposed addObject:child];
        }
    }
    return [[exposed copy] autorelease];
}

- (void)rebuildAccessibilityTree {
    NSArray<GrainAccessibilityElement*>* children = [self accessibilityChildren];
    for (GrainAccessibilityElement* child in children) {
        [child rebuildAccessibilityTree];
    }
}

- (GrainAccessibilityElement*)findElement:(const Grain::UIElement*)element {
    if (element == nullptr || element_ == nullptr || ![self hasVisibleAccessibilityFrame]) {
        return nil;
    }
    if (element_ == element && element_id_ == element->accessibilityInstanceId()) {
        return self;
    }

    for (GrainAccessibilityElement* child in [self accessibilityChildren]) {
        if (GrainAccessibilityElement* found = [child findElement:element]) {
            return found;
        }
    }
    return nil;
}

- (id)accessibilityActiveDescendant {
    const auto* active = activeDescendantForElement(element_);
    return active != nullptr ? [self findElement:active] : nil;
}

- (void)appendSelectedChildrenTo:(NSMutableArray*)selection {
    for (GrainAccessibilityElement* child in [self accessibilityChildren]) {
        const auto info = infoForElement(child.element);
        if (!info.hidden && info.selected.value_or(false)) {
            [selection addObject:child];
        }
        [child appendSelectedChildrenTo:selection];
    }
}

- (NSArray*)accessibilitySelectedChildren {
    if (![self hasVisibleAccessibilityFrame] ||
        roleForElement(element_) != Grain::AccessibilityRole::Menu) {
        return nil;
    }

    NSMutableArray* selection = [NSMutableArray array];
    [self appendSelectedChildrenTo:selection];
    return selection.count > 0 ? [[selection copy] autorelease] : nil;
}

- (id)accessibilityHitTest:(NSPoint)point {
    if (![self hasVisibleAccessibilityFrame]) {
        return nil;
    }

    for (GrainAccessibilityElement* child in
         [[self accessibilityChildren] reverseObjectEnumerator]) {
        if (id hit = [child accessibilityHitTest:point]) {
            return hit;
        }
    }

    const NSRect frame = [self accessibilityFrame];
    return [self isAccessibilityElement] && NSPointInRect(point, frame) ? self : nil;
}

- (BOOL)hasVisibleAccessibilityFrame {
    if (!isElementFullyExposed(element_)) {
        return NO;
    }

    const NSRect frame = [self rawAccessibilityFrame];
    return isFiniteRect(frame) && !NSIsEmptyRect(frame) ? YES : NO;
}

- (BOOL)isAccessibilityElement {
    if (![self hasVisibleAccessibilityFrame]) {
        return NO;
    }

    const auto info = infoForElement(element_);
    return roleForElement(element_) != Grain::AccessibilityRole::Ignored &&
                   info.role != Grain::AccessibilityRole::Ignored
               ? YES
               : NO;
}

- (NSArray*)accessibilityRootChildren {
    if (![self hasVisibleAccessibilityFrame]) {
        return nil;
    }

    const auto info = infoForElement(element_);
    if (roleForElement(element_) == Grain::AccessibilityRole::Ignored ||
        info.role == Grain::AccessibilityRole::Ignored) {
        return [self accessibilityChildren];
    }
    return [NSArray arrayWithObject:self];
}

- (BOOL)accessibilityNotifiesWhenDestroyed {
    return YES;
}

- (NSRect)accessibilityFrame {
    if (!isElementFullyExposed(element_)) {
        return NSZeroRect;
    }
    return [self rawAccessibilityFrame];
}

- (NSRect)rawAccessibilityFrame {
    if (!isElementExposed(element_) || root_ == nil) {
        return NSZeroRect;
    }

    NSRect frame = NSZeroRect;
    @try {
        try {
            frame = [root_ grainAccessibilityFrameForElement:element_];
        } catch (...) {
            return NSZeroRect;
        }
    } @catch (NSException* exception) {
        (void)exception;
        return NSZeroRect;
    }
    if (!isFiniteRect(frame) || NSIsEmptyRect(frame)) {
        return NSZeroRect;
    }

    if (parent_ != nil) {
        const NSRect parent_frame = [parent_ rawAccessibilityFrame];
        if (NSIsEmptyRect(parent_frame)) {
            return NSZeroRect;
        }
        frame = NSIntersectionRect(frame, parent_frame);
    }

    return isFiniteRect(frame) && !NSIsEmptyRect(frame) ? frame : NSZeroRect;
}

- (NSPoint)accessibilityActivationPoint {
    const NSRect frame = [self accessibilityFrame];
    if (NSIsEmptyRect(frame)) {
        return NSZeroPoint;
    }
    return NSMakePoint(NSMidX(frame), NSMidY(frame));
}

- (id)accessibilityParent {
    if (![self hasVisibleAccessibilityFrame]) {
        return nil;
    }
    if (parent_ != nil) {
        return parent_;
    }
    return root_;
}

- (id)accessibilityTopLevelUIElement {
    return [self hasVisibleAccessibilityFrame] ? root_ : nil;
}

- (NSWindow*)accessibilityWindow {
    return [self hasVisibleAccessibilityFrame] && root_ != nil ? [root_ grainAccessibilityWindow]
                                                               : nil;
}

- (NSAccessibilityRole)accessibilityRole {
    return [self hasVisibleAccessibilityFrame] ? nativeRole(roleForElement(element_)) : nil;
}

- (NSAccessibilitySubrole)accessibilitySubrole {
    if (![self hasVisibleAccessibilityFrame]) {
        return nil;
    }

    const auto role = roleForElement(element_);
    if (role == Grain::AccessibilityRole::SecureTextField) {
        return NSAccessibilitySecureTextFieldSubrole;
    }
    if (role == Grain::AccessibilityRole::SearchField) {
        return NSAccessibilitySearchFieldSubrole;
    }
    return nil;
}

- (NSString*)accessibilityLabel {
    if (![self hasVisibleAccessibilityFrame]) {
        return nil;
    }
    const auto info = infoForElement(element_);
    return info.hidden ? nil : nonEmptyStringFromStd(info.label);
}

- (NSString*)accessibilityTitle {
    if (![self hasVisibleAccessibilityFrame]) {
        return nil;
    }
    const auto info = infoForElement(element_);
    if (info.hidden) {
        return nil;
    }
    if (!info.label.empty()) {
        return stringFromStd(info.label);
    }
    return info.value != nullptr ? stringFromStd(*info.value) : nil;
}

- (NSString*)accessibilityHelp {
    if (![self hasVisibleAccessibilityFrame]) {
        return nil;
    }
    const auto info = infoForElement(element_);
    return info.hidden ? nil : nonEmptyStringFromStd(info.hint);
}

- (id)accessibilityValue {
    if (![self hasVisibleAccessibilityFrame]) {
        return nil;
    }
    const auto info = infoForElement(element_);
    if (info.hidden) {
        return nil;
    }
    if ((info.role == Grain::AccessibilityRole::CheckBox ||
         info.role == Grain::AccessibilityRole::RadioButton) &&
        info.selected.has_value()) {
        return @(static_cast<BOOL>(info.selected.value()));
    }
    if (info.numeric_value.has_value()) {
        return @(info.numeric_value->value);
    }
    return info.value != nullptr ? stringFromStd(*info.value) : nil;
}

- (id)accessibilityMinValue {
    if (![self hasVisibleAccessibilityFrame]) {
        return nil;
    }
    const auto info = infoForElement(element_);
    return !info.hidden && info.numeric_value.has_value() ? @(info.numeric_value->minimum) : nil;
}

- (id)accessibilityMaxValue {
    if (![self hasVisibleAccessibilityFrame]) {
        return nil;
    }
    const auto info = infoForElement(element_);
    return !info.hidden && info.numeric_value.has_value() ? @(info.numeric_value->maximum) : nil;
}

- (BOOL)isAccessibilityFocused {
    if (![self hasVisibleAccessibilityFrame]) {
        return NO;
    }
    const auto info = infoForElement(element_);
    return !info.hidden && info.focused ? YES : NO;
}

- (BOOL)isAccessibilitySelected {
    if (![self hasVisibleAccessibilityFrame]) {
        return NO;
    }
    const auto info = infoForElement(element_);
    return !info.hidden && info.selected.value_or(false) ? YES : NO;
}

- (BOOL)isAccessibilityEnabled {
    if (![self hasVisibleAccessibilityFrame]) {
        return NO;
    }
    const auto info = infoForElement(element_);
    return !info.hidden && info.enabled ? YES : NO;
}

- (BOOL)isAccessibilityProtectedContent {
    return [self hasVisibleAccessibilityFrame] &&
                   roleForElement(element_) == Grain::AccessibilityRole::SecureTextField
               ? YES
               : NO;
}

- (BOOL)performAction:(Grain::AccessibilityAction)action {
    if (![self isAccessibilityElement]) {
        return NO;
    }

    const auto info = infoForElement(element_);
    if (info.hidden || !info.enabled) {
        return NO;
    }

    try {
        return element_->performAccessibilityAction(action) ? YES : NO;
    } catch (...) {
        return NO;
    }
}

- (BOOL)accessibilityPerformPress {
    return [self performAction:Grain::AccessibilityAction::Press];
}

- (BOOL)accessibilityPerformIncrement {
    return [self performAction:Grain::AccessibilityAction::Increment];
}

- (BOOL)accessibilityPerformDecrement {
    return [self performAction:Grain::AccessibilityAction::Decrement];
}

- (void)postNotification:(NSAccessibilityNotificationName)name target:(id)target {
    if (element_ == nullptr || name == nil || !NSThread.isMainThread) {
        return;
    }

    NSDictionary* notification = @{
        @"name" : name,
        @"target" : target != nil ? target : self,
    };
    [pending_notifications_ addObject:notification];
    [self scheduleNotificationFlush];
}

- (void)deliverNotification:(NSAccessibilityNotificationName)name target:(id)target {
    if (element_ == nullptr || !NSThread.isMainThread) {
        return;
    }

    [[self retain] autorelease];
    GrainAccessibilityNotificationHandler handler = [notification_handler_ copy];
    id retained_target = [target retain];

    @try {
        try {
            if (handler != nil) {
                handler(retained_target, name);
            } else {
                NSAccessibilityPostNotification(retained_target, name);
            }
        } catch (...) {
            // C++ exceptions must not cross an AppKit notification boundary.
        }
    } @catch (NSException* exception) {
        (void)exception;
    } @finally {
        [handler release];
        [retained_target release];
    }
}

- (BOOL)performSelectAllAction {
    const BOOL performed = [self performAction:Grain::AccessibilityAction::SelectAll];
    if (performed) {
        [self postNotification:NSAccessibilitySelectedTextChangedNotification target:self];
    }
    return performed;
}

- (BOOL)performClearAction {
    return [self performAction:Grain::AccessibilityAction::Clear];
}

- (BOOL)performCancelAction {
    return [self performAction:Grain::AccessibilityAction::Cancel];
}

- (BOOL)performShowMenuAction {
    return [self performAction:Grain::AccessibilityAction::ShowMenu];
}

- (BOOL)performDismissAction {
    return [self performAction:Grain::AccessibilityAction::Dismiss];
}

- (BOOL)performUndoAction {
    return [self performAction:Grain::AccessibilityAction::Undo];
}

- (BOOL)performRedoAction {
    return [self performAction:Grain::AccessibilityAction::Redo];
}

- (BOOL)performScrollLeftAction {
    return [self performAction:Grain::AccessibilityAction::ScrollLeft];
}

- (BOOL)performScrollRightAction {
    return [self performAction:Grain::AccessibilityAction::ScrollRight];
}

- (BOOL)performScrollUpAction {
    return [self performAction:Grain::AccessibilityAction::ScrollUp];
}

- (BOOL)performScrollDownAction {
    return [self performAction:Grain::AccessibilityAction::ScrollDown];
}

- (NSAccessibilityCustomAction*)customActionWithName:(NSString*)name selector:(SEL)selector {
    return [[[NSAccessibilityCustomAction alloc] initWithName:name target:self
                                                     selector:selector] autorelease];
}

- (NSArray<NSAccessibilityCustomAction*>*)accessibilityCustomActions {
    if (@available(macOS 10.13, *)) {
        if (![self isAccessibilityElement]) {
            return nil;
        }

        const auto info = infoForElement(element_);
        NSMutableArray<NSAccessibilityCustomAction*>* actions = [NSMutableArray array];

        if (Grain::hasAccessibilityAction(info.actions, Grain::AccessibilityAction::SelectAll)) {
            [actions addObject:[self customActionWithName:NSLocalizedString(@"Select All", @"")
                                                 selector:@selector(performSelectAllAction)]];
        }
        if (Grain::hasAccessibilityAction(info.actions, Grain::AccessibilityAction::Clear)) {
            [actions addObject:[self customActionWithName:NSLocalizedString(@"Clear", @"")
                                                 selector:@selector(performClearAction)]];
        }
        if (Grain::hasAccessibilityAction(info.actions, Grain::AccessibilityAction::Cancel)) {
            [actions addObject:[self customActionWithName:NSLocalizedString(@"Cancel", @"")
                                                 selector:@selector(performCancelAction)]];
        }
        if (Grain::hasAccessibilityAction(info.actions, Grain::AccessibilityAction::ShowMenu)) {
            [actions addObject:[self customActionWithName:NSLocalizedString(@"Show Menu", @"")
                                                 selector:@selector(performShowMenuAction)]];
        }
        if (Grain::hasAccessibilityAction(info.actions, Grain::AccessibilityAction::Dismiss)) {
            [actions addObject:[self customActionWithName:NSLocalizedString(@"Dismiss", @"")
                                                 selector:@selector(performDismissAction)]];
        }
        if (Grain::hasAccessibilityAction(info.actions, Grain::AccessibilityAction::Undo)) {
            [actions addObject:[self customActionWithName:NSLocalizedString(@"Undo", @"")
                                                 selector:@selector(performUndoAction)]];
        }
        if (Grain::hasAccessibilityAction(info.actions, Grain::AccessibilityAction::Redo)) {
            [actions addObject:[self customActionWithName:NSLocalizedString(@"Redo", @"")
                                                 selector:@selector(performRedoAction)]];
        }
        if (Grain::hasAccessibilityAction(info.actions, Grain::AccessibilityAction::ScrollLeft)) {
            [actions addObject:[self customActionWithName:NSLocalizedString(@"Scroll Left", @"")
                                                 selector:@selector(performScrollLeftAction)]];
        }
        if (Grain::hasAccessibilityAction(info.actions, Grain::AccessibilityAction::ScrollRight)) {
            [actions addObject:[self customActionWithName:NSLocalizedString(@"Scroll Right", @"")
                                                 selector:@selector(performScrollRightAction)]];
        }
        if (Grain::hasAccessibilityAction(info.actions, Grain::AccessibilityAction::ScrollUp)) {
            [actions addObject:[self customActionWithName:NSLocalizedString(@"Scroll Up", @"")
                                                 selector:@selector(performScrollUpAction)]];
        }
        if (Grain::hasAccessibilityAction(info.actions, Grain::AccessibilityAction::ScrollDown)) {
            [actions addObject:[self customActionWithName:NSLocalizedString(@"Scroll Down", @"")
                                                 selector:@selector(performScrollDownAction)]];
        }

        return actions.count > 0 ? [[actions copy] autorelease] : nil;
    }
    return nil;
}

- (void)purgeSecureValueIfNeeded {
    if (roleForElement(element_) == Grain::AccessibilityRole::SecureTextField) {
        last_info_.value.reset();
        last_info_.numeric_value.reset();
    }
}

- (void)accessibilityDidChange {
    if (element_ == nullptr || !NSThread.isMainThread) {
        return;
    }

    change_pending_ = YES;
    [self scheduleNotificationFlush];
}

- (void)accessibilityHierarchyDidChange {
    if (element_ == nullptr || !NSThread.isMainThread) {
        return;
    }

    hierarchy_pending_ = YES;
    [self scheduleNotificationFlush];
}

- (void)scheduleNotificationFlush {
    if (element_ == nullptr || notification_handler_ != nil || notification_flush_scheduled_ ||
        !NSThread.isMainThread) {
        return;
    }

    notification_flush_scheduled_ = YES;
    const std::uint64_t generation = flush_generation_;
    GrainAccessibilityElement* wrapper = self;
    dispatch_async(dispatch_get_main_queue(), ^{
      [wrapper flushNotificationsIfGeneration:generation];
    });
}

- (void)flushNotificationsIfGeneration:(std::uint64_t)generation {
    if (generation != flush_generation_) {
        return;
    }
    notification_flush_scheduled_ = NO;
    [self flushNotifications];
}

- (void)flushNotifications {
    if (!NSThread.isMainThread || notification_flushing_) {
        return;
    }

    // A handler may clear itself, invalidate this wrapper, or release its last
    // external reference. Keep the wrapper alive through the complete drain.
    [[self retain] autorelease];
    ++flush_generation_;
    const std::uint64_t generation = flush_generation_;
    notification_flush_scheduled_ = NO;
    notification_flushing_ = YES;

    @try {
        while (element_ != nullptr && generation == flush_generation_ &&
               (hierarchy_pending_ || change_pending_ || pending_notifications_.count > 0)) {
            if (hierarchy_pending_) {
                hierarchy_pending_ = NO;
                [self rebuildAccessibilityTree];
                if (element_ == nullptr) {
                    continue;
                }
                if (generation != flush_generation_) {
                    hierarchy_pending_ = YES;
                    continue;
                }
                [self deliverNotification:NSAccessibilityLayoutChangedNotification target:self];
                continue;
            }

            if (change_pending_) {
                change_pending_ = NO;
                [self postAccessibilityChange];
                continue;
            }

            NSDictionary* notification = [[pending_notifications_[0] retain] autorelease];
            [pending_notifications_ removeObjectAtIndex:0];
            [self deliverNotification:notification[@"name"] target:notification[@"target"]];
        }
    } @finally {
        notification_flushing_ = NO;
    }
}

- (void)postAccessibilityChange {
    if (element_ == nullptr) {
        return;
    }

    try {
        [self purgeSecureValueIfNeeded];
        const auto current = infoForElement(element_);
        const auto previous = last_info_;
        last_info_ = current;

        const bool is_toggle = current.role == Grain::AccessibilityRole::CheckBox ||
                               current.role == Grain::AccessibilityRole::RadioButton;
        const bool selection_changed = current.selected != previous.selected;
        const bool layout_changed =
            current.role != previous.role || current.hidden != previous.hidden ||
            !scrollEquals(current.scroll_value, previous.scroll_value) ||
            current.enabled != previous.enabled || current.editable != previous.editable ||
            current.pressed != previous.pressed || current.active != previous.active ||
            current.actions != previous.actions;
        const bool value_changed = !sharedStringEquals(current.value, previous.value) ||
                                   !numericEquals(current.numeric_value, previous.numeric_value) ||
                                   (is_toggle && selection_changed);
        const bool title_changed = current.label != previous.label || current.hint != previous.hint;
        const bool focus_changed = current.focused != previous.focused;
        const std::uint64_t generation = flush_generation_;
        NSMutableArray<NSDictionary*>* deferred_notifications = [NSMutableArray array];

        // A callback may invalidate the wrapper or change the handler mode.
        // Stop direct delivery at that boundary and retain undelivered work for
        // a later flush instead of switching modes in the middle of a batch.
        const auto deliver = [&](NSAccessibilityNotificationName name, id target) {
            if (element_ == nullptr) {
                return;
            }
            if (generation != flush_generation_) {
                [deferred_notifications addObject:@{
                    @"name" : name,
                    @"target" : target != nil ? target : self,
                }];
                return;
            }
            [self deliverNotification:name target:target];
        };

        if (layout_changed) {
            deliver(NSAccessibilityLayoutChangedNotification, self);
        }
        if (value_changed) {
            deliver(NSAccessibilityValueChangedNotification, self);
        }
        if (title_changed) {
            deliver(NSAccessibilityTitleChangedNotification, self);
        }
        if (!is_toggle && selection_changed) {
            id parent = element_ != nullptr ? [self accessibilityParent] : nil;
            deliver(NSAccessibilitySelectedChildrenChangedNotification,
                    parent != nil ? parent : self);
        }
        if (focus_changed) {
            deliver(NSAccessibilityFocusedUIElementChangedNotification, self);
        }

        // Change notifications have priority over older explicit pending
        // notifications. Reinsert the complete deferred batch in its original
        // order rather than appending it behind that older work.
        if (deferred_notifications.count > 0 && element_ != nullptr) {
            for (NSDictionary* notification in [deferred_notifications reverseObjectEnumerator]) {
                [pending_notifications_ insertObject:notification atIndex:0];
            }
            [self scheduleNotificationFlush];
        }
    } catch (...) {
        last_info_ = Grain::AccessibilityInfo{};
        [self invalidateChildren];
    }
}

@end
