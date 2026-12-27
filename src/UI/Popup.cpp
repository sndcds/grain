#include <grain/UI/Popup.hpp>

#include "PopupInteraction.hpp"

#include <grain/Platform/Window.hpp>
#include <grain/UI/View.hpp>

#include <grain/Platform/Platform.hpp>

#include <exception>
#include <utility>

namespace Grain {

namespace {

class DismissalDepthGuard {
  public:
    explicit DismissalDepthGuard(std::uint32_t& depth) : depth_(depth) {
        ++depth_;
    }

    ~DismissalDepthGuard() {
        --depth_;
    }

    DismissalDepthGuard(const DismissalDepthGuard&) = delete;
    auto operator=(const DismissalDepthGuard&) -> DismissalDepthGuard& = delete;

  private:
    std::uint32_t& depth_;
};

} // namespace

class Popup::Impl {
  public:
    Popup* owner_ = nullptr;
    Window* parent_ = nullptr;

    // Source style copied into the content View when applied.
    LayoutViewStyle content_style_;

    std::unique_ptr<View> content_;
    std::unique_ptr<Platform::Popup> platform_popup_;

    Rectd anchor_;
    Sized size_;
    PopupOptions options_;

    bool initialized_ = false;
    bool close_armed_ = false;
    bool closing_ = false;
    std::uint32_t dismissal_depth_ = 0;
    std::uint64_t generation_ = 0;
    std::uint64_t platform_generation_ = 0;

    Impl(Popup& owner, Window& parent, std::unique_ptr<View> content, const Rectd& anchor,
         const Sized& size, const PopupOptions& options, std::unique_ptr<Platform::Popup> backend)
        : owner_(&owner), parent_(&parent), content_(std::move(content)),
          platform_popup_(std::move(backend)), anchor_(anchor), size_(size), options_(options) {}

    ~Impl() {
        if (platform_popup_ != nullptr) {
            platform_popup_->setDismissalHandler({});
        }
        if (content_ && content_->platformView()) {
            content_->platformView()->setEventHandler({});
        }

        // Destroy the native popup before its content view.
        platform_popup_.reset();
    }

    [[nodiscard]] static auto isValidReason(PopupCloseReason reason) -> bool {
        switch (reason) {
        case PopupCloseReason::Programmatic:
        case PopupCloseReason::Escape:
        case PopupCloseReason::OutsideClick:
        case PopupCloseReason::Activation:
            return true;
        }
        return false;
    }

    void updateContentLayout() {
        if (content_ == nullptr) {
            return;
        }

        content_->performLayout(Rectd{0, 0, size_.width, size_.height});
        content_->requestRedraw();
    }

    void initialize() {
        if (initialized_ || parent_ == nullptr || content_ == nullptr ||
            platform_popup_ == nullptr) {
            return;
        }

        // The content View stores its own copy of the style.
        content_->setStyle(content_style_);

        // Calculate initial bounds before creating the native view.
        updateContentLayout();
        content_->attach();

        auto* platform_view = content_->platformView();
        if (platform_view == nullptr) {
            return;
        }

        platform_view->setEventHandler([this](const Event& event) { dispatchEvent(event); });
        platform_popup_->setDismissalHandler(
            [this](PopupCloseReason reason, std::uint64_t presentation_generation) {
                DismissalDepthGuard depth_guard{dismissal_depth_};
                platformDismissed(reason, presentation_generation);
            });

        initialized_ = true;
    }

    void dispatchEvent(const Event& event) {
        if (content_ == nullptr) {
            return;
        }

        switch (event.type_) {
        case EventType::MouseMove:
        case EventType::MouseButtonDown:
        case EventType::MouseButtonUp:
        case EventType::MouseWheel:
            content_->dispatchMouseEvent(event);
            break;

        case EventType::KeyDown:
        case EventType::KeyUp:
        case EventType::ModifiersChanged:
            content_->handleKeyEvent(event);
            break;

        default:
            content_->handleEvent(event);
            break;
        }
    }

    void show() {
        if (closing_) {
            return;
        }

        initialize();
        if (!initialized_) {
            return;
        }

        // Recalculate in case content changed while the popup was hidden.
        updateContentLayout();

        auto* parent_platform = parent_->platformWindow();
        auto* content_platform = content_->platformView();
        if (parent_platform == nullptr || content_platform == nullptr) {
            return;
        }

        const bool was_visible = platform_popup_->isVisible();
        std::exception_ptr error;
        try {
            PopupInteraction::show(*content_, *platform_popup_, *parent_platform, content_platform,
                                   anchor_, size_, options_);
        } catch (...) {
            error = std::current_exception();
        }

        // A backend can become visible and then throw. Finalize the portable
        // generation on both paths so the visible popup remains dismissible.
        try {
            if (!was_visible && platform_popup_->isVisible()) {
                // Query before publishing close state. If this fails, roll the
                // backend back to hidden rather than exposing an uncloseable
                // visible generation with no native presentation identity.
                const std::uint64_t presentation = platform_popup_->presentationGeneration();
                ++generation_;
                platform_generation_ = presentation;
                close_armed_ = true;
            }
        } catch (...) {
            if (error == nullptr) {
                error = std::current_exception();
            }
            if (!was_visible && platform_popup_->isVisible()) {
                try {
                    if (content_ != nullptr) {
                        PopupInteraction::hide(*content_, platform_popup_.get());
                    } else {
                        platform_popup_->hide();
                    }
                } catch (...) {
                    // Preserve the first show/generation error. Cleanup still
                    // ran, and a visible backend is armed for programmatic retry.
                }
                if (platform_popup_->isVisible()) {
                    ++generation_;
                    platform_generation_ = 0;
                    close_armed_ = true;
                }
            }
        }
        if (error != nullptr) {
            std::rethrow_exception(error);
        }
    }

    auto completeDismiss(PopupCloseReason reason, bool hide_platform) -> bool {
        DismissalDepthGuard depth_guard{dismissal_depth_};
        if (!isValidReason(reason) || !close_armed_ || closing_) {
            return false;
        }

        struct ClosingResetGuard {
            bool& closing;
            ~ClosingResetGuard() {
                closing = false;
            }
        } closing_reset{closing_};
        closing_ = true;
        std::exception_ptr error;
        try {
            if (content_ != nullptr) {
                PopupInteraction::hide(*content_, hide_platform ? platform_popup_.get() : nullptr);
            } else if (hide_platform && platform_popup_ != nullptr) {
                platform_popup_->hide();
            }
        } catch (...) {
            error = std::current_exception();
        }

        // A backend that failed to hide remains armed for a retry and must not
        // emit a misleading closed event. If visibility itself cannot be
        // determined, preserve the first error and leave the generation armed.
        bool visible = false;
        if (platform_popup_ != nullptr) {
            try {
                visible = platform_popup_->isVisible();
            } catch (...) {
                if (error == nullptr) {
                    error = std::current_exception();
                }
                std::rethrow_exception(error);
            }
        }
        if (visible) {
            closing_ = false;
            if (error != nullptr) {
                std::rethrow_exception(error);
            }
            return false;
        }

        const std::uint64_t event_generation = generation_;
        close_armed_ = false;
        platform_generation_ = 0;
        closing_ = false;

        try {
            owner_->closed.emit(PopupCloseEvent{reason, event_generation});
        } catch (...) {
            if (error == nullptr) {
                error = std::current_exception();
            }
        }
        if (error != nullptr) {
            std::rethrow_exception(error);
        }
        return true;
    }

    void platformDismissed(PopupCloseReason reason, std::uint64_t presentation_generation) {
        if (!close_armed_ || closing_ || platform_generation_ == 0 ||
            presentation_generation != platform_generation_) {
            return;
        }

        static_cast<void>(completeDismiss(reason, false));
    }
};

Popup::Popup(Window& parent, std::unique_ptr<View> content, const Rectd& anchor, const Sized& size,
             const PopupOptions& options)
    : Popup(parent, std::move(content), anchor, size, options, Platform::createPopup()) {}

Popup::Popup(Window& parent, std::unique_ptr<View> content, const Rectd& anchor, const Sized& size,
             const PopupOptions& options, std::unique_ptr<Platform::Popup> backend)
    : impl_(std::make_unique<Impl>(*this, parent, std::move(content), anchor, size, options,
                                   std::move(backend))) {}

Popup::~Popup() = default;

void Popup::show() {
    if (impl_) {
        impl_->show();
    }
}

void Popup::hide() {
    static_cast<void>(dismiss(PopupCloseReason::Programmatic));
}

auto Popup::dismiss(PopupCloseReason reason) -> bool {
    return impl_ != nullptr && impl_->completeDismiss(reason, true);
}

auto Popup::isSupported() const -> bool {
    return impl_ && impl_->platform_popup_;
}

auto Popup::generation() const noexcept -> std::uint64_t {
    return impl_ != nullptr ? impl_->generation_ : 0;
}

auto Popup::isDismissalActive() const noexcept -> bool {
    return impl_ != nullptr && impl_->dismissal_depth_ != 0;
}

void Popup::reposition(const Rectd& anchor) {
    if (!impl_) {
        return;
    }

    impl_->anchor_ = anchor;
    if (impl_->platform_popup_) {
        impl_->platform_popup_->reposition(anchor);
    }
}

void Popup::repositionInView(const View& coordinate_view, const Rectd& anchor) {
    reposition(coordinate_view.mapRectToRoot(anchor));
}

void Popup::resize(const Sized& size) {
    if (!impl_) {
        return;
    }

    impl_->size_ = size;
    if (impl_->initialized_) {
        impl_->updateContentLayout();
    }
    if (impl_->platform_popup_) {
        impl_->platform_popup_->resize(size);
    }
}

void Popup::setContentStyle(const LayoutViewStyle& style) {
    if (!impl_ || !impl_->content_) {
        return;
    }

    impl_->content_style_ = style;
    impl_->content_->setStyle(impl_->content_style_);
    if (impl_->initialized_) {
        impl_->updateContentLayout();
    }
}

auto Popup::isVisible() const -> bool {
    return impl_ && impl_->platform_popup_ && impl_->platform_popup_->isVisible();
}

auto Popup::contentView() -> View& {
    return *impl_->content_;
}

} // namespace Grain
