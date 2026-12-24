
#pragma once

#include "DemoMode.hpp"

#include <grain/Math/Vec3.hpp>
#include <grain/Text/Font.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace Grain {

class ObjMode : public DemoMode {
  public:
    ObjMode();

    explicit ObjMode(const std::filesystem::path& file_path);

    [[nodiscard]] auto contentSize() const -> Sized override;

    void draw(GraphicContext& gc, const Rectd& dirty_rect, const Sized& size) override;

    auto onMouseEvent(const Event& event) -> bool override;

    auto loadFile(const std::filesystem::path& file_path) -> bool;

    [[nodiscard]] auto errorMessage() const -> const std::string& {
        return error_message_;
    }

  private:
    void onInteractionCancelled() override;

    struct Edge {
        uint32_t a = 0;
        uint32_t b = 0;

        auto operator==(const Edge&) const -> bool = default;
    };

    auto parseFile(const std::filesystem::path& file_path) -> bool;

    void calculateBounds();
    void drawModel(GraphicContext& gc, const Sized& size);

    [[nodiscard]] auto projectVertex(const Vec3d& vertex, const Sized& size) const -> Vec2d;

    std::vector<Vec3d> vertices_;
    std::vector<Edge> edges_;

    Vec3d center_{};
    double model_radius_ = 1.0;

    double rotation_x_ = -0.35;
    double rotation_y_ = 0.55;

    bool dragging_ = false;

    Font font_;
    std::string file_name_;
    std::string error_message_;
};

} // namespace Grain
