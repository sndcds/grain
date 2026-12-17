#include <Grain.hpp>

#include <array>
#include <cstdio>

using namespace Grain;

namespace {

constexpr uint32_t image_width = 1600;
constexpr uint32_t image_height = 1000;

struct DemoItem {
    const char* label;
    double area;
    Color color;
};

constexpr std::array<DemoItem, 16> demo_items = {{
    {"DSP",          26.0, Color{0.90f, 0.30f, 0.27f}},
    {"Synth",        20.0, Color{0.91f, 0.48f, 0.25f}},
    {"UI",           18.0, Color{0.93f, 0.67f, 0.25f}},
    {"Audio",        17.0, Color{0.76f, 0.63f, 0.30f}},
    {"Platform",     15.0, Color{0.37f, 0.66f, 0.57f}},
    {"Graphics",     14.0, Color{0.25f, 0.63f, 0.67f}},
    {"Tests",        13.0, Color{0.27f, 0.55f, 0.75f}},
    {"Geometry",     12.0, Color{0.36f, 0.48f, 0.77f}},
    {"JSON",         10.0, Color{0.48f, 0.43f, 0.73f}},
    {"Image",         9.0, Color{0.63f, 0.42f, 0.70f}},
    {"Network",       8.0, Color{0.75f, 0.42f, 0.63f}},
    {"Database",      7.0, Color{0.78f, 0.47f, 0.51f}},
    {"String",        6.0, Color{0.49f, 0.62f, 0.49f}},
    {"Core",         42.0, Color{0.24f, 0.48f, 0.54f}},
    {"Math",         22.0, Color{0.38f, 0.58f, 0.45f}},
    {"Animation",    11.0, Color{0.61f, 0.55f, 0.34f}}
}};

[[nodiscard]] auto colorForLabel(const String& label) -> Color {
    for (const auto& item : demo_items) {
        if (label == item.label) {
            return item.color;
        }
    }

    return Color::white();
}

} // namespace


auto main() -> int {
    Image image;

    if (!image.create(
        image_width,
        image_height,
        4,
        Image::PixelType::Float32
    )) {
        std::fprintf(stderr, "Failed to create output image.\n");
        return 1;
    }

    auto gc = GraphicContext::createGraphicContext(image);

    if (!gc) {
        std::fprintf(stderr, "Failed to create graphic context.\n");
        return 1;
    }

    // Background.
    gc->setFillColor({0.055f, 0.070f, 0.090f, 1.0f});
    gc->fillRect({0.0, 0.0, static_cast<double>(image_width), static_cast<double>(image_height)});

    // Header.
    Font title_font("SFPro-Regular", 38.0f);
    Font label_font("SFPro-Regular", 22.0f);
    Font value_font("SFPro-Regular", 15.0f);

    gc->drawText(
        String("Grain — Codebase Treemap"),
        {64.0, 76.0},
        &title_font,
        Color{0.94f, 0.96f, 0.98f, 1.0f}
    );

    gc->drawText(
        String("Area represents relative module size"),
        {66.0, 112.0},
        &value_font,
        Color{0.62f, 0.68f, 0.74f, 1.0f}
    );

    // Build the treemap using Grain's geometry implementation.
    TreeMap tree_map;

    for (const auto& item : demo_items) {
        tree_map.addRect(item.label, item.area);
    }

    constexpr Rectd map_bounds{64.0, 150.0, 1472.0, 786.0};
    tree_map.layout(map_bounds, 5.0);

    // Draw the resulting rectangles.
    for (const auto& item : tree_map.rects()) {
        const Rectd& rect = item.rect;

        if (!rect.isValid()) {
            continue;
        }

        gc->setFillColor(colorForLabel(item.label));
        gc->fillRect(rect);

        gc->setStrokeColor({0.055f, 0.070f, 0.090f, 1.0f});
        gc->setStrokeWidth(3.0);
        gc->strokeRect(rect);

        // Avoid drawing text in cells that are too small.
        if (rect.width < 105.0 || rect.height < 58.0) {
            continue;
        }

        const Color text_color{0.98f, 0.98f, 0.97f, 1.0f};
        const Color detail_color{0.91f, 0.93f, 0.94f, 0.88f};

        gc->drawText(
            item.label,
            {rect.x + 13.0, rect.y + 31.0},
            &label_font,
            text_color
        );

        const String area_label(std::to_string(static_cast<int>(item.area)) + " units");

        if (rect.height >= 82.0) {
            gc->drawText(
                area_label,
                {rect.x + 14.0, rect.y + 54.0},
                &value_font,
                detail_color
            );
        }
    }

    const auto error = ImageIO::save(
        image,
        "grain-treemap.png",
        ImageIO::Format::PNG,
        100,
        true
    );

    if (error != ImageIO::Error::None) {
        std::fprintf(
            stderr,
            "Failed to save grain-treemap.png (error code: %d).\n",
            static_cast<int>(error)
        );
        return 1;
    }

    std::printf(
        "Saved grain-treemap.png (%u x %u).\n",
        image_width,
        image_height
    );

    return 0;
}
