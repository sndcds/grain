#pragma once

#include <grain/Events/Emitter.hpp>
#include <grain/Geometry/Rect.hpp>
#include <grain/Input/Event.hpp>
#include <grain/UI/Theme.hpp>
#include <grain/UI/UIPalette.hpp>

#include <optional>

#include <sigslot/signal.hpp>

#include <memory>

namespace Grain {

//------------------------------------------------------------------------------
//  Forward declarations.
//------------------------------------------------------------------------------

class App;
class View;

namespace Platform {
class Window;
class Popup;
} // namespace Platform

//-----------------------------------------------------------------------------
//  Grain::Window
//
//  The portable public/window abstraction.
//------------------------------------------------------------------------------

class Window : public sigslot::observer_st {
  public:
    Window(const Window&) = delete;
    auto operator=(const Window&) -> Window& = delete;
    Window(Window&&) = delete;
    auto operator=(Window&&) -> Window& = delete;

    ~Window() override;

    [[nodiscard]] auto id() const -> uint64_t;

    [[nodiscard]] auto rootView() -> View&;
    [[nodiscard]] auto rootView() const -> const View&;

    [[nodiscard]] auto contentBounds() const -> Rectd;

    // Optional window palette override. Ignored while the App palette is
    // authoritative: effectivePalette() returns the App palette only.
    [[nodiscard]] auto paletteOverride() const -> std::optional<UIPalette>;
    void setPaletteOverride(std::optional<UIPalette> palette);
    [[nodiscard]] auto effectivePalette() const -> UIPalette;
    void notifyPaletteChanged();
    void notifyThemeChanged();

    // Window-level theme scope: merged over the App theme and applied to the
    // root view and its whole subtree. Other windows keep the App theme.
    [[nodiscard]] auto themeOverride() const -> std::optional<Theme>;
    void setThemeOverride(std::optional<Theme> theme);

    void show();
    void requestRedraw();

    // Configures the native close button and close-request policy together.
    // Returns false without changing state when the backend lacks support.
    [[nodiscard]] auto setCloseEnabled(bool enabled) -> bool;
    [[nodiscard]] auto closeEnabled() const -> bool;

    void setRootView(std::unique_ptr<View> view);
    virtual void handleEvent(const Event& event);

    void updateLayout();

    Grain::Events::Emitter<> closing;
    Grain::Events::Emitter<int32_t, int32_t> resized;

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;

    explicit Window(std::unique_ptr<Impl> impl);

    static auto create(uint64_t id, std::unique_ptr<Platform::Window> platformWindow)
        -> std::unique_ptr<Window>;

    [[nodiscard]] auto platformWindow() -> Platform::Window*;

    friend class App;
    friend class Popup;
};

} // namespace Grain
