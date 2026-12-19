
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/Raytracing/BSDF.hpp>

#include <numbers>
#include <stdexcept>

using namespace Grain;
using namespace Grain::Raytracing;


TEST_CASE("PhongBSDF construction", "[Raytracing][BSDF]")
{
    const PhongBSDFd bsdf(
        Color{0.8f, 0.1f, 0.1f},
        Color::white(),
        64.0
    );

    REQUIRE(bsdf.diffuseColor() == Color(0.8f, 0.1f, 0.1f));
    REQUIRE(bsdf.specularColor() == Color::white());
    REQUIRE(bsdf.shininess() == 64.0);
}


TEST_CASE("PhongBSDF validates shininess", "[Raytracing][BSDF]")
{
    REQUIRE_THROWS_AS(
        PhongBSDFd(Color::white(), Color::white(), -1.0),
        std::invalid_argument
    );
}


TEST_CASE("PhongBSDF diffuse reflection", "[Raytracing][BSDF]")
{
    const PhongBSDFd bsdf(
        Color{0.8f, 0.4f, 0.2f},
        Color::black(),
        32.0
    );

    const Vec3d normal{0.0, 0.0, 1.0};
    const Vec3d wi{0.0, 0.0, 1.0};
    const Vec3d wo{0.0, 0.0, 1.0};

    const Color result = bsdf.evaluate(wi, wo, normal);

    REQUIRE(
        result.red == Catch::Approx(
            0.8f / std::numbers::pi_v<float>
        )
    );

    REQUIRE(
        result.green == Catch::Approx(
            0.4f / std::numbers::pi_v<float>
        )
    );
}


TEST_CASE("PhongBSDF specular highlight", "[Raytracing][BSDF]")
{
    const PhongBSDFd bsdf(
        Color::black(),
        Color::white(),
        32.0
    );

    const Vec3d normal{0.0, 0.0, 1.0};
    const Vec3d wi{0.0, 0.0, 1.0};
    const Vec3d wo{0.0, 0.0, 1.0};

    const Color result = bsdf.evaluate(wi, wo, normal);

    const double expected =
        (32.0 + 2.0) / (2.0 * std::numbers::pi);

    REQUIRE(result.red == Catch::Approx(expected));
    REQUIRE(result.green == Catch::Approx(expected));
    REQUIRE(result.blue == Catch::Approx(expected));
}


TEST_CASE("PhongBSDF rejects directions below surface", "[Raytracing][BSDF]")
{
    const PhongBSDFd bsdf(
        Color::white(),
        Color::white(),
        32.0
    );

    const Vec3d normal{0.0, 0.0, 1.0};
    const Vec3d wi{0.0, 0.0, -1.0};
    const Vec3d wo{0.0, 0.0, 1.0};

    const Color result = bsdf.evaluate(wi, wo, normal);

    REQUIRE(result.red == 0.0f);
    REQUIRE(result.green == 0.0f);
    REQUIRE(result.blue == 0.0f);
}
