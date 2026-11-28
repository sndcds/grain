
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <grain/DSP/DSPWindow.hpp>

#include <array>
#include <cstdint>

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

} // namespace Grain::DSPWindowTests
