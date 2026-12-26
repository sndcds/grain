#import <AppKit/AppKit.h>

#include "CocoaApp.hpp"
#include "CocoaWindow.hpp"
#include "CocoaView.hpp"

#include <memory>
#include <string_view>
#include <iostream>


namespace Grain::Platform {

class CocoaApp::Impl {
public:
    NSApplication* application = nil;
};


CocoaApp::CocoaApp()
    : impl_(std::make_unique<Impl>())
{
    impl_->application =
        [NSApplication sharedApplication];

    [impl_->application
        setActivationPolicy:
            NSApplicationActivationPolicyRegular];
}


CocoaApp::~CocoaApp() = default;


bool CocoaApp::setIcon(const std::string& path) {
    NSString* filePath = [NSString stringWithUTF8String:path.c_str()];

    NSImage* image = [[NSImage alloc] initWithContentsOfFile:filePath];
    if (image == nil) {
        return false;
    }

    [NSApplication sharedApplication].applicationIconImage = image;

    return true;
}


std::unique_ptr<Window> CocoaApp::addWindow(
    uint64_t id,
    std::string_view title,
    const Recti& rect
) {
    return std::make_unique<CocoaWindow>(
        id,
        title,
        rect,
        [this](const Event& event) {
            emitEvent(event);
        }
    );
}


void CocoaApp::run() {
    if (impl_->application == nil) {
        return;
    }

    [impl_->application
        activateIgnoringOtherApps:YES];

    [impl_->application run];
}

void CocoaApp::quit() {
    if (impl_->application == nil) {
        return;
    }

    // Return through App::run() so automatic C++ owners can finish their normal
    // teardown before main() exits. terminate: can exit from inside the callback
    // and bypass those owners' destructors.
    [impl_->application stop:nil];
}

auto createApp() -> std::unique_ptr<App> {
    return std::make_unique<CocoaApp>();
}

    auto CocoaApp::setClipboardText(std::string_view text) -> bool {
    NSString* value = [[NSString alloc]
        initWithBytes:text.data()
        length:text.size()
        encoding:NSUTF8StringEncoding];

    if (value == nil) {
        return false;
    }

    NSPasteboard* pasteboard = [NSPasteboard generalPasteboard];

    [pasteboard clearContents];

    return [pasteboard setString:value
                         forType:NSPasteboardTypeString];
}


auto CocoaApp::clipboardText() const
    -> std::optional<std::string> {

    NSPasteboard* pasteboard = [NSPasteboard generalPasteboard];

    NSString* value =
        [pasteboard stringForType:NSPasteboardTypeString];

    if (value == nil) {
        return std::nullopt;
    }

    const char* utf8 = [value UTF8String];

    if (utf8 == nullptr) {
        return std::nullopt;
    }

    return std::string(utf8);
}

} // namespace Grain::Platform