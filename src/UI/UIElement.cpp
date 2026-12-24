#include <grain/UI/UIElement.hpp>

#include <grain/UI/View.hpp>

namespace Grain {

auto UIElement::parentView() noexcept -> View* {
    auto* parent = parent_;
    return parent != nullptr ? parent->asView() : nullptr;
}

auto UIElement::parentView() const noexcept -> const View* {
    const auto* parent = parent_;
    return parent != nullptr ? parent->asView() : nullptr;
}

} // namespace Grain
