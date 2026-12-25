#pragma once

#include <grain/Geometry/Rect.hpp>
#include <grain/Geometry/Size.hpp>
#include <grain/Platform/Popup.hpp>

namespace Grain {

class View;

namespace Platform {
class Popup;
class View;
class Window;
} // namespace Platform

// Internal coordination between a Grain content View and its platform popup.
// Keeping this separate allows the focus contract to be tested with fake
// platform objects without creating native windows.
class PopupInteraction {
  public:
    static void show(View& content, Platform::Popup& popup, Platform::Window& parent,
                     Platform::View* platform_content, const Rectd& anchor, const Sized& size,
                     const PopupOptions& options);

    static void hide(View& content, Platform::Popup* popup);
};

} // namespace Grain
