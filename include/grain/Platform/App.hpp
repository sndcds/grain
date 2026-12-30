#pragma once

#include <grain/Input/Event.hpp>
#include <grain/Input/Input.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/Geometry/Rect.hpp>
#include <grain/Events/Emitter.hpp>
#include <grain/UI/Theme.hpp>
#include <grain/UI/UIPalette.hpp>

#include <sigslot/signal.hpp>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace Grain {

class App : public sigslot::observer_st {
public:
    static auto instance() -> App&;

    App(const App&) = delete;
    auto operator = (const App&) -> App& = delete;

    App(App&&) = delete;
    auto operator = (App&&) -> App& = delete;

    auto setIcon(const std::string& path) -> bool;

    // Global palette. This is authoritative: Window/View/Component overrides
    // are ignored, and changes propagate to every window subtree.
    [[nodiscard]] auto palette() const -> UIPalette;
    void setPalette(const UIPalette& palette);
    Grain::Events::Emitter<> paletteChanged;

    // Root theme scope. App theme is the global default for windows/views.
    [[nodiscard]] auto theme() const -> std::shared_ptr<const Theme>;
    void setTheme(std::shared_ptr<const Theme> theme);
    template <typename F>
    void configure(F&& fn) {
        auto next = *theme();
        fn(next);
        setTheme(makeSharedTheme(std::move(next)));
    }
    Grain::Events::Emitter<> themeChanged;

    // Global focus border line width for UI focus indicators.
    [[nodiscard]] auto focusBorderWidth() const -> double;

    // Resolved App background color: App palette -> default palette -> fallback.
    [[nodiscard]] static auto backgroundColor() -> Color;

    //--------------------------------------------------------------------------
    //  Clipboard
    //--------------------------------------------------------------------------

    auto setClipboardText(std::string_view text) -> bool;

    [[nodiscard]]
    auto clipboardText() const -> std::optional<std::string>;

    //--------------------------------------------------------------------------
    //  Emitters
    //--------------------------------------------------------------------------

    Grain::Events::Emitter<> started;
    Grain::Events::Emitter<> stopping;

    //--------------------------------------------------------------------------
    //  Window
    //--------------------------------------------------------------------------

    auto addWindow(
        std::string tag,
        std::string_view title,
        const Recti& rect
    ) -> Window*;

    auto getWindow(std::string_view tag) -> Window*;
    auto getWindow(std::string_view tag) const -> const Window*;

    auto getWindowById(uint64_t id) -> Window*;


    //--------------------------------------------------------------------------
    //  Input
    //--------------------------------------------------------------------------

    [[nodiscard]] auto input() -> Input&;
    [[nodiscard]] auto input() const -> const Input&;


    //--------------------------------------------------------------------------
    //  Run
    //--------------------------------------------------------------------------

    void run();
    void quit();

private:
    App();
    ~App() override = default;

    void processEvent(const Event& event);

    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace Grain