#pragma once

#include <grain/UI/View.hpp>

#include "DemoMode.hpp"

#include <memory>

namespace Grain {

class DemoContentView : public View {
public:
    void setMode(std::unique_ptr<DemoMode> mode);

    [[nodiscard]]
    auto contentSize() const -> Sized;

    void drawContent(
        GraphicContext& gc,
        const Rectd& dirty_rect
    ) override;

    void onMouseEvent(const Event& event) override;

private:
    std::unique_ptr<DemoMode> mode_;
};

} // namespace Grain
