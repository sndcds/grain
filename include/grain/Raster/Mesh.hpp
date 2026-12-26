#pragma once

#include <grain/Math/Vec2.hpp>
#include <grain/Math/Vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace Grain::Raster {

// Immutable indexed triangle geometry shared by any number of scene instances.
class Mesh {
  public:
    Mesh(
        std::vector<Vec3f> positions,
        std::vector<std::uint32_t> indices,
        std::vector<Vec3f> normals = {},
        std::vector<Vec2f> texcoords = {}
    );

    [[nodiscard]] auto positions() const noexcept -> const std::vector<Vec3f>& {
        return positions_;
    }

    [[nodiscard]] auto indices() const noexcept -> const std::vector<std::uint32_t>& {
        return indices_;
    }

    [[nodiscard]] auto normals() const noexcept -> const std::vector<Vec3f>& {
        return normals_;
    }

    [[nodiscard]] auto texcoords() const noexcept -> const std::vector<Vec2f>& {
        return texcoords_;
    }

    [[nodiscard]] auto triangleCount() const noexcept -> std::size_t {
        return indices_.size() / 3;
    }

  private:
    void generateVertexNormals();

    std::vector<Vec3f> positions_;
    std::vector<std::uint32_t> indices_;
    std::vector<Vec3f> normals_;
    std::vector<Vec2f> texcoords_;
};

} // namespace Grain::Raster
