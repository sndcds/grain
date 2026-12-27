
#pragma once

#include <grain/Events/Emitter.hpp>
#include <grain/Geometry/Rect.hpp>
#include <grain/Geometry/Size.hpp>
#include <grain/Platform/Popup.hpp>
#include <grain/UI/LayoutStyle.hpp>

#include <cstdint>
#include <memory>

namespace Grain {

class Window;
class View;

namespace Platform {
class Popup;
}

struct PopupCloseEvent {
    PopupCloseReason reason = PopupCloseReason::Programmatic;
    std::uint64_t generation = 0;
};

//------------------------------------------------------------------------------
//  A Popup is associated with an existing Window.
//
//  The parent Window must outlive the Popup. Destroy the Popup before
//  destroying its parent Window.
//------------------------------------------------------------------------------
class Popup {
  public:
    Popup(Window& parent, std::unique_ptr<View> content, const Rectd& anchor, const Sized& size,
          const PopupOptions& options = {});

    // Custom-backend seam. The backend is owned and destroyed before content.
    Popup(Window& parent, std::unique_ptr<View> content, const Rectd& anchor, const Sized& size,
          const PopupOptions& options, std::unique_ptr<Platform::Popup> backend);

    Popup(const Popup&) = delete;
    auto operator=(const Popup&) -> Popup& = delete;

    Popup(Popup&&) = delete;
    auto operator=(Popup&&) -> Popup& = delete;

    ~Popup();

    // Showing an unsupported popup is a no-op. Use isSupported() when the
    // caller needs to provide an in-window fallback.
    void show();
    void hide();

    // First close wins for the current show generation. Duplicate/stale closes
    // return false. hide() forwards to dismiss(Programmatic). If the backend
    // remains visible or its visibility cannot be determined, the generation
    // stays armed, no closed event is emitted, and the first error is rethrown.
    auto dismiss(PopupCloseReason reason) -> bool;

    [[nodiscard]] auto isSupported() const -> bool;
    [[nodiscard]] auto generation() const noexcept -> std::uint64_t;
    // True through programmatic/native dismissal, focus and interaction cleanup,
    // closed emission, and finalization. Owners must also wait for a native
    // backend handler to return before destroying the popup.
    [[nodiscard]] auto isDismissalActive() const noexcept -> bool;

    void reposition(const Rectd& anchor);
    // The rectangle is expressed in coordinate_view's content coordinates and
    // mapped once to root/window-content coordinates. Legacy reposition() is unchanged.
    void repositionInView(const View& coordinate_view, const Rectd& anchor);
    void resize(const Sized& size);

    void setContentStyle(const LayoutViewStyle& style);

    [[nodiscard]] auto isVisible() const -> bool;

    [[nodiscard]] auto contentView() -> View&;

    Grain::Events::Emitter<PopupCloseEvent> closed;

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace Grain
