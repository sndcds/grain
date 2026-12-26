#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Math/Mat4.hpp>
#include <grain/Raster/Mesh.hpp>

#include <cstddef>
#include <memory>
#include <vector>

namespace Grain::Raster {

struct MeshInstance {
    std::shared_ptr<const Mesh> mesh;
    // Affine object-to-world transform.
    Mat4f model{};
    Color baseColor = Color::white();
};

// A flat, copyable scene snapshot with shared immutable meshes. Opaque instances render first in
// scene order. Translucent instances follow in scene order without depth writes; submit them
// back-to-front. Fully transparent instances are skipped.
class Scene {
  public:
    void add(MeshInstance instance);
    void clear() noexcept;

    [[nodiscard]] auto instances() const noexcept -> const std::vector<MeshInstance>& {
        return instances_;
    }

    [[nodiscard]] auto empty() const noexcept -> bool {
        return instances_.empty();
    }

    [[nodiscard]] auto size() const noexcept -> std::size_t {
        return instances_.size();
    }

  private:
    std::vector<MeshInstance> instances_;
};

} // namespace Grain::Raster
