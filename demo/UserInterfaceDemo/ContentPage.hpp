#pragma once

#include <grain/Color/Color.hpp>
#include <grain/UI/UIPalette.hpp>

#include <optional>
#include <string>
#include <vector>

namespace Grain {
class Component;
class View;
} // namespace Grain

namespace Grain::UserInterfaceDemo {

struct DemoStyles;

class ContentPage {
  public:
    ContentPage(std::string title, std::string description);
    virtual ~ContentPage() = default;

    ContentPage(const ContentPage&) = delete;
    auto operator=(const ContentPage&) -> ContentPage& = delete;

    void build(View& parent, const DemoStyles& styles);

    // The shell calls this before destroying the page's widgets and keeps the
    // page object alive until that hierarchy teardown has completed.
    virtual void prepareForDestruction();

  protected:
    virtual void buildBody(View& parent, const DemoStyles& styles) = 0;

    // Background for this page's body view. Defaults to the App palette
    // background; pages may override the hook, but the palette remains the
    // source for the default color.
    virtual auto pageBackground(const UIPalette& palette) const -> std::optional<Color> {
        return palette.background;
    }

    void addCommonStateControls(View& parent, const DemoStyles& styles, Component& target);
    void addCommonStateControls(
        View& parent,
        const DemoStyles& styles,
        const std::vector<Component*>& targets
    );

  private:
    std::string title_;
    std::string description_;
};

} // namespace Grain::UserInterfaceDemo
