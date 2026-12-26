#pragma once

#include "DemoStyles.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Grain {
class App;
class Button;
class View;
class Window;
} // namespace Grain

namespace Grain::UserInterfaceDemo {

class ContentPage;

class Demo {
  public:
    explicit Demo(App& app);
    ~Demo();

    Demo(const Demo&) = delete;
    auto operator=(const Demo&) -> Demo& = delete;

    [[nodiscard]] auto valid() const noexcept -> bool {
        return window_ != nullptr && close_control_disabled_;
    }

  private:
    using PageFactory = std::function<std::unique_ptr<ContentPage>()>;

    struct PageDefinition {
        std::string title;
        PageFactory factory;
    };

    void addPage(const std::string& title, PageFactory factory);
    void showPage(std::size_t index);

    App* app_ = nullptr;
    DemoStyles styles_;
    Window* window_ = nullptr;
    View* sidebar_ = nullptr;
    View* content_ = nullptr;
    bool close_control_disabled_ = false;
    std::vector<PageDefinition> pages_;
    std::vector<Button*> sidebar_buttons_;
    std::unique_ptr<ContentPage> current_page_;
    std::optional<std::size_t> current_page_index_;
};

} // namespace Grain::UserInterfaceDemo
