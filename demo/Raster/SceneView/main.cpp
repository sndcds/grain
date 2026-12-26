#include <Grain.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <numbers>
#include <utility>
#include <vector>

using namespace Grain;

namespace {

void setGrow(LayoutSizingAxis& axis) {
    axis.type = LayoutSizingType::Grow;
    axis.value = 1.0;
}

void setFixed(LayoutSizingAxis& axis, double value) {
    axis.type = LayoutSizingType::Fixed;
    axis.value = value;
    axis.min_value = value;
    axis.max_value = value;
}

auto makeCube() -> std::shared_ptr<const Raster::Mesh> {
    std::vector<Vec3f> positions;
    std::vector<Vec3f> normals;
    std::vector<std::uint32_t> indices;

    const auto add_face = [&](const Vec3f& normal, const std::array<Vec3f, 4>& corners) {
        const auto base = static_cast<std::uint32_t>(positions.size());
        for (const Vec3f& corner : corners) {
            positions.push_back(corner);
            normals.push_back(normal);
        }
        indices.insert(indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    };

    add_face(
        {0.0F, 0.0F, -1.0F},
        {{{-0.5F, -0.5F, -0.5F}, {-0.5F, 0.5F, -0.5F}, {0.5F, 0.5F, -0.5F}, {0.5F, -0.5F, -0.5F}}}
    );
    add_face(
        {0.0F, 0.0F, 1.0F},
        {{{-0.5F, -0.5F, 0.5F}, {0.5F, -0.5F, 0.5F}, {0.5F, 0.5F, 0.5F}, {-0.5F, 0.5F, 0.5F}}}
    );
    add_face(
        {-1.0F, 0.0F, 0.0F},
        {{{-0.5F, -0.5F, -0.5F}, {-0.5F, -0.5F, 0.5F}, {-0.5F, 0.5F, 0.5F}, {-0.5F, 0.5F, -0.5F}}}
    );
    add_face(
        {1.0F, 0.0F, 0.0F},
        {{{0.5F, -0.5F, -0.5F}, {0.5F, 0.5F, -0.5F}, {0.5F, 0.5F, 0.5F}, {0.5F, -0.5F, 0.5F}}}
    );
    add_face(
        {0.0F, -1.0F, 0.0F},
        {{{-0.5F, -0.5F, -0.5F}, {0.5F, -0.5F, -0.5F}, {0.5F, -0.5F, 0.5F}, {-0.5F, -0.5F, 0.5F}}}
    );
    add_face(
        {0.0F, 1.0F, 0.0F},
        {{{-0.5F, 0.5F, -0.5F}, {-0.5F, 0.5F, 0.5F}, {0.5F, 0.5F, 0.5F}, {0.5F, 0.5F, -0.5F}}}
    );

    return std::make_shared<Raster::Mesh>(
        std::move(positions),
        std::move(indices),
        std::move(normals)
    );
}

auto makeScene() -> Raster::Scene {
    const auto cube = makeCube();
    Raster::Scene scene;

    Raster::MeshInstance first;
    first.mesh = cube;
    first.model = Mat4f::translation(Vec3f{-0.7F, 0.0F, 0.0F}) * Mat4f::rotationYDegrees(25.0F)
        * Mat4f::rotationXDegrees(-10.0F);
    first.baseColor = {0.95F, 0.35F, 0.12F, 1.0F};
    scene.add(first);

    Raster::MeshInstance second;
    second.mesh = cube;
    second.model = Mat4f::translation(Vec3f{0.75F, 0.15F, 0.4F}) * Mat4f::rotationYDegrees(-35.0F)
        * Mat4f::rotationXDegrees(20.0F) * Mat4f::scaling(0.75F);
    second.baseColor = {0.12F, 0.45F, 0.95F, 1.0F};
    scene.add(std::move(second));

    return scene;
}

class OrbitSceneView final : public Raster::SceneView {
  public:
    OrbitSceneView() {
        updateCamera();
    }

    auto onMouseEvent(const Event& event) -> bool override {
        switch (event.type_) {
        case EventType::MouseButtonDown:
            if (event.mouse_button_ != MouseButton::Left) {
                return false;
            }
            dragging_ = true;
            last_mouse_pos_ = event.mouse_pos_;
            return true;

        case EventType::MouseMove: {
            if (!dragging_) {
                return false;
            }
            const Vec2d delta = event.mouse_pos_ - last_mouse_pos_;
            last_mouse_pos_ = event.mouse_pos_;
            yaw_ += static_cast<float>(delta.x) * 0.01F;
            pitch_ = std::clamp(pitch_ + static_cast<float>(delta.y) * 0.01F, -1.45F, 1.45F);
            updateCamera();
            return true;
        }

        case EventType::MouseButtonUp:
            if (event.mouse_button_ == MouseButton::Left && dragging_) {
                dragging_ = false;
                return true;
            }
            return false;

        default:
            return false;
        }
    }

  protected:
    void onInteractionCancelled() override {
        dragging_ = false;
    }

  private:
    void updateCamera() {
        Raster::Camera camera;
        const float cos_pitch = std::cos(pitch_);
        camera.eye
            = {distance_ * std::sin(yaw_) * cos_pitch,
               distance_ * std::sin(pitch_),
               -distance_ * std::cos(yaw_) * cos_pitch};
        camera.target = {0.0F, 0.0F, 0.0F};
        camera.up = {0.0F, 1.0F, 0.0F};
        camera.verticalFov = std::numbers::pi_v<float> / 3.0F;
        camera.nearPlane = 0.01F;
        camera.farPlane = 100.0F;
        setCamera(camera);
    }

    bool dragging_ = false;
    Vec2d last_mouse_pos_{};
    float yaw_ = 0.35F;
    float pitch_ = 0.2F;
    float distance_ = 4.0F;
};

} // namespace

int main() {
    auto& app = App::instance();
    auto* window
        = app.addWindow("scene_view_demo", "Grain Raster SceneView Demo", {0, 0, 1000, 720});
    if (window == nullptr) {
        return 1;
    }

    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.padding = {16.0, 16.0, 16.0, 16.0};
    root_style.element.child_gap = 12.0;
    setGrow(root_style.element.sizing.width);
    setGrow(root_style.element.sizing.height);
    window->rootView().setStyle(root_style);

    LayoutComponentStyle label_style;
    setGrow(label_style.element.sizing.width);
    setFixed(label_style.element.sizing.height, 24.0);
    window->rootView()
        .addChild<Label>(
            "Drag to orbit two cubes sharing one indexed mesh. Metal is used on macOS."
        )
        .setStyle(label_style);

    LayoutViewStyle scene_style;
    setGrow(scene_style.element.sizing.width);
    setGrow(scene_style.element.sizing.height);
    scene_style.element.sizing.height.min_value = 320.0;

    auto& scene_view = window->rootView().addChild<OrbitSceneView>();
    scene_view.setStyle(scene_style);
    scene_view.setClearColor({0.055F, 0.065F, 0.085F, 1.0F});
    scene_view.setScene(makeScene());

    if (!scene_view.isRenderingSupported()) {
        std::cerr << "SceneView backend unavailable: " << scene_view.renderingBackendName();
        if (!scene_view.lastError().empty()) {
            std::cerr << ": " << scene_view.lastError();
        }
        std::cerr << '\n';
        return 1;
    }

    window->updateLayout();
    window->show();
    app.run();
    return 0;
}
