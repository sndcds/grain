
#pragma once

#include <grain/Color/Color.hpp>
#include <grain/UI/Component.hpp>

#include <string>

namespace Grain {

class Label : public Component {
  public:
    explicit Label(std::string text = {});

    void draw(GraphicContext& gc, const Rectd& dirty_rect) override;

    void layoutSizing() override;

    void setText(std::string text);
    [[nodiscard]] auto text() const noexcept -> const std::string&;

    void setTextColor(const Color& color);
    [[nodiscard]] auto textColor() const noexcept -> const Color&;

  private:
    std::string text_;
    Color text_color_ = Color::black();
};

} // namespace Grain
