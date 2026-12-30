#include <grain/Color/Color.hpp>
#include <grain/Color/HSVColor.hpp>
#include <grain/Color/HSLColor.hpp>
#include <grain/Color/CIEXYZColor.hpp>
#include <grain/Color/CIExyYColor.hpp>
#include <grain/Color/OKLabColor.hpp>
#include <grain/Color/LMSColor.hpp>
#include <grain/Color/YUVColor.hpp>

#include <cmath>
#include <cstdio>
#include <vector>

using namespace Grain;

static auto delta(const Color& a, const Color& b) -> float {
    const float dr = a.red - b.red;
    const float dg = a.green - b.green;
    const float db = a.blue - b.blue;
    return std::sqrt(dr * dr + dg * dg + db * db);
}

static auto toHex(const Color& c) -> void {
    std::printf("#%02X%02X%02X",
        static_cast<int>(std::clamp(c.red, 0.0f, 1.0f) * 255.0f + 0.5f),
        static_cast<int>(std::clamp(c.green, 0.0f, 1.0f) * 255.0f + 0.5f),
        static_cast<int>(std::clamp(c.blue, 0.0f, 1.0f) * 255.0f + 0.5f));
}

int main() {
    const std::vector<Color> test_colors = {
        Color::black(),
        Color::white(),
        {1.0f, 0.0f, 0.0f},   // red
        {0.0f, 1.0f, 0.0f},   // green
        {0.0f, 0.0f, 1.0f},   // blue
        {1.0f, 1.0f, 0.0f},   // yellow
        {0.0f, 1.0f, 1.0f},   // cyan
        {1.0f, 0.0f, 1.0f},   // magenta
        {0.5f, 0.5f, 0.5f},   // mid gray
        {0.73f, 0.21f, 0.42f},// arbitrary
        {0.1f, 0.85f, 0.3f},  // arbitrary
        Color::fromHex("#3A7BD5"),
        Color::fromHex("#F7B731"),
        Color::kelvinColor(3200.0f),
        Color::kelvinColor(9000.0f),
    };

    std::printf("%-10s | %-8s | %-8s | %-8s | %-8s | %-8s | %-8s | %-8s | %-8s\n",
        "input", "HSV", "HSL", "XYZ", "xyY", "OKLab", "OKLCh", "LMS", "YUV");
    std::printf("-----------+----------+----------+----------+----------+----------+----------+----------+----------\n");

    for (const auto& c : test_colors) {
        std::printf("");
        toHex(c);
        std::printf(" | ");

        const float d_hsv   = delta(c, HSVColor::fromColor(c).toColor());
        const float d_hsl   = delta(c, HSLColor::fromColor(c).toColor());
        const float d_xyz   = delta(c, CIEXYZColor::fromColor(c).toColor());
        const float d_xyy   = delta(c, CIExyYColor::fromColor(c).toColor());
        const float d_oklab = delta(c, OKLabColor::fromColor(c).toColor());
        const float d_oklch = delta(c, OKLChColor::fromColor(c).toColor());
        const float d_lms   = delta(c, LMSColor::fromColor(c).toColor());
        const float d_yuv   = delta(c, YUVColor::fromColor(c).toColor());

        std::printf("%8.5f | %8.5f | %8.5f | %8.5f | %8.5f | %8.5f | %8.5f | %8.5f\n",
            d_hsv, d_hsl, d_xyz, d_xyy, d_oklab, d_oklch, d_lms, d_yuv);
    }

    // Summary: max delta per space
    float max_hsv = 0, max_hsl = 0, max_xyz = 0, max_xyy = 0;
    float max_oklab = 0, max_oklch = 0, max_lms = 0, max_yuv = 0;
    for (const auto& c : test_colors) {
        max_hsv   = std::max(max_hsv,   delta(c, HSVColor::fromColor(c).toColor()));
        max_hsl   = std::max(max_hsl,   delta(c, HSLColor::fromColor(c).toColor()));
        max_xyz   = std::max(max_xyz,   delta(c, CIEXYZColor::fromColor(c).toColor()));
        max_xyy   = std::max(max_xyy,   delta(c, CIExyYColor::fromColor(c).toColor()));
        max_oklab = std::max(max_oklab, delta(c, OKLabColor::fromColor(c).toColor()));
        max_oklch = std::max(max_oklch, delta(c, OKLChColor::fromColor(c).toColor()));
        max_lms   = std::max(max_lms,   delta(c, LMSColor::fromColor(c).toColor()));
        max_yuv   = std::max(max_yuv,   delta(c, YUVColor::fromColor(c).toColor()));
    }

    std::printf("\nMax round-trip delta (RGB → space → RGB), lower is better:\n");
    std::printf("  HSV   %.6f\n", max_hsv);
    std::printf("  HSL   %.6f\n", max_hsl);
    std::printf("  XYZ   %.6f\n", max_xyz);
    std::printf("  xyY   %.6f\n", max_xyy);
    std::printf("  OKLab %.6f\n", max_oklab);
    std::printf("  OKLCh %.6f\n", max_oklch);
    std::printf("  LMS   %.6f\n", max_lms);
    std::printf("  YUV   %.6f\n", max_yuv);

    return 0;
}
