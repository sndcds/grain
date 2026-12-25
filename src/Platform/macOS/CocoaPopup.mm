#import <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>

#include "../PopupGeometry.hpp"
#include "CocoaPopup.hpp"
#include "CocoaWindow.hpp"

#import <dispatch/dispatch.h>

#include <utility>

@interface GrainPopupPanel : NSPanel

@property(nonatomic, assign) BOOL grainAcceptsKeyboardFocus;

@end

@implementation GrainPopupPanel

- (BOOL)canBecomeKeyWindow {
    return self.grainAcceptsKeyboardFocus;
}

- (BOOL)canBecomeMainWindow {
    return NO;
}

@end

namespace Grain::Platform {

class CocoaPopup::Impl : public std::enable_shared_from_this<CocoaPopup::Impl> {
  public:
    GrainPopupPanel* panel_ = nil;
    NSWindow* parent_ = nil;
    NSView* content_view_ = nil;
    NSTimeInterval shown_at_ = 0.0;
    id event_monitor_ = nil;
    id global_event_monitor_ = nil;
    DismissalHandler dismissal_handler_;
    std::uint64_t presentation_generation_ = 0;

    Rectd anchor_{};
    Sized size_{};
    PopupOptions options_{};

    NSWindow* previous_key_window_ = nil;
    NSResponder* previous_first_responder_ = nil;
    bool restore_focus_ = false;

    ~Impl() {
        clearFocusRestoration();
    }

    void updatePosition() {
        if (panel_ == nil || parent_ == nil || parent_.contentView == nil ||
            !std::isfinite(anchor_.x) || !std::isfinite(anchor_.y) ||
            !std::isfinite(anchor_.width) || !std::isfinite(anchor_.height)) {
            return;
        }

        NSScreen* screen = parent_.screen;
        if (screen == nil) {
            screen = [NSScreen mainScreen];
        }
        if (screen == nil) {
            return;
        }

        const NSRect anchor_rect = NSMakeRect(anchor_.x, anchor_.y, anchor_.width, anchor_.height);
        const NSRect window_anchor = [parent_.contentView convertRect:anchor_rect toView:nil];
        const NSRect screen_anchor = [parent_ convertRectToScreen:window_anchor];
        const NSRect visible_frame = screen.visibleFrame;

        const Rectd screen_anchor_rect{NSMinX(screen_anchor), NSMinY(screen_anchor),
                                       NSWidth(screen_anchor), NSHeight(screen_anchor)};
        const Rectd visible_screen{NSMinX(visible_frame), NSMinY(visible_frame),
                                   NSWidth(visible_frame), NSHeight(visible_frame)};
        const auto resolved =
            resolvePopupGeometry(screen_anchor_rect, size_, options_, visible_screen);

        [panel_ setFrame:NSMakeRect(resolved.frame.x, resolved.frame.y, resolved.frame.width,
                                    resolved.frame.height)
                 display:YES];
    }

    void stopEventMonitor() {
        if (event_monitor_ != nil) {
            id monitor = event_monitor_;
            event_monitor_ = nil;
            [NSEvent removeMonitor:monitor];
        }

        if (global_event_monitor_ != nil) {
            id monitor = global_event_monitor_;
            global_event_monitor_ = nil;
            [NSEvent removeMonitor:monitor];
        }
    }

    void clearFocusRestoration() {
        restore_focus_ = false;

        [previous_first_responder_ release];
        previous_first_responder_ = nil;

        [previous_key_window_ release];
        previous_key_window_ = nil;
    }

    void captureFocus() {
        clearFocusRestoration();

        NSWindow* key_window = [NSApp keyWindow];
        if (key_window == nil || key_window == panel_) {
            key_window = parent_;
        }
        if (key_window == nil) {
            return;
        }

        previous_key_window_ = [key_window retain];
        previous_first_responder_ = [[key_window firstResponder] retain];
        restore_focus_ = true;
    }

    void restoreFocus() {
        if (!restore_focus_) {
            return;
        }

        NSWindow* window = previous_key_window_;
        NSResponder* responder = previous_first_responder_;
        restore_focus_ = false;

        if (window != nil && window.isVisible) {
            [window makeKeyWindow];

            BOOL restored = NO;
            if (responder != nil) {
                restored = [window makeFirstResponder:responder];
            }
            if (!restored && window.contentView != nil) {
                [window makeFirstResponder:window.contentView];
            }
        } else if (parent_ != nil && parent_.isVisible) {
            [parent_ makeKeyWindow];
            if (parent_.contentView != nil) {
                [parent_ makeFirstResponder:parent_.contentView];
            }
        }

        clearFocusRestoration();
    }

    void dismissInternal(PopupCloseReason reason, bool should_restore_focus, bool notify,
                         std::uint64_t presentation_generation) {
        const bool was_visible = panel_ != nil && panel_.isVisible;
        if (panel_ != nil) {
            [panel_ orderOut:nil];
        }

        stopEventMonitor();

        if (should_restore_focus) {
            restoreFocus();
        } else {
            clearFocusRestoration();
        }

        if (notify && was_visible && dismissal_handler_) {
            dismissal_handler_(reason, presentation_generation);
        }
    }

    void dismiss(bool should_restore_focus = true) {
        dismissInternal(PopupCloseReason::Programmatic, should_restore_focus, false,
                        presentation_generation_);
    }

    void dismissFromPlatform(PopupCloseReason reason, bool should_restore_focus,
                             std::uint64_t presentation_generation) {
        if (presentation_generation != presentation_generation_) {
            return;
        }
        dismissInternal(reason, should_restore_focus, true, presentation_generation);
    }

    [[nodiscard]] auto shouldDismissMouseEvent(NSEvent* event) const -> bool {
        if (panel_ == nil || !panel_.isVisible || !options_.dismiss_on_outside_click ||
            event.window == panel_) {
            return false;
        }

        const NSTimeInterval elapsed = NSProcessInfo.processInfo.systemUptime - shown_at_;
        return elapsed >= 0.25;
    }

    void startEventMonitor() {
        if (event_monitor_ != nil || global_event_monitor_ != nil) {
            return;
        }

        std::weak_ptr<Impl> weak_self = weak_from_this();
        const std::uint64_t presentation_generation = presentation_generation_;

        dispatch_async(dispatch_get_main_queue(), ^{
          auto self = weak_self.lock();

          if (!self || self->presentation_generation_ != presentation_generation ||
              self->panel_ == nil || !self->panel_.isVisible) {
              return;
          }

          const NSEventMask mouse_mask =
              NSEventMaskLeftMouseDown | NSEventMaskRightMouseDown | NSEventMaskOtherMouseDown;
          const NSEventMask local_mask = mouse_mask | NSEventMaskKeyDown;

          self->event_monitor_ = [NSEvent
              addLocalMonitorForEventsMatchingMask:local_mask
                                           handler:^NSEvent*(NSEvent* event) {
                                             auto self = weak_self.lock();

                                             if (!self ||
                                                 self->presentation_generation_ !=
                                                     presentation_generation ||
                                                 self->panel_ == nil || !self->panel_.isVisible) {
                                                 return event;
                                             }

                                             if (event.type == NSEventTypeKeyDown) {
                                                 if (event.keyCode == kVK_Escape &&
                                                     (event.window == self->parent_ ||
                                                      event.window == self->panel_)) {
                                                     self->dismissFromPlatform(
                                                         PopupCloseReason::Escape, true,
                                                         presentation_generation);
                                                     return nil;
                                                 }

                                                 return event;
                                             }

                                             if (self->shouldDismissMouseEvent(event)) {
                                                 // Clicking another window must not steal its focus
                                                 // back. Clicking the parent restores the previous
                                                 // responder before the click is delivered to that
                                                 // parent.
                                                 self->dismissFromPlatform(
                                                     PopupCloseReason::OutsideClick,
                                                     event.window == self->parent_,
                                                     presentation_generation);
                                             }

                                             return event;
                                           }];

          if (self->options_.dismiss_on_outside_click) {
              self->global_event_monitor_ = [NSEvent
                  addGlobalMonitorForEventsMatchingMask:mouse_mask
                                                handler:^(NSEvent* event) {
                                                  auto self = weak_self.lock();
                                                  if (self &&
                                                      self->shouldDismissMouseEvent(event)) {
                                                      self->dismissFromPlatform(
                                                          PopupCloseReason::OutsideClick, false,
                                                          presentation_generation);
                                                  }
                                                }];
          }
        });
    }
};

CocoaPopup::CocoaPopup() : impl_(std::make_shared<Impl>()) {}

CocoaPopup::~CocoaPopup() {
    hide();
    if (impl_ != nullptr) {
        impl_->dismissal_handler_ = nullptr;
    }

    if (impl_ == nullptr || impl_->panel_ == nil) {
        return;
    }

    NSWindow* parent = impl_->panel_.parentWindow;
    if (parent != nil) {
        [parent removeChildWindow:impl_->panel_];
    }

    [impl_->panel_ setContentView:nil];
    [impl_->panel_ release];
    impl_->panel_ = nil;
    impl_->parent_ = nil;
    impl_->content_view_ = nil;
}

void CocoaPopup::show(Window& parent, View* content, const Rectd& anchor, const Sized& size,
                      const PopupOptions& options) {
    if (impl_ == nullptr || content == nullptr || !std::isfinite(size.width) ||
        !std::isfinite(size.height) || size.width <= 0.0 || size.height <= 0.0) {
        return;
    }

    auto* cocoa_parent = dynamic_cast<CocoaWindow*>(&parent);
    if (cocoa_parent == nullptr) {
        return;
    }

    auto* native_parent = static_cast<NSWindow*>(cocoa_parent->nativeWindow());
    auto* native_content = static_cast<NSView*>(content->nativeView());

    if (native_parent == nil || native_content == nil) {
        return;
    }

    const bool was_visible = impl_->panel_ != nil && impl_->panel_.isVisible;

    impl_->parent_ = native_parent;
    impl_->content_view_ = native_content;
    impl_->anchor_ = anchor;
    impl_->size_ = size;
    impl_->options_ = options;

    if (impl_->panel_ == nil) {
        impl_->panel_ = [[GrainPopupPanel alloc]
            initWithContentRect:NSMakeRect(0.0, 0.0, size.width, size.height)
                      styleMask:NSWindowStyleMaskBorderless
                        backing:NSBackingStoreBuffered
                          defer:NO];

        if (impl_->panel_ == nil) {
            return;
        }

        [impl_->panel_ setReleasedWhenClosed:NO];
        [impl_->panel_ setOpaque:NO];
        [impl_->panel_ setBackgroundColor:[NSColor clearColor]];
        [impl_->panel_ setHasShadow:YES];
        [impl_->panel_ setLevel:NSPopUpMenuWindowLevel];
        [impl_->panel_ setAcceptsMouseMovedEvents:YES];
        [impl_->panel_ setHidesOnDeactivate:NO];
    }

    [impl_->panel_ setGrainAcceptsKeyboardFocus:options.accepts_keyboard_focus ? YES : NO];
    [impl_->panel_ setContentView:native_content];
    [native_content setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable];

    if (impl_->panel_.parentWindow != native_parent) {
        if (impl_->panel_.parentWindow != nil) {
            [impl_->panel_.parentWindow removeChildWindow:impl_->panel_];
        }

        [native_parent addChildWindow:impl_->panel_ ordered:NSWindowAbove];
    }

    if (!was_visible) {
        ++impl_->presentation_generation_;
    }

    impl_->updatePosition();
    impl_->shown_at_ = NSProcessInfo.processInfo.systemUptime;

    if (options.accepts_keyboard_focus) {
        if (!was_visible) {
            impl_->captureFocus();
        }

        [impl_->panel_ makeKeyAndOrderFront:nil];
        [impl_->panel_ makeFirstResponder:native_content];
    } else {
        if (impl_->restore_focus_) {
            impl_->restoreFocus();
        } else if (impl_->panel_.isKeyWindow && native_parent != nil) {
            [native_parent makeKeyWindow];
        }

        [impl_->panel_ orderFront:nil];
    }

    // Options may change between presentations of the same native popup.
    impl_->stopEventMonitor();
    impl_->startEventMonitor();
}

void CocoaPopup::hide() {
    if (impl_ != nullptr) {
        impl_->dismiss();
    }
}

void CocoaPopup::reposition(const Rectd& anchor) {
    if (impl_ == nullptr) {
        return;
    }

    impl_->anchor_ = anchor;
    impl_->updatePosition();
}

void CocoaPopup::resize(const Sized& size) {
    if (impl_ == nullptr) {
        return;
    }

    impl_->size_ = size;
    impl_->updatePosition();
}

auto CocoaPopup::isVisible() const -> bool {
    return impl_ != nullptr && impl_->panel_ != nil && impl_->panel_.isVisible;
}

auto CocoaPopup::setDismissalHandler(DismissalHandler handler) -> bool {
    if (impl_ == nullptr) {
        return false;
    }
    impl_->dismissal_handler_ = std::move(handler);
    return true;
}

auto CocoaPopup::presentationGeneration() const -> std::uint64_t {
    return impl_ != nullptr ? impl_->presentation_generation_ : 0;
}

auto createPopup() -> std::unique_ptr<Popup> {
    return std::make_unique<CocoaPopup>();
}

} // namespace Grain::Platform
