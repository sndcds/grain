#include <grain/Raster/Mesh.hpp>

#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace Grain::Raster {

namespace {

[[nodiscard]] auto isFinite(const Vec2f& value) noexcept -> bool {
    return std::isfinite(value.x) && std::isfinite(value.y);
}

[[nodiscard]] auto isFinite(const Vec3f& value) noexcept -> bool {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

} // namespace

Mesh::Mesh(
    std::vector<Vec3f> positions,
    std::vector<std::uint32_t> indices,
    std::vector<Vec3f> normals,
    std::vector<Vec2f> texcoords
)
    : positions_(std::move(positions)), indices_(std::move(indices)), normals_(std::move(normals)),
      texcoords_(std::move(texcoords)) {
    if (positions_.empty()) {
        throw std::invalid_argument("Raster::Mesh requires positions");
    }

    if (positions_.size()
        > static_cast<std::uint64_t>(std::numeric_limits<std::uint32_t>::max()) + 1ULL) {
        throw std::invalid_argument("Raster::Mesh has too many positions for 32-bit indices");
    }

    if (indices_.empty() || indices_.size() % 3 != 0) {
        throw std::invalid_argument("Raster::Mesh indices must contain complete triangles");
    }

    if (!normals_.empty() && normals_.size() != positions_.size()) {
        throw std::invalid_argument("Raster::Mesh normals must match the position count");
    }

    if (!texcoords_.empty() && texcoords_.size() != positions_.size()) {
        throw std::invalid_argument(
            "Raster::Mesh texture coordinates must match the position count"
        );
    }

    for (const Vec3f& position : positions_) {
        if (!isFinite(position)) {
            throw std::invalid_argument("Raster::Mesh positions must be finite");
        }
    }

    for (const std::uint32_t index : indices_) {
        if (index >= positions_.size()) {
            throw std::out_of_range("Raster::Mesh index is outside the position array");
        }
    }

    for (const Vec3f& normal : normals_) {
        if (!isFinite(normal)) {
            throw std::invalid_argument("Raster::Mesh normals must be finite");
        }
    }

    for (const Vec2f& texcoord : texcoords_) {
        if (!isFinite(texcoord)) {
            throw std::invalid_argument("Raster::Mesh texture coordinates must be finite");
        }
    }

    if (normals_.empty()) {
        generateVertexNormals();
    }
}

void Mesh::generateVertexNormals() {
    normals_.assign(positions_.size(), Vec3f{});

    // Area-weighted face normals give larger triangles proportionally more influence.
    for (std::size_t i = 0; i < indices_.size(); i += 3) {
        const std::uint32_t index_a = indices_[i];
        const std::uint32_t index_b = indices_[i + 1];
        const std::uint32_t index_c = indices_[i + 2];

        const Vec3f& a = positions_[index_a];
        const Vec3f& b = positions_[index_b];
        const Vec3f& c = positions_[index_c];
        const Vec3f face_normal = (b - a).cross(c - a);

        if (face_normal.squaredLength() == 0.0F) {
            continue;
        }

        normals_[index_a] += face_normal;
        normals_[index_b] += face_normal;
        normals_[index_c] += face_normal;
    }

    for (Vec3f& normal : normals_) {
        normal = normal.normalized();
        if (!isFinite(normal)) {
            throw std::invalid_argument("Raster::Mesh could not generate finite normals");
        }
    }
}

} // namespace Grain::Raster
