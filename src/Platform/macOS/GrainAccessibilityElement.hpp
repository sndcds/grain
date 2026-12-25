#pragma once

#import <AppKit/AppKit.h>

namespace Grain {
class UIElement;
class View;
} // namespace Grain

@class GrainAccessibilityElement;

typedef void (^GrainAccessibilityNotificationHandler)(id target,
                                                      NSAccessibilityNotificationName name);

@protocol GrainAccessibilityRoot <NSObject>

- (NSRect)grainAccessibilityFrameForElement:(Grain::UIElement*)element;
- (NSWindow*)grainAccessibilityWindow;

@end

@interface GrainAccessibilityElement : NSObject <NSAccessibilityElement>

- (instancetype)initWithElement:(Grain::UIElement*)element
                           root:(id<GrainAccessibilityRoot>)root
                         parent:(GrainAccessibilityElement*)parent;

// Main-thread confined; off-main invalidation aborts and off-main queries fail
// closed. Root and parent references are non-owning. Owners must invalidate the
// subtree before releasing it, including wrappers with self-capturing handlers.
- (void)invalidate;

// Test seam: a non-nil handler suppresses native notifications. Changes are
// queued and delivered only by flushNotifications. Nil restores native delivery.
// Pending targets stay retained until flushNotifications or invalidate.
- (void)setNotificationHandler:(GrainAccessibilityNotificationHandler)handler;
- (void)flushNotifications;

- (Grain::UIElement*)element;
// The requested element must be alive and is matched by pointer and lifetime identity.
- (GrainAccessibilityElement*)findElement:(const Grain::UIElement*)element;
- (id)accessibilityHitTest:(NSPoint)point;
- (id)accessibilityActiveDescendant;
- (NSArray*)accessibilitySelectedChildren;

// Reuses surviving wrappers by C++ pointer and stable lifetime identity. Removed
// wrappers are invalidated before removal. Returns NO after clearing a failed rebuild.
+ (BOOL)updateChildren:(NSMutableArray<GrainAccessibilityElement*>*)storage
                  view:(Grain::View*)view
                  root:(id<GrainAccessibilityRoot>)root
                parent:(GrainAccessibilityElement*)parent;

- (NSArray*)accessibilityChildren;
// Shared exposure policy: visible ancestry, valid metadata and roles across the
// complete C++ ancestry, and nonempty validated geometry.
- (BOOL)hasVisibleAccessibilityFrame;
// Returns self for a normal root or promoted children for an Ignored root.
- (NSArray*)accessibilityRootChildren;
- (BOOL)isAccessibilityElement;
- (BOOL)accessibilityNotifiesWhenDestroyed;
- (NSPoint)accessibilityActivationPoint;
- (id)accessibilityTopLevelUIElement;
- (NSWindow*)accessibilityWindow;
- (NSAccessibilityRole)accessibilityRole;
- (NSAccessibilitySubrole)accessibilitySubrole;
- (NSString*)accessibilityLabel;
- (NSString*)accessibilityTitle;
- (NSString*)accessibilityHelp;
- (id)accessibilityValue;
- (id)accessibilityMinValue;
- (id)accessibilityMaxValue;
- (BOOL)isAccessibilityFocused;
- (BOOL)isAccessibilitySelected;
- (BOOL)isAccessibilityEnabled;
- (BOOL)isAccessibilityProtectedContent;
- (BOOL)accessibilityPerformPress;
- (BOOL)accessibilityPerformIncrement;
- (BOOL)accessibilityPerformDecrement;
- (NSArray<NSAccessibilityCustomAction*>*)accessibilityCustomActions;

@end
