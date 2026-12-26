#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>

#include "../../UI/TextFieldInputClient.hpp"
#include "CoreGraphicContext.hpp"
#include "GrainAccessibilityElement.hpp"
#include "GrainRootView.hpp"

#include <grain/Geometry/Rect.hpp>
#include <grain/Input/Event.hpp>
#include <grain/Platform/Platform.hpp>
#include <grain/UI/TextField.hpp>
#include <grain/UI/View.hpp>

#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>

namespace {

auto viewRectToRoot(const Grain::View& view) -> Grain::Rectd {
    const auto& bounds = view.bounds();
    return view.parentView() != nullptr ? view.mapRectToRoot(bounds) : bounds;
}

auto accessibilityRectToRoot(const Grain::UIElement& element) -> Grain::Rectd {
    const auto& bounds = element.bounds();
    Grain::Rectd result = bounds;
    if (const auto* view = element.asView(); view != nullptr && view->parentView() != nullptr) {
        result = view->mapRectToRoot(bounds);
    } else if (const auto* parent = element.parentView()) {
        result = parent->mapRectToRoot(bounds);
    }

    for (const auto* current = &element; current != nullptr; current = current->parent()) {
        if (current->accessibilityHidden() || !current->visible()) {
            return {};
        }
        if (current == &element) {
            continue;
        }
        if (const auto* view = current->asView(); view != nullptr) {
            result = result.intersection(viewRectToRoot(*view));
            if (!result.isValid()) {
                return {};
            }
        }
    }
    return result;
}

class CoreGraphicsDrawGuard {
  public:
    explicit CoreGraphicsDrawGuard(CGContextRef context) : context_(context) {
        CGContextSaveGState(context_);
        CGContextBeginPath(context_);
    }

    ~CoreGraphicsDrawGuard() {
        // The current path is not part of the saved graphics state.
        CGContextBeginPath(context_);
        CGContextRestoreGState(context_);
    }

    CoreGraphicsDrawGuard(const CoreGraphicsDrawGuard&) = delete;
    auto operator=(const CoreGraphicsDrawGuard&) -> CoreGraphicsDrawGuard& = delete;

  private:
    CGContextRef context_;
};

} // namespace

namespace Grain {

auto keyCodeFromEvent(NSEvent* event) -> KeyCode {
    switch (event.keyCode) {
    case kVK_Escape:
        return KeyCode::Escape;
    case kVK_Return:
        return KeyCode::Enter;
    case kVK_Tab:
        return KeyCode::Tab;
    case kVK_Delete:
        return KeyCode::Backspace;
    case kVK_Space:
        return KeyCode::Space;

    case kVK_LeftArrow:
        return KeyCode::Left;
    case kVK_RightArrow:
        return KeyCode::Right;
    case kVK_UpArrow:
        return KeyCode::Up;
    case kVK_DownArrow:
        return KeyCode::Down;

    case kVK_Home:
        return KeyCode::Home;
    case kVK_End:
        return KeyCode::End;
    case kVK_PageUp:
        return KeyCode::PageUp;
    case kVK_PageDown:
        return KeyCode::PageDown;
    case kVK_ForwardDelete:
        return KeyCode::Delete;

    case kVK_Shift:
    case kVK_RightShift:
        return KeyCode::Shift;
    case kVK_Control:
    case kVK_RightControl:
        return KeyCode::Control;
    case kVK_Option:
    case kVK_RightOption:
        return KeyCode::Alt;
    case kVK_Command:
        return KeyCode::Super;

    case kVK_ANSI_A:
        return KeyCode::A;
    case kVK_ANSI_B:
        return KeyCode::B;
    case kVK_ANSI_C:
        return KeyCode::C;
    case kVK_ANSI_D:
        return KeyCode::D;
    case kVK_ANSI_E:
        return KeyCode::E;
    case kVK_ANSI_F:
        return KeyCode::F;
    case kVK_ANSI_G:
        return KeyCode::G;
    case kVK_ANSI_H:
        return KeyCode::H;
    case kVK_ANSI_I:
        return KeyCode::I;
    case kVK_ANSI_J:
        return KeyCode::J;
    case kVK_ANSI_K:
        return KeyCode::K;
    case kVK_ANSI_L:
        return KeyCode::L;
    case kVK_ANSI_M:
        return KeyCode::M;
    case kVK_ANSI_N:
        return KeyCode::N;
    case kVK_ANSI_O:
        return KeyCode::O;
    case kVK_ANSI_P:
        return KeyCode::P;
    case kVK_ANSI_Q:
        return KeyCode::Q;
    case kVK_ANSI_R:
        return KeyCode::R;
    case kVK_ANSI_S:
        return KeyCode::S;
    case kVK_ANSI_T:
        return KeyCode::T;
    case kVK_ANSI_U:
        return KeyCode::U;
    case kVK_ANSI_V:
        return KeyCode::V;
    case kVK_ANSI_W:
        return KeyCode::W;
    case kVK_ANSI_X:
        return KeyCode::X;
    case kVK_ANSI_Y:
        return KeyCode::Y;
    case kVK_ANSI_Z:
        return KeyCode::Z;

    case kVK_ANSI_0:
        return KeyCode::Num0;
    case kVK_ANSI_1:
        return KeyCode::Num1;
    case kVK_ANSI_2:
        return KeyCode::Num2;
    case kVK_ANSI_3:
        return KeyCode::Num3;
    case kVK_ANSI_4:
        return KeyCode::Num4;
    case kVK_ANSI_5:
        return KeyCode::Num5;
    case kVK_ANSI_6:
        return KeyCode::Num6;
    case kVK_ANSI_7:
        return KeyCode::Num7;
    case kVK_ANSI_8:
        return KeyCode::Num8;
    case kVK_ANSI_9:
        return KeyCode::Num9;

    case kVK_F1:
        return KeyCode::F1;
    case kVK_F2:
        return KeyCode::F2;
    case kVK_F3:
        return KeyCode::F3;
    case kVK_F4:
        return KeyCode::F4;
    case kVK_F5:
        return KeyCode::F5;
    case kVK_F6:
        return KeyCode::F6;
    case kVK_F7:
        return KeyCode::F7;
    case kVK_F8:
        return KeyCode::F8;
    case kVK_F9:
        return KeyCode::F9;
    case kVK_F10:
        return KeyCode::F10;
    case kVK_F11:
        return KeyCode::F11;
    case kVK_F12:
        return KeyCode::F12;

    default:
        return KeyCode::Unknown;
    }
}

//------------------------------------------------------------------------------
//  Modifier conversion.
//------------------------------------------------------------------------------

static auto keyModifiersFromEvent(NSEvent* event) -> KeyModifiers {
    KeyModifiers modifiers = KeyModifiers::None;
    NSEventModifierFlags flags = event.modifierFlags;

    if ((flags & NSEventModifierFlagShift) != 0u) {
        modifiers = modifiers | KeyModifiers::Shift;
    }

    if ((flags & NSEventModifierFlagControl) != 0u) {
        modifiers = modifiers | KeyModifiers::Control;
    }

    if ((flags & NSEventModifierFlagOption) != 0u) {
        modifiers = modifiers | KeyModifiers::Alt;
    }

    if ((flags & NSEventModifierFlagCommand) != 0u) {
        modifiers = modifiers | KeyModifiers::Super;
    }

    return modifiers;
}

static auto mouseButtonFromEvent(NSEvent* event) -> MouseButton {
    switch (event.buttonNumber) {
    case 0:
        return MouseButton::Left;
    case 1:
        return MouseButton::Right;
    case 2:
        return MouseButton::Middle;
    default:
        return MouseButton::Other;
    }
}

} // namespace Grain

@interface GrainRootView : NSView <NSTextInputClient, GrainAccessibilityRoot>

- (instancetype)initWithFrame:(NSRect)frame grain_view:(Grain::View*)grain_view;

- (void)setEventHandler:(Grain::EventHandler)handler;
- (void)detachFromGrainView;
- (BOOL)flushGrainLayout;

@end

@implementation GrainRootView {
    Grain::View* grain_view_;
    Grain::EventHandler event_handler_;
    GrainAccessibilityElement* accessibility_root_element_;
}

- (instancetype)initWithFrame:(NSRect)frame grain_view:(Grain::View*)grain_view {
    self = [super initWithFrame:frame];

    if (self != nullptr) {
        grain_view_ = grain_view;
        self.wantsLayer = NO;
        accessibility_root_element_ = [[GrainAccessibilityElement alloc] initWithElement:grain_view_
                                                                                    root:self
                                                                                  parent:nil];
    }

    return self;
}

- (void)detachFromGrainView {
    if (!Grain::Platform::isMainThread()) {
        std::abort();
    }

    grain_view_ = nullptr;
    event_handler_ = {};
    [accessibility_root_element_ invalidate];
    [accessibility_root_element_ release];
    accessibility_root_element_ = nil;
}

- (void)dealloc {
    [self detachFromGrainView];
    [super dealloc];
}

- (BOOL)flushGrainLayout {
    if (grain_view_ == nullptr || !Grain::Platform::isMainThread()) {
        return NO;
    }

    try {
        grain_view_->updateLayoutIfNeeded();
        return YES;
    } catch (...) {
        return NO;
    }
}

- (NSArray*)accessibilityChildren {
    if (![self flushGrainLayout] || accessibility_root_element_ == nil) {
        return nil;
    }
    return [accessibility_root_element_ accessibilityRootChildren];
}

- (id)accessibilityFocusedUIElement {
    if (![self flushGrainLayout] || accessibility_root_element_ == nil) {
        return nil;
    }

    const auto* focused = grain_view_->focusedElement();
    return focused != nullptr ? [accessibility_root_element_ findElement:focused] : nil;
}

- (id)accessibilityActiveDescendant {
    if (![self flushGrainLayout] || accessibility_root_element_ == nil) {
        return nil;
    }

    try {
        const auto* active = grain_view_->accessibilityActiveDescendant();
        return active != nullptr ? [accessibility_root_element_ findElement:active] : nil;
    } catch (...) {
        return nil;
    }
}

- (NSArray*)accessibilitySelectedChildren {
    return accessibility_root_element_ != nil
               ? [accessibility_root_element_ accessibilitySelectedChildren]
               : nil;
}

- (id)accessibilityHitTest:(NSPoint)point {
    return [self flushGrainLayout] && accessibility_root_element_ != nil
               ? [accessibility_root_element_ accessibilityHitTest:point]
               : nil;
}

- (BOOL)isAccessibilityElement {
    return [self flushGrainLayout] && accessibility_root_element_ != nil &&
                   [accessibility_root_element_ isAccessibilityElement]
               ? YES
               : NO;
}

- (NSAccessibilityRole)accessibilityRole {
    return NSAccessibilityGroupRole;
}

- (NSRect)grainAccessibilityFrameForElement:(Grain::UIElement*)element {
    if (element == nullptr || ![self flushGrainLayout] || self.window == nil) {
        return NSZeroRect;
    }

    try {
        const Grain::Rectd rect = accessibilityRectToRoot(*element);
        if (!rect.isValid() || !std::isfinite(rect.x) || !std::isfinite(rect.y) ||
            !std::isfinite(rect.width) || !std::isfinite(rect.height)) {
            return NSZeroRect;
        }

        const NSRect view_rect = NSMakeRect(rect.x, rect.y, rect.width, rect.height);
        const NSRect window_rect = [self convertRect:view_rect toView:nil];
        return [self.window convertRectToScreen:window_rect];
    } catch (...) {
        return NSZeroRect;
    }
}

- (NSWindow*)grainAccessibilityWindow {
    return self.window;
}

- (void)setEventHandler:(Grain::EventHandler)handler {
    if (grain_view_ == nullptr && handler) {
        return;
    }
    event_handler_ = std::move(handler);
}

- (Grain::TextField*)activeTextField {
    if (grain_view_ == nullptr) {
        return nullptr;
    }

    auto* field = dynamic_cast<Grain::TextField*>(grain_view_->focusedElement());
    if (field == nullptr || !field->focused() || !field->enabled() || !field->editable()) {
        return nullptr;
    }

    return field;
}

- (Grain::TextInputRange)inputRangeFromNSRange:(NSRange)range {
    if (range.location == NSNotFound) {
        return {Grain::TextInputRange::npos, 0};
    }

    return {static_cast<std::size_t>(range.location), static_cast<std::size_t>(range.length)};
}

- (NSRange)nsRangeFromInputRange:(Grain::TextInputRange)range {
    if (range.location == Grain::TextInputRange::npos) {
        return NSMakeRange(NSNotFound, 0);
    }

    return NSMakeRange(static_cast<NSUInteger>(range.location),
                       static_cast<NSUInteger>(range.length));
}

- (std::string)stringFromInputID:(id)value {
    NSString* string = value;
    if ([value isKindOfClass:[NSAttributedString class]]) {
        string = [value string];
    }
    if (![string isKindOfClass:[NSString class]]) {
        return {};
    }

    NSData* data = [string dataUsingEncoding:NSUTF8StringEncoding];
    if (data == nil || data.length == 0) {
        return {};
    }

    return std::string(static_cast<const char*>(data.bytes), data.length);
}

- (BOOL)isFlipped {
    return YES;
}

- (void)drawRect:(NSRect)dirtyRect {
    if (grain_view_ == nullptr) {
        return;
    }

    CGContextRef context = [[NSGraphicsContext currentContext] CGContext];

    if (context == nullptr) {
        return;
    }

    CoreGraphicsDrawGuard draw_guard(context);
    Grain::CoreGraphicContext gc(context);

    Grain::Rectd dirty_rect = {dirtyRect.origin.x, dirtyRect.origin.y, dirtyRect.size.width,
                               dirtyRect.size.height};

    grain_view_->draw(gc, dirty_rect);
}

//------------------------------------------------------------------------------
//  Central mouse-event helper.
//------------------------------------------------------------------------------

- (void)emitMouseEvent:(NSEvent*)event
                  type:(Grain::EventType)type
                button:(Grain::MouseButton)button {
    if (grain_view_ == nullptr) {
        return;
    }

    Grain::Event grain_event;

    if (type == Grain::EventType::MouseButtonDown) {
        grain_event.mouse_click_count_ = static_cast<std::int32_t>(event.clickCount);
    }

    NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];

    grain_event.type_ = type;
    grain_event.mouse_pos_.x = point.x;
    grain_event.mouse_pos_.y = point.y;

    grain_event.mouse_delta_.x = event.deltaX;
    grain_event.mouse_delta_.y = event.deltaY;

    grain_event.mouse_button_ = button;
    grain_event.modifiers_ = Grain::keyModifiersFromEvent(event);

    if (event_handler_) {
        event_handler_(grain_event);
    }
}

//------------------------------------------------------------------------------
//  Mouse button events.
//------------------------------------------------------------------------------

- (void)mouseDown:(NSEvent*)event {
    if (auto* field = [self activeTextField]) {
        Grain::TextFieldInputClient client(*field);
        client.unmarkText();
    }

    [self emitMouseEvent:event
                    type:Grain::EventType::MouseButtonDown
                  button:Grain::MouseButton::Left];
}

- (void)mouseUp:(NSEvent*)event {
    [self emitMouseEvent:event
                    type:Grain::EventType::MouseButtonUp
                  button:Grain::MouseButton::Left];
}

- (void)rightMouseDown:(NSEvent*)event {
    [self emitMouseEvent:event
                    type:Grain::EventType::MouseButtonDown
                  button:Grain::MouseButton::Right];
}

- (void)rightMouseUp:(NSEvent*)event {
    [self emitMouseEvent:event
                    type:Grain::EventType::MouseButtonUp
                  button:Grain::MouseButton::Right];
}

- (void)otherMouseDown:(NSEvent*)event {
    [self emitMouseEvent:event
                    type:Grain::EventType::MouseButtonDown
                  button:Grain::mouseButtonFromEvent(event)];
}

- (void)otherMouseUp:(NSEvent*)event {
    [self emitMouseEvent:event
                    type:Grain::EventType::MouseButtonUp
                  button:Grain::mouseButtonFromEvent(event)];
}

//------------------------------------------------------------------------------
//  Mouse movement.
//------------------------------------------------------------------------------

- (void)mouseMoved:(NSEvent*)event {
    [self emitMouseEvent:event type:Grain::EventType::MouseMove button:Grain::MouseButton::None];
}

//------------------------------------------------------------------------------
//  Mouse dragging.
//------------------------------------------------------------------------------

- (void)mouseDragged:(NSEvent*)event {
    [self emitMouseEvent:event type:Grain::EventType::MouseMove button:Grain::MouseButton::Left];
}

- (void)rightMouseDragged:(NSEvent*)event {
    [self emitMouseEvent:event type:Grain::EventType::MouseMove button:Grain::MouseButton::Right];
}

- (void)otherMouseDragged:(NSEvent*)event {
    [self emitMouseEvent:event
                    type:Grain::EventType::MouseMove
                  button:Grain::mouseButtonFromEvent(event)];
}

//------------------------------------------------------------------------------
//  Mouse wheel
//------------------------------------------------------------------------------

- (void)scrollWheel:(NSEvent*)event {

    if (!event_handler_) {
        return;
    }

    Grain::Event grain_event;

    NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];

    grain_event.type_ = Grain::EventType::MouseWheel;
    grain_event.mouse_pos_ = {point.x, point.y};
    grain_event.mouse_wheel_ = {event.scrollingDeltaX, event.scrollingDeltaY};
    grain_event.mouse_wheel_is_precise_ = event.hasPreciseScrollingDeltas;
    grain_event.modifiers_ = Grain::keyModifiersFromEvent(event);

    event_handler_(grain_event);
}

//------------------------------------------------------------------------------
//  Keyboard.
//------------------------------------------------------------------------------

- (void)emitKeyEvent:(Grain::Event)grain_event {
    if (event_handler_) {
        event_handler_(grain_event);
    }
}

- (void)keyDown:(NSEvent*)event {
    if (grain_view_ == nullptr) {
        return;
    }

    if ([self activeTextField] != nullptr) {
        const NSEventModifierFlags flags = event.modifierFlags;
        const BOOL command_or_control =
            (flags & (NSEventModifierFlagCommand | NSEventModifierFlagControl)) != 0;
        const Grain::KeyCode key = Grain::keyCodeFromEvent(event);
        const BOOL option_editing_command =
            (flags & NSEventModifierFlagOption) != 0 &&
            (key == Grain::KeyCode::Left || key == Grain::KeyCode::Right ||
             key == Grain::KeyCode::Up || key == Grain::KeyCode::Down ||
             key == Grain::KeyCode::Home || key == Grain::KeyCode::End ||
             key == Grain::KeyCode::Backspace || key == Grain::KeyCode::Delete ||
             key == Grain::KeyCode::Enter || key == Grain::KeyCode::Tab);
        const BOOL has_marked_text = [self hasMarkedText];

        // Preserve Grain's existing command shortcuts and Option-key editing
        // commands. Dead keys, AltGr, and active compositions still go to IME.
        if (has_marked_text || (!command_or_control && !option_editing_command)) {
            auto* input_context = [self inputContext];
            if (input_context != nil && [input_context handleEvent:event]) {
                return;
            }
        }
    }

    Grain::Event grain_event;

    grain_event.type_ = Grain::EventType::KeyDown;
    grain_event.key_ = Grain::keyCodeFromEvent(event);
    grain_event.modifiers_ = Grain::keyModifiersFromEvent(event);
    grain_event.is_repeat_ = event.isARepeat;

    NSString* characters = event.characters;
    if (characters != nil) {
        grain_event.text_ = [characters UTF8String];
    } else {
        grain_event.text_ = "";
    }

    if (!grain_event.text_.empty()) {
        grain_event.character_ = grain_event.text_.codePointAt(0);
    }

    [self emitKeyEvent:grain_event];
}

- (void)keyUp:(NSEvent*)event {
    if (grain_view_ == nullptr) {
        return;
    }

    Grain::Event grain_event;
    grain_event.type_ = Grain::EventType::KeyUp;
    grain_event.key_ = Grain::keyCodeFromEvent(event);
    grain_event.modifiers_ = Grain::keyModifiersFromEvent(event);

    [self emitKeyEvent:grain_event];
}

- (void)flagsChanged:(NSEvent*)event {
    if (grain_view_ == nullptr) {
        return;
    }

    Grain::Event grain_event;
    grain_event.type_ = Grain::EventType::ModifiersChanged;
    grain_event.modifiers_ = Grain::keyModifiersFromEvent(event);

    [self emitKeyEvent:grain_event];
}

//------------------------------------------------------------------------------
//  NSTextInputClient.
//------------------------------------------------------------------------------

- (void)insertText:(id)value replacementRange:(NSRange)replacementRange {
    auto* field = [self activeTextField];
    if (field == nullptr) {
        return;
    }

    const std::string text = [self stringFromInputID:value];
    Grain::TextFieldInputClient client(*field);
    client.insertText(text, [self inputRangeFromNSRange:replacementRange]);
    [self setNeedsDisplay:YES];
}

- (void)setMarkedText:(id)value
        selectedRange:(NSRange)selectedRange
     replacementRange:(NSRange)replacementRange {
    auto* field = [self activeTextField];
    if (field == nullptr) {
        return;
    }

    const std::string text = [self stringFromInputID:value];
    Grain::TextFieldInputClient client(*field);
    client.setMarkedText(text, [self inputRangeFromNSRange:selectedRange],
                         [self inputRangeFromNSRange:replacementRange]);
    [self setNeedsDisplay:YES];
}

- (void)unmarkText {
    if (auto* field = [self activeTextField]) {
        Grain::TextFieldInputClient client(*field);
        client.unmarkText();
        [self setNeedsDisplay:YES];
    }
}

- (BOOL)hasMarkedText {
    if (auto* field = [self activeTextField]) {
        Grain::TextFieldInputClient client(*field);
        return client.hasMarkedText() ? YES : NO;
    }
    return NO;
}

- (NSRange)selectedRange {
    if (auto* field = [self activeTextField]) {
        Grain::TextFieldInputClient client(*field);
        return [self nsRangeFromInputRange:client.selectedRange()];
    }
    return NSMakeRange(0, 0);
}

- (NSRange)markedRange {
    if (auto* field = [self activeTextField]) {
        Grain::TextFieldInputClient client(*field);
        return [self nsRangeFromInputRange:client.markedRange()];
    }
    return NSMakeRange(NSNotFound, 0);
}

- (NSAttributedString*)attributedSubstringForProposedRange:(NSRange)range
                                               actualRange:(NSRangePointer)actualRange {
    auto* field = [self activeTextField];
    if (field == nullptr) {
        return nil;
    }

    Grain::TextFieldInputClient client(*field);
    Grain::TextInputRange actual;
    const auto substring = client.substringForRange([self inputRangeFromNSRange:range], &actual);

    if (actualRange != nullptr) {
        *actualRange = [self nsRangeFromInputRange:actual];
    }
    if (!substring.has_value()) {
        return nil;
    }

    NSString* string = [[[NSString alloc] initWithBytes:substring->data()
                                                 length:substring->size()
                                               encoding:NSUTF8StringEncoding] autorelease];
    if (string == nil) {
        return nil;
    }

    NSDictionary* attributes = @{
        NSFontAttributeName : [NSFont systemFontOfSize:15.0],
        NSForegroundColorAttributeName : [NSColor textColor]
    };
    return [[[NSAttributedString alloc] initWithString:string attributes:attributes] autorelease];
}

- (NSArray*)validAttributesForMarkedText {
    return @[ NSFontAttributeName, NSForegroundColorAttributeName, NSUnderlineStyleAttributeName ];
}

- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actualRange {
    auto* field = [self activeTextField];
    if (field == nullptr || self.window == nil) {
        return NSZeroRect;
    }

    Grain::TextFieldInputClient client(*field);
    Grain::TextInputRange actual;
    const Grain::Rectd rect = client.firstRectForRange([self inputRangeFromNSRange:range], &actual);

    if (actualRange != nullptr) {
        *actualRange = [self nsRangeFromInputRange:actual];
    }

    const NSRect view_rect = NSMakeRect(rect.x, rect.y, rect.width, rect.height);
    const NSRect window_rect = [self convertRect:view_rect toView:nil];
    return [self.window convertRectToScreen:window_rect];
}

- (NSUInteger)characterIndexForPoint:(NSPoint)point {
    auto* field = [self activeTextField];
    if (field == nullptr) {
        return NSNotFound;
    }

    const NSPoint view_point = [self convertPoint:point fromView:nil];
    Grain::TextFieldInputClient client(*field);
    const std::size_t index = client.characterIndexAtPoint({view_point.x, view_point.y});
    return index == Grain::TextInputRange::npos ? NSNotFound : static_cast<NSUInteger>(index);
}

- (void)doCommandBySelector:(SEL)selector {
    auto* field = [self activeTextField];
    if (field == nullptr) {
        return;
    }

    Grain::TextFieldInputClient client(*field);
    Grain::Event event;
    event.type_ = Grain::EventType::KeyDown;

    if (NSEvent* current_event = [NSApp currentEvent]) {
        event.modifiers_ = Grain::keyModifiersFromEvent(current_event);
    }

    if (selector == @selector(cancelOperation:) || selector == @selector(cancel:)) {
        if (client.hasMarkedText()) {
            client.cancelMarkedText();
            [self setNeedsDisplay:YES];
            return;
        }
        event.key_ = Grain::KeyCode::Escape;
    } else if (selector == @selector(insertNewline:) || selector == @selector
                                                            (insertNewlineIgnoringFieldEditor:)) {
        event.key_ = Grain::KeyCode::Enter;
    } else if (selector == @selector(deleteBackward:)) {
        event.key_ = Grain::KeyCode::Backspace;
    } else if (selector == @selector(deleteForward:)) {
        event.key_ = Grain::KeyCode::Delete;
    } else if (selector == @selector(copy:)) {
        event.key_ = Grain::KeyCode::C;
        event.modifiers_ = event.modifiers_ | Grain::KeyModifiers::Super;
    } else if (selector == @selector(cut:)) {
        event.key_ = Grain::KeyCode::X;
        event.modifiers_ = event.modifiers_ | Grain::KeyModifiers::Super;
    } else if (selector == @selector(paste:)) {
        event.key_ = Grain::KeyCode::V;
        event.modifiers_ = event.modifiers_ | Grain::KeyModifiers::Super;
    } else if (selector == @selector(selectAll:)) {
        event.key_ = Grain::KeyCode::A;
        event.modifiers_ = event.modifiers_ | Grain::KeyModifiers::Super;
    } else if (selector == @selector(undo:)) {
        event.key_ = Grain::KeyCode::Z;
        event.modifiers_ = event.modifiers_ | Grain::KeyModifiers::Super;
    } else if (selector == @selector(redo:)) {
        event.key_ = Grain::KeyCode::Z;
        event.modifiers_ =
            event.modifiers_ | Grain::KeyModifiers::Super | Grain::KeyModifiers::Shift;
    } else if (selector == @selector(moveLeft:)) {
        event.key_ = Grain::KeyCode::Left;
    } else if (selector == @selector(moveRight:)) {
        event.key_ = Grain::KeyCode::Right;
    } else if (selector == @selector(moveUp:)) {
        event.key_ = Grain::KeyCode::Up;
    } else if (selector == @selector(moveDown:)) {
        event.key_ = Grain::KeyCode::Down;
    } else if (selector == @selector(moveToBeginningOfLine:)) {
        event.key_ = Grain::KeyCode::Home;
    } else if (selector == @selector(moveToEndOfLine:)) {
        event.key_ = Grain::KeyCode::End;
    } else if (selector == @selector(insertTab:)) {
        event.key_ = Grain::KeyCode::Tab;
    } else {
        return;
    }

    [self emitKeyEvent:event];
}

//------------------------------------------------------------------------------
//  First responder.
//------------------------------------------------------------------------------

- (BOOL)resignFirstResponder {
    if (auto* field = [self activeTextField]) {
        Grain::TextFieldInputClient client(*field);
        client.unmarkText();
    }
    return [super resignFirstResponder];
}

- (BOOL)acceptsFirstResponder {
    return YES;
}

- (BOOL)acceptsFirstMouse:(NSEvent*)event {
    (void)event;
    return YES;
}

@end

namespace Grain {

NSView* createGrainRootView(View* grain_view) {
    if (!Grain::Platform::isMainThread()) {
        std::abort();
    }
    if (grain_view == nullptr) {
        return nil;
    }

    return [[GrainRootView alloc] initWithFrame:NSZeroRect grain_view:grain_view];
}

void detachGrainRootView(NSView* native_view) {
    if (native_view == nil) {
        return;
    }

    GrainRootView* view = static_cast<GrainRootView*>(native_view);
    [view detachFromGrainView];
}

void setGrainRootViewEventHandler(NSView* native_view, EventHandler handler) {
    if (!Grain::Platform::isMainThread()) {
        std::abort();
    }
    if (native_view == nil) {
        return;
    }

    GrainRootView* view = static_cast<GrainRootView*>(native_view);

    [view setEventHandler:std::move(handler)];
}

} // namespace Grain