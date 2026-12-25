#pragma once

#include <grain/UI/View.hpp>

#include <limits>

namespace Grain::Testing {

enum class InvalidAnchorKind { NaN, Infinity, NegativeWidth, Overflow };

class InvalidAnchorView final : public View {
  public:
    explicit InvalidAnchorView(InvalidAnchorKind kind) : kind_(kind) {}

  protected:
    auto mapRectToParent(const Rectd& rect) const -> Rectd override {
        return invalidRect(rect);
    }

    auto mapRectFromParent(const Rectd& rect) const -> Rectd override {
        return invalidRect(rect);
    }

  private:
    InvalidAnchorKind kind_;

    [[nodiscard]] auto invalidRect(Rectd result) const -> Rectd {
        switch (kind_) {
        case InvalidAnchorKind::NaN:
            result.x = std::numeric_limits<double>::quiet_NaN();
            break;
        case InvalidAnchorKind::Infinity:
            result.x = std::numeric_limits<double>::infinity();
            break;
        case InvalidAnchorKind::NegativeWidth:
            result.width = -1.0;
            break;
        case InvalidAnchorKind::Overflow:
            result.x = std::numeric_limits<double>::max();
            result.width = std::numeric_limits<double>::max();
            break;
        }
        return result;
    }
};

} // namespace Grain::Testing
