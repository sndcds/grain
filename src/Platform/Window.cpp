#include <grain/Platform/Window.hpp>
#include <grain/Platform/App.hpp>
#include <grain/UI/View.hpp>

#include "../../include/grain/Platform/Platform.hpp"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <utility>

namespace Grain {

class Window::Impl {
  public:
    uint64_t id_;

    std::unique_ptr<Platform::Window> platform_window_;
    std::unique_ptr<View> root_view_;
    std::optional<UIPalette> palette_override_;
    std::optional<Theme> theme_override_;

    explicit Impl(uint64_t id, std::unique_ptr<Platform::Window> platform_window)
        : id_(id), platform_window_(std::move(platform_window)) {}
};

Window::Window(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

Window::~Window() {
    if (!Platform::isMainThread()) {
        std::abort();
    }
    if (impl_ != nullptr && impl_->root_view_ != nullptr) {
        impl_->root_view_->host_window_ = nullptr;
        impl_->root_view_->prepareForDestructionFromDestructor();
    }
}

auto Window::id() const -> uint64_t {
    return impl_->id_;
}

auto Window::rootView() -> View& {
    return *impl_->root_view_;
}

auto Window::rootView() const -> const View& {
    return *impl_->root_view_;
}

auto Window::platformWindow() -> Platform::Window* {
    if (impl_ == nullptr) {
        return nullptr;
    }

    return impl_->platform_window_.get();
}

auto Window::contentBounds() const -> Rectd {
    if (impl_ == nullptr || impl_->platform_window_ == nullptr) {
        return {};
    }

    return impl_->platform_window_->contentBounds();
}

auto Window::paletteOverride() const -> std::optional<UIPalette> {
    return impl_ != nullptr ? impl_->palette_override_ : std::nullopt;
}

void Window::setPaletteOverride(std::optional<UIPalette> palette) {
    if (impl_ == nullptr || impl_->palette_override_ == palette) {
        return;
    }
    impl_->palette_override_ = std::move(palette);
    notifyPaletteChanged();
}

auto Window::effectivePalette() const -> UIPalette {
    // App palette is authoritative; window-level overrides are ignored.
    return App::instance().palette();
}

void Window::notifyPaletteChanged() {
    if (impl_ == nullptr || impl_->root_view_ == nullptr) {
        return;
    }
    impl_->root_view_->notifyPaletteChanged();
    requestRedraw();
}

void Window::notifyThemeChanged() {
    if (impl_ == nullptr || impl_->root_view_ == nullptr) {
        return;
    }
    impl_->root_view_->notifyThemeChanged();
    requestRedraw();
}

auto Window::themeOverride() const -> std::optional<Theme> {
    return impl_ != nullptr ? impl_->theme_override_ : std::nullopt;
}

void Window::setThemeOverride(std::optional<Theme> theme) {
    if (impl_ == nullptr || impl_->theme_override_ == theme) {
        return;
    }
    impl_->theme_override_ = std::move(theme);
    if (impl_->root_view_ != nullptr) {
        impl_->root_view_->setThemeOverride(impl_->theme_override_);
    }
    notifyThemeChanged();
}

void Window::show() {
    if (impl_ == nullptr || impl_->platform_window_ == nullptr) {
        return;
    }

    impl_->platform_window_->show();
}

void Window::requestRedraw() {
    if (impl_ == nullptr || impl_->platform_window_ == nullptr) {
        return;
    }

    impl_->platform_window_->requestRedraw();
}

auto Window::setCloseEnabled(bool enabled) -> bool {
    if (impl_ == nullptr || impl_->platform_window_ == nullptr) {
        return false;
    }

    return impl_->platform_window_->setCloseEnabled(enabled);
}

auto Window::closeEnabled() const -> bool {
    if (impl_ == nullptr || impl_->platform_window_ == nullptr) {
        return false;
    }

    return impl_->platform_window_->closeEnabled();
}

void Window::setRootView(std::unique_ptr<View> view) {
    if (impl_ == nullptr || impl_->platform_window_ == nullptr) {
        return;
    }
    if (!Platform::isMainThread()) {
        std::abort();
    }

    if (impl_->root_view_ != nullptr) {
        impl_->root_view_->prepareForDestruction();
        impl_->root_view_->host_window_ = nullptr;
    }
    impl_->root_view_ = std::move(view);
    if (impl_->root_view_ != nullptr) {
        impl_->root_view_->host_window_ = this;
    }

    if (impl_->root_view_ == nullptr) {
        impl_->platform_window_->setRootView(nullptr);
        return;
    }

    impl_->root_view_->attach();
    if (impl_->theme_override_.has_value()) {
        impl_->root_view_->setThemeOverride(impl_->theme_override_);
    }

    impl_->platform_window_->setRootView(impl_->root_view_->platformView());
}

void Window::handleEvent(const Event& event) {

    if (impl_ == nullptr || impl_->root_view_ == nullptr) {
        return;
    }

    switch (event.type_) {

    case EventType::WindowWillClose: {
        closing.emit();
        break;
    }

    case EventType::WindowResize: {
        resized.emit(contentBounds().width, contentBounds().height);
        updateLayout();
        break;
    }

    case EventType::MouseMove:
    case EventType::MouseButtonDown:
    case EventType::MouseButtonUp:
    case EventType::MouseWheel: {
        impl_->root_view_->dispatchMouseEvent(event);
        break;
    }

    case EventType::KeyDown:
    case EventType::KeyUp:
    case EventType::ModifiersChanged: {
        impl_->root_view_->handleKeyEvent(event);
        break;
    }

    default: {
        impl_->root_view_->handleEvent(event);
        break;
    }
    }
}

auto Window::create(
    uint64_t id,
    std::unique_ptr<Platform::Window> platform_window
) -> std::unique_ptr<Window>
{
    if (!platform_window) {
        return nullptr;
    }

    auto impl = std::make_unique<Impl>(id, std::move(platform_window));
    auto window = std::unique_ptr<Window>(new Window(std::move(impl)));
    // Window* window_ptr = window.get();

    auto view = std::make_unique<View>();
    if (view) {
        auto style = view->style();
        style.background = Grain::App::backgroundColor();
        view->setStyle(style);
    }

    window->setRootView(std::move(view));
    return window;
}

void Window::updateLayout() {
    auto& root = rootView();

    root.performLayout(contentBounds());
    root.requestRedraw();
}

} // namespace Grain
