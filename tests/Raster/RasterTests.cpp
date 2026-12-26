#include <grain/Raster/Camera.hpp>
#include <grain/Raster/Mesh.hpp>
#include <grain/Raster/Scene.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <vector>

using namespace Grain;
using namespace Grain::Raster;
using Catch::Approx;

namespace {

auto makeTriangle() -> std::shared_ptr<const Mesh> {
    return std::make_shared<Mesh>(
        std::vector<Vec3f>{{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}},
        std::vector<std::uint32_t>{0, 1, 2}
    );
}

void checkVec3(const Vec3f& value, const Vec3f& expected) {
    CHECK(value.x == Approx(expected.x).margin(1e-5));
    CHECK(value.y == Approx(expected.y).margin(1e-5));
    CHECK(value.z == Approx(expected.z).margin(1e-5));
}

} // namespace

TEST_CASE(
    "Raster::Mesh generates area-weighted normals and exposes immutable arrays",
    "[Raster][Mesh]"
) {
    const Mesh mesh(
        std::vector<Vec3f>{{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}},
        std::vector<std::uint32_t>{0, 1, 2},
        {},
        std::vector<Vec2f>{{0.0F, 0.0F}, {1.0F, 0.0F}, {0.0F, 1.0F}}
    );

    CHECK(mesh.triangleCount() == 1);
    CHECK(mesh.positions().size() == 3);
    CHECK((mesh.indices() == std::vector<std::uint32_t>{0, 1, 2}));
    CHECK(mesh.texcoords().size() == 3);
    REQUIRE(mesh.normals().size() == 3);
    for (const Vec3f& normal : mesh.normals()) {
        checkVec3(normal, {0.0F, 0.0F, 1.0F});
    }
}

TEST_CASE(
    "Raster::Mesh preserves supplied normals and accepts degenerate triangles",
    "[Raster][Mesh]"
) {
    const std::vector<Vec3f> normals{{0.0F, 0.0F, 2.0F}, {0.0F, 2.0F, 0.0F}, {2.0F, 0.0F, 0.0F}};
    const Mesh supplied(
        std::vector<Vec3f>{{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}},
        std::vector<std::uint32_t>{0, 1, 2},
        normals
    );
    CHECK(supplied.normals() == normals);

    const Mesh degenerate(
        std::vector<Vec3f>{{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F}},
        std::vector<std::uint32_t>{0, 1, 2}
    );
    for (const Vec3f& normal : degenerate.normals()) {
        checkVec3(normal, {});
    }
}

TEST_CASE(
    "Raster::Mesh rejects invalid arrays and non-finite values",
    "[Raster][Mesh][Validation]"
) {
    const std::vector<Vec3f> positions{{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    const std::vector<std::uint32_t> indices{0, 1, 2};
    const float nan = std::numeric_limits<float>::quiet_NaN();

    CHECK_THROWS_AS(Mesh({}, indices), std::invalid_argument);
    CHECK_THROWS_AS(Mesh(positions, {}), std::invalid_argument);
    CHECK_THROWS_AS(Mesh(positions, {0, 1}), std::invalid_argument);
    CHECK_THROWS_AS(Mesh(positions, {0, 1, 3}), std::out_of_range);
    CHECK_THROWS_AS(Mesh(positions, indices, {{0.0F, 0.0F, 1.0F}}), std::invalid_argument);
    CHECK_THROWS_AS(Mesh(positions, indices, {}, {{0.0F, 0.0F}}), std::invalid_argument);

    auto invalid_positions = positions;
    invalid_positions[1].x = nan;
    CHECK_THROWS_AS(Mesh(invalid_positions, indices), std::invalid_argument);

    auto invalid_normals = std::vector<Vec3f>(3, {0.0F, 0.0F, 1.0F});
    invalid_normals[2].y = nan;
    CHECK_THROWS_AS(Mesh(positions, indices, invalid_normals), std::invalid_argument);

    auto invalid_texcoords = std::vector<Vec2f>(3, {0.0F, 0.0F});
    invalid_texcoords[0].x = nan;
    CHECK_THROWS_AS(Mesh(positions, indices, {}, invalid_texcoords), std::invalid_argument);
}

TEST_CASE(
    "Raster::Scene validates instances, clamps colors, and copies snapshots",
    "[Raster][Scene]"
) {
    auto mesh = makeTriangle();
    Scene scene;
    CHECK(scene.empty());

    MeshInstance instance;
    CHECK_THROWS_AS(scene.add(instance), std::invalid_argument);

    instance.mesh = mesh;
    instance.baseColor = {2.0F, -1.0F, 0.5F, 4.0F};
    scene.add(instance);
    REQUIRE(scene.size() == 1);
    CHECK(scene.instances()[0].mesh == mesh);
    CHECK((scene.instances()[0].baseColor == Color{1.0F, 0.0F, 0.5F, 1.0F}));

    Scene snapshot = scene;
    scene.clear();
    CHECK(scene.empty());
    REQUIRE(snapshot.size() == 1);
    CHECK(snapshot.instances()[0].mesh == mesh);

    instance.model(0, 0) = std::numeric_limits<float>::quiet_NaN();
    CHECK_THROWS_AS(scene.add(instance), std::invalid_argument);
    instance.model = Mat4f::identity();
    instance.baseColor.red = std::numeric_limits<float>::infinity();
    CHECK_THROWS_AS(scene.add(instance), std::invalid_argument);
}

TEST_CASE(
    "Raster::Camera view and projection follow Grain's left-handed conventions",
    "[Raster][Camera]"
) {
    Camera camera;
    const Mat4f view = camera.view();
    checkVec3(view.transformPoint(camera.eye), {});
    checkVec3(view.transformPoint(camera.target), {0.0F, 0.0F, 1.0F});

    const Mat4f projection = camera.projection(1.0F);
    CHECK(projection.transformPoint({0.0F, 0.0F, camera.nearPlane}).z == Approx(0.0F).margin(1e-5));
    CHECK(projection.transformPoint({0.0F, 0.0F, camera.farPlane}).z == Approx(1.0F).margin(1e-4));

    const Mat4f wide = camera.projection(2.0F);
    CHECK(wide(0, 0) == Approx(projection(0, 0) * 0.5F));
    CHECK(wide(1, 1) == Approx(projection(1, 1)));

    const Mat4f combined = camera.viewProjection(1.5F);
    const Mat4f expected = camera.projection(1.5F) * view;
    for (std::size_t row = 0; row < 4; ++row) {
        for (std::size_t column = 0; column < 4; ++column) {
            CHECK(combined(row, column) == Approx(expected(row, column)));
        }
    }
}

TEST_CASE(
    "Raster::Camera rejects degenerate and non-finite configurations",
    "[Raster][Camera][Validation]"
) {
    Camera camera;
    const float nan = std::numeric_limits<float>::quiet_NaN();

    camera.target = camera.eye;
    CHECK_THROWS_AS(camera.view(), std::invalid_argument);

    camera = Camera{};
    camera.up = {0.0F, 0.0F, 1.0F};
    CHECK_THROWS_AS(camera.view(), std::invalid_argument);

    camera = Camera{};
    camera.eye.x = nan;
    CHECK_THROWS_AS(camera.view(), std::invalid_argument);

    camera = Camera{};
    camera.verticalFov = 0.0F;
    CHECK_THROWS_AS(camera.projection(1.0F), std::invalid_argument);
    camera.verticalFov = std::numbers::pi_v<float>;
    CHECK_THROWS_AS(camera.projection(1.0F), std::invalid_argument);

    camera = Camera{};
    CHECK_THROWS_AS(camera.projection(0.0F), std::invalid_argument);
    CHECK_THROWS_AS(camera.projection(nan), std::invalid_argument);
    CHECK_THROWS_AS(
        camera.projection(std::numeric_limits<float>::denorm_min()),
        std::invalid_argument
    );

    camera.verticalFov = std::numeric_limits<float>::denorm_min();
    CHECK_THROWS_AS(camera.projection(1.0F), std::invalid_argument);

    camera = Camera{};
    const float largest = std::numeric_limits<float>::max();
    camera.eye = {largest, largest, largest};
    camera.target = {-largest, -largest, -largest};
    CHECK_THROWS_AS(camera.view(), std::invalid_argument);

    camera = Camera{};
    camera.nearPlane = 0.0F;
    CHECK_THROWS_AS(camera.projection(1.0F), std::invalid_argument);
    camera.nearPlane = 1.0F;
    camera.farPlane = 1.0F;
    CHECK_THROWS_AS(camera.projection(1.0F), std::invalid_argument);
}
