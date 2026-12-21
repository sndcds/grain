
#include <grain/Text/GraphemeTranscoder.hpp>

#include <grain/Text/GlyphDecoder.hpp>
#include <grain/Text/GlyphEncoder.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <stdexcept>
#include <vector>

namespace Grain::Text {

auto GraphemeTranscoder::encode(
    std::string_view utf8,
    GlyphDictionary& dictionary
) -> std::vector<std::uint8_t> {
    const GraphemeSegmenter segmenter{utf8};

    std::vector<GlyphReference> references;
    references.reserve(segmenter.count());

    for (std::size_t i = 0; i < segmenter.count(); ++i) {
        const auto start = segmenter.byteOffset(i);
        const auto end = segmenter.byteOffset(i + 1);

        const auto grapheme = utf8.substr(start, end - start);

        references.push_back(dictionary.intern(grapheme));
    }

    return GlyphEncoder::encode(references);
}

auto GraphemeTranscoder::decode(
    std::span<const std::uint8_t> encoded,
    const GlyphDictionary& dictionary
) -> DecodeResult {
    const auto decoded = GlyphDecoder::decode(encoded);

    DecodeResult result;
    result.bytes_consumed = decoded.bytes_consumed;
    result.valid = decoded.valid;

    if (!decoded.valid) {
        return result;
    }

    // Validate all references before producing the output.
    for (const auto& reference : decoded.glyphs) {
        const auto* page = dictionary.page(reference.page_id);

        if (page == nullptr ||
            static_cast<std::size_t>(reference.glyph_index) >= page->size()) {
            result.valid = false;
            result.utf8.clear();
            return result;
            }
    }

    std::size_t total_bytes = 0;

    for (const auto& reference : decoded.glyphs) {
        total_bytes += dictionary.glyph(reference).size();
    }

    result.utf8.reserve(total_bytes);

    for (const auto& reference : decoded.glyphs) {
        result.utf8.append(dictionary.glyph(reference));
    }

    return result;
}

} // namespace Grain::Text
