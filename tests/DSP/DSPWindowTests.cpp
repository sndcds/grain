
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <grain/DSP/DSPWindow.hpp>

#include <array>
#include <cstdint>
#include <cmath>

namespace Grain::DSPWindowTests {

TEST_CASE("DSPWindow generates a Hanning window", "[DSP][DSPWindow]")
{
    constexpr int32_t window_size = 5;
    std::array<float, window_size> coefficients {};

    const Result result = DSPWindow::window(
        window_size,
        DSPWindow::WindowType::Hanning,
        0.0f,
        0.0f,
        false,
        coefficients.data()
    );

    REQUIRE(result == Result::Success);

    REQUIRE(coefficients.front() == Catch::Approx(0.0f).margin(0.0001f));
    REQUIRE(coefficients[2] == Catch::Approx(1.0f).margin(0.0001f));
    REQUIRE(coefficients.back() == Catch::Approx(0.0f).margin(0.0001f));
}


TEST_CASE("DSPWindow rejects invalid window types", "[DSP][DSPWindow]")
{
    std::array<float, 8> coefficients {};

    const Result result = DSPWindow::window(
        static_cast<int32_t>(coefficients.size()),
        DSPWindow::WindowType::Last,
        0.0f,
        0.0f,
        false,
        coefficients.data()
    );

    REQUIRE(result == Result::InvalidArgument);
}


TEST_CASE("DSPWindow rejects invalid window sizes", "[DSP][DSPWindow]")
{
    std::array<float, 1> coefficients {};

    const Result result = DSPWindow::window(
        1,
        DSPWindow::WindowType::Hanning,
        0.0f,
        0.0f,
        false,
        coefficients.data()
    );

    REQUIRE(result == Result::InvalidArgument);
}


TEST_CASE("DSPWindow generates a Hanning window with a flat top", "[DSP][DSPWindow]")
{
    constexpr int32_t window_size = 8;
    std::array<float, window_size> coefficients {};

    const Result result = DSPWindow::window(
        window_size,
        DSPWindow::WindowType::Hanning,
        0.5f,
        0.0f,
        false,
        coefficients.data()
    );

    REQUIRE(result == Result::Success);

    REQUIRE(coefficients[0] == Catch::Approx(0.0f).margin(0.0001f));
    REQUIRE(coefficients[1] == Catch::Approx(0.75f).margin(0.0001f));

    REQUIRE(coefficients[2] == Catch::Approx(1.0f).margin(0.0001f));
    REQUIRE(coefficients[3] == Catch::Approx(1.0f).margin(0.0001f));
    REQUIRE(coefficients[4] == Catch::Approx(1.0f).margin(0.0001f));
    REQUIRE(coefficients[5] == Catch::Approx(1.0f).margin(0.0001f));

    REQUIRE(coefficients[6] == Catch::Approx(0.75f).margin(0.0001f));
    REQUIRE(coefficients[7] == Catch::Approx(0.0f).margin(0.0001f));
}


TEST_CASE("DSPWindow generates finite coefficients for all window types", "[DSP][DSPWindow]")
{
    constexpr int32_t window_size = 32;
    std::array<float, window_size> coefficients {};

    constexpr std::array<DSPWindow::WindowType, 13> window_types {
        DSPWindow::WindowType::Kaiser,
        DSPWindow::WindowType::Sinc,
        DSPWindow::WindowType::Sine,
        DSPWindow::WindowType::Hanning,
        DSPWindow::WindowType::Hamming,
        DSPWindow::WindowType::Blackman,
        DSPWindow::WindowType::FlatTop,
        DSPWindow::WindowType::BlackmanHarris,
        DSPWindow::WindowType::BlackmanNuttall,
        DSPWindow::WindowType::Nuttall,
        DSPWindow::WindowType::KaiserBessel,
        DSPWindow::WindowType::Trapezoid,
        DSPWindow::WindowType::Gauss
    };

    for (const DSPWindow::WindowType window_type : window_types) {
        INFO("Window type: " << static_cast<int>(window_type));

        const Result result = DSPWindow::window(
            window_size,
            window_type,
            0.0f,
            2.0f,
            false,
            coefficients.data()
        );

        REQUIRE(result == Result::Success);

        for (const float coefficient : coefficients) {
            REQUIRE(std::isfinite(coefficient));
        }
    }
}

} // namespace Grain::DSPWindowTests
