#pragma once

#include <grain/Geometry/Rect.hpp>
#include <grain/Geometry/Size.hpp>
#include <grain/String/String.hpp>
#include <grain/Text/FontPath.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace Grain::Platform {
class Font;
}

namespace Grain {

class GraphicCompoundPath;

class Font {
  public:
    explicit Font(float size, bool bold = false, bool italic = false);
    Font(const char* name, float size, bool bold = false, bool italic = false);
    Font(const String& name, float size, bool bold = false, bool italic = false);
    Font(const Font* font);
    Font(const Font* font, float size);

    ~Font();

    Font(Font&&) noexcept;
    auto operator=(Font&&) noexcept -> Font&;

    Font(const Font&) = delete;
    auto operator=(const Font&) -> Font& = delete;

    [[nodiscard]] auto fontNameUtf8() const -> const char*;
    [[nodiscard]] auto displayNameUtf8() const -> const char*;

    [[nodiscard]] auto size() const -> float;
    [[nodiscard]] auto isValid() const -> bool;
    [[nodiscard]] auto isBold() const -> bool;
    [[nodiscard]] auto isItalic() const -> bool;

    // Glyph, pair, and text measurement is serialized with set(). All remaining
    // Font operations require external synchronization when used concurrently.
    void set(const String& name, float size);

    [[nodiscard]] auto ascent() const -> double;
    [[nodiscard]] auto descent() const -> double;
    [[nodiscard]] auto xHeight() const -> double;
    [[nodiscard]] auto capHeight() const -> double;
    [[nodiscard]] auto leading() const -> double;
    [[nodiscard]] auto cellHeight() const -> double;
    [[nodiscard]] auto lineHeight() const -> double;
    [[nodiscard]] auto italicAngle() const -> double;
    [[nodiscard]] auto underlinePosition() const -> double;
    [[nodiscard]] auto underlineThickness() const -> double;
    [[nodiscard]] auto unitsPerEm() const -> int32_t;
    [[nodiscard]] auto glyphCount() const -> int32_t;
    [[nodiscard]] auto boundingBox() const -> const Rectd&;

    [[nodiscard]] auto glyphAdvanceWidth(const char* symbol, int32_t length = -1) const -> double;

    [[nodiscard]] auto glyphPairAdvanceWidth(const char* left, const char* right) const -> double;

    [[nodiscard]] auto textDimension(const char* str, int32_t byte_length = -1) const -> Sized;

    [[nodiscard]] auto charIndexAtX(const char* str, double x, double& in_out_delta,
                                    double& out_cursor_x) const -> int32_t;

    [[nodiscard]] auto buildPath(const char* text) const -> FontPath;

    [[nodiscard]] auto buildPath(const String& text) const -> FontPath;

    [[nodiscard]] auto nativeHandle() const -> void*;

  private:
    struct MeasurementCache;

    [[nodiscard]] static auto makeMeasurementCache() -> std::shared_ptr<MeasurementCache>;
    [[nodiscard]] auto measurementCache() const -> MeasurementCache&;

    std::unique_ptr<Platform::Font> platform_;
    mutable std::shared_ptr<MeasurementCache> measurement_cache_ = makeMeasurementCache();
};

} // namespace Grain