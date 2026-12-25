#include <grain/Graphics/GraphicCompoundPath.hpp>
#include <grain/Platform/Font.hpp>
#include <grain/Text/Font.hpp>

#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>

namespace Grain {

struct Font::MeasurementCache {
    static constexpr std::size_t max_entries = 4096;

    template <typename Map, typename Key, typename Measure>
    auto value(Map& map, const Key& key, Measure&& measure) -> typename Map::mapped_type {
        const std::lock_guard<std::mutex> lock(mutex);
        const auto it = map.find(key);
        if (it != map.end()) {
            return it->second;
        }

        // The same mutex serializes native measurement with Font::set(), so an
        // old measurement cannot be inserted after the cache is invalidated.
        auto measured = measure();
        if (map.size() >= max_entries) {
            map.clear();
        }
        map.emplace(std::string(key), measured);
        return measured;
    }

    template <typename Measure>
    auto pairValue(std::string_view left, std::string_view right, Measure&& measure) -> double {
        const std::lock_guard<std::mutex> lock(mutex);
        const auto outer = pair_advances.find(left);
        if (outer != pair_advances.end()) {
            const auto inner = outer->second.find(right);
            if (inner != outer->second.end()) {
                return inner->second;
            }
        }

        const auto measured = measure();
        if (pair_entry_count >= max_entries) {
            pair_advances.clear();
            pair_entry_count = 0;
        }
        auto& inner = pair_advances[std::string(left)];
        inner.emplace(std::string(right), measured);
        ++pair_entry_count;
        return measured;
    }

    void clearLocked() {
        glyph_advances.clear();
        pair_advances.clear();
        pair_entry_count = 0;
        text_dimensions.clear();
    }

    std::mutex mutex;
    std::map<std::string, double, std::less<>> glyph_advances;
    std::map<std::string, std::map<std::string, double, std::less<>>, std::less<>> pair_advances;
    std::size_t pair_entry_count = 0;
    std::map<std::string, Sized, std::less<>> text_dimensions;
};

auto Font::makeMeasurementCache() -> std::shared_ptr<MeasurementCache> {
    return std::make_shared<MeasurementCache>();
}

auto Font::measurementCache() const -> MeasurementCache& {
    if (!measurement_cache_) {
        static std::mutex creation_mutex;
        const std::lock_guard<std::mutex> lock(creation_mutex);
        if (!measurement_cache_) {
            measurement_cache_ = makeMeasurementCache();
        }
    }
    return *measurement_cache_;
}

Font::Font(float size, bool bold, bool italic)
    : platform_(Platform::createFont(String(), size, bold, italic)) {}

Font::Font(const char* name, float size, bool bold, bool italic)
    : platform_(Platform::createFont(String(name), size, bold, italic)) {}

Font::Font(const String& name, float size, bool bold, bool italic)
    : platform_(Platform::createFont(name, size, bold, italic)) {}

Font::Font(const Font* font)
    : platform_(font != nullptr ? Platform::createFont(String(font->fontNameUtf8()), font->size())
                                : Platform::createFont(String(), 12.0f)) {}

Font::Font(const Font* font, float size)
    : platform_(font != nullptr ? Platform::createFont(String(font->fontNameUtf8()), size)
                                : Platform::createFont(String(), size)) {}

Font::~Font() = default;

Font::Font(Font&&) noexcept = default;

auto Font::operator=(Font&&) noexcept -> Font& = default;

auto Font::fontNameUtf8() const -> const char* {
    return platform_->fontNameUtf8();
}

auto Font::displayNameUtf8() const -> const char* {
    return platform_->displayNameUtf8();
}

auto Font::size() const -> float {
    return platform_->size();
}

auto Font::isValid() const -> bool {
    return platform_->isValid();
}

auto Font::isBold() const -> bool {
    return platform_->isBold();
}

auto Font::isItalic() const -> bool {
    return platform_->isItalic();
}

void Font::set(const String& name, float size) {
    auto& cache = measurementCache();
    const std::lock_guard<std::mutex> lock(cache.mutex);
    try {
        platform_->set(name, size);
    } catch (...) {
        cache.clearLocked();
        throw;
    }
    cache.clearLocked();
}

auto Font::ascent() const -> double {
    return platform_->ascent();
}

auto Font::descent() const -> double {
    return platform_->descent();
}

auto Font::xHeight() const -> double {
    return platform_->xHeight();
}

auto Font::capHeight() const -> double {
    return platform_->capHeight();
}

auto Font::leading() const -> double {
    return platform_->leading();
}

auto Font::cellHeight() const -> double {
    return platform_->cellHeight();
}

auto Font::lineHeight() const -> double {
    return platform_->lineHeight();
}

auto Font::italicAngle() const -> double {
    return platform_->italicAngle();
}

auto Font::underlinePosition() const -> double {
    return platform_->underlinePosition();
}

auto Font::underlineThickness() const -> double {
    return platform_->underlineThickness();
}

auto Font::unitsPerEm() const -> int32_t {

    return platform_->unitsPerEm();
}

auto Font::glyphCount() const -> int32_t {

    return platform_->glyphCount();
}

auto Font::boundingBox() const -> const Rectd& {

    return platform_->boundingBox();
}

auto Font::glyphAdvanceWidth(const char* symbol, int32_t length) const -> double {
    auto& cache = measurementCache();
    if (symbol == nullptr) {
        const std::lock_guard<std::mutex> lock(cache.mutex);
        return platform_->glyphAdvanceWidth(symbol, length);
    }

    const auto key = std::string_view(symbol, length < 0 ? std::strlen(symbol)
                                                         : static_cast<std::size_t>(length));
    return cache.value(cache.glyph_advances, key, [this, symbol, length]() {
        return platform_->glyphAdvanceWidth(symbol, length);
    });
}

auto Font::glyphPairAdvanceWidth(const char* left, const char* right) const -> double {
    auto& cache = measurementCache();
    if (left == nullptr || right == nullptr) {
        const std::lock_guard<std::mutex> lock(cache.mutex);
        return platform_->glyphPairAdvanceWidth(left, right);
    }

    return cache.pairValue(left, right, [this, left, right]() {
        return platform_->glyphPairAdvanceWidth(left, right);
    });
}

auto Font::textDimension(const char* str, int32_t byte_length) const -> Sized {
    auto& cache = measurementCache();
    if (str == nullptr) {
        const std::lock_guard<std::mutex> lock(cache.mutex);
        return platform_->textDimension(str, byte_length);
    }

    const auto key = std::string_view(str, byte_length < 0 ? std::strlen(str)
                                                           : static_cast<std::size_t>(byte_length));
    return cache.value(cache.text_dimensions, key, [this, str, byte_length]() {
        return platform_->textDimension(str, byte_length);
    });
}

auto Font::charIndexAtX(const char* str, double x, double& in_out_delta, double& out_cursor_x) const
    -> int32_t {
    return platform_->charIndexAtX(str, x, in_out_delta, out_cursor_x);
}

auto Font::buildPath(const char* text) const -> FontPath {
    if (!platform_) {
        return {};
    }

    return platform_->buildPath(text);
}

auto Font::buildPath(const String& text) const -> FontPath {
    return buildPath(text.utf8());
}

[[nodiscard]] auto Font::nativeHandle() const -> void* {
    return platform_ ? platform_->nativeHandle() : nullptr;
}

} // namespace Grain