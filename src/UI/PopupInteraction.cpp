#include "PopupInteraction.hpp"

#include <grain/Platform/Platform.hpp>
#include <grain/UI/View.hpp>

#include <exception>

namespace Grain {

void PopupInteraction::show(View& content, Platform::Popup& popup, Platform::Window& parent,
                            Platform::View* platform_content, const Rectd& anchor,
                            const Sized& size, const PopupOptions& options) {
    content.updateFocusedElement(nullptr);
    content.cancelAllInteractions();

    if (options.accepts_keyboard_focus) {
        content.focusNextElement();
    }

    popup.show(parent, platform_content, anchor, size, options);
}

void PopupInteraction::hide(View& content, Platform::Popup* popup) {
    std::exception_ptr error;
    const auto capture_error = [&error] {
        if (error == nullptr) {
            error = std::current_exception();
        }
    };

    if (popup != nullptr) {
        try {
            popup->hide();
        } catch (...) {
            capture_error();
        }
    }
    try {
        content.updateFocusedElement(nullptr);
    } catch (...) {
        capture_error();
    }
    try {
        content.cancelAllInteractions();
    } catch (...) {
        capture_error();
    }

    if (error != nullptr) {
        std::rethrow_exception(error);
    }
}

} // namespace Grain
