#import <AppKit/AppKit.h>
#import <CoreText/CoreText.h>

#include "CoreTextLayout.hpp"

#include <grain/String/StringUtf8.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>
#include <grain/Text/Utf16Map.hpp>

#include <algorithm>
#include <string_view>

namespace Grain {
namespace {

CFObject<CFStringRef> createCFString(const String& text) {
    const std::string_view bytes = text.view();

    return CFObject<CFStringRef>(
        CFStringCreateWithBytes(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(bytes.data()),
                                static_cast<CFIndex>(bytes.size()), kCFStringEncodingUTF8, false));
}

CFObject<CFAttributedStringRef> createAttributedString(const String& text, const Font& font) {
    auto string = createCFString(text);
    if (!string) {
        return {};
    }

    CFObject<CTFontRef> fallback_font;

    CTFontRef native_font = static_cast<CTFontRef>(font.nativeHandle());
    if (native_font == nullptr) {
        fallback_font.reset(
            CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, font.size(), nullptr));

        native_font = fallback_font.get();
    }

    if (native_font == nullptr) {
        return {};
    }

    const void* keys[] = {kCTFontAttributeName, kCTForegroundColorFromContextAttributeName};
    const void* values[] = {native_font, kCFBooleanTrue};

    CFObject<CFDictionaryRef> attributes(CFDictionaryCreate(kCFAllocatorDefault, keys, values, 2,
                                                            &kCFTypeDictionaryKeyCallBacks,
                                                            &kCFTypeDictionaryValueCallBacks));
    if (!attributes) {
        return {};
    }

    return CFObject<CFAttributedStringRef>(
        CFAttributedStringCreate(kCFAllocatorDefault, string.get(), attributes.get()));
}

} // namespace

CoreTextLayout::CoreTextLayout(const String& text, const Font& font) {
    auto attributed_string = createAttributedString(text, font);
    if (!attributed_string) {
        return;
    }

    line_.reset(CTLineCreateWithAttributedString(attributed_string.get()));

    const std::string_view bytes = text.view();
    const Text::Utf16Map utf16_map(bytes);
    string_indices_.clear();

    if (StringUtf8::isValid(bytes)) {
        const Text::GraphemeSegmenter segmenter(bytes);
        string_indices_.reserve(segmenter.count() + 1);

        for (const std::size_t byte_offset : segmenter.boundaries()) {
            const auto utf16_offset = utf16_map.utf16OffsetAtByteOffset(byte_offset);
            if (utf16_offset == Text::Utf16Map::npos) {
                string_indices_.clear();
                break;
            }

            string_indices_.push_back(static_cast<CFIndex>(utf16_offset));
        }
    }

    // Invalid UTF-8 is rejected by TextField. Keep a deterministic fallback for
    // other callers instead of leaving the layout without an index map.
    if (string_indices_.empty()) {
        for (std::size_t byte_offset = 0; byte_offset <= bytes.size(); ++byte_offset) {
            const auto utf16_offset = utf16_map.utf16OffsetAtByteOffset(byte_offset);
            if (utf16_offset != Text::Utf16Map::npos) {
                string_indices_.push_back(static_cast<CFIndex>(utf16_offset));
            }
        }
    }
}

double CoreTextLayout::width() const {
    if (!line_) {
        return 0.0;
    }

    return CTLineGetTypographicBounds(line_.get(), nullptr, nullptr, nullptr);
}

double CoreTextLayout::ascent() const {
    if (!line_) {
        return 0.0;
    }

    double value = 0.0;
    CTLineGetTypographicBounds(line_.get(), &value, nullptr, nullptr);
    return value;
}

double CoreTextLayout::descent() const {
    if (!line_) {
        return 0.0;
    }

    double value = 0.0;
    CTLineGetTypographicBounds(line_.get(), nullptr, &value, nullptr);
    return value;
}

double CoreTextLayout::offsetForIndex(int32_t index) const {
    if (!line_ || string_indices_.empty()) {
        return 0.0;
    }

    const auto boundary_index = static_cast<std::size_t>(
        std::clamp<int64_t>(index, 0, static_cast<int64_t>(string_indices_.size() - 1)));
    const CFIndex utf16_index = string_indices_[boundary_index];

    return CTLineGetOffsetForStringIndex(line_.get(), utf16_index, nullptr);
}

} // namespace Grain
