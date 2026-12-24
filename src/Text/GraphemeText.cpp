
#include <grain/Text/GraphemeText.hpp>

#include <grain/Text/GlyphDecoder.hpp>
#include <grain/Text/GlyphEncoder.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Grain::Text {

GraphemeText::GraphemeText()
    : dictionary_(std::make_shared<GlyphDictionary>()) {
}

GraphemeText::GraphemeText(
    std::shared_ptr<GlyphDictionary> dictionary
)
    : dictionary_(std::move(dictionary)) {
    if (!dictionary_) {
        throw std::invalid_argument("GraphemeText requires a dictionary");
    }
}

GraphemeText::GraphemeText(
    std::string_view utf8,
    std::shared_ptr<GlyphDictionary> dictionary
)
    : dictionary_(
        dictionary
            ? std::move(dictionary)
            : std::make_shared<GlyphDictionary>()
    ) {
    rebuild(utf8);
}

//------------------------------------------------------------------------------
//  UTF-8 conversion.
//------------------------------------------------------------------------------

auto GraphemeText::utf8() const -> std::string {
    const auto decoded = GlyphDecoder::decode(encoded_);

    if (!decoded.valid || decoded.bytes_consumed != encoded_.size()) {
        throw std::runtime_error("Invalid GraphemeText encoding");
    }

    std::size_t total_bytes = 0;

    for (const auto& reference : decoded.glyphs) {
        const auto glyph = dictionary_->glyph(reference);

        if (glyph.empty()) {
            throw std::runtime_error("Invalid glyph reference");
        }

        total_bytes += glyph.size();
    }

    std::string result;
    result.reserve(total_bytes);

    for (const auto& reference : decoded.glyphs) {
        result.append(dictionary_->glyph(reference));
    }

    return result;
}

void GraphemeText::assign(std::string_view utf8) {
    rebuild(utf8);
}

//------------------------------------------------------------------------------
//  Grapheme-based modification.
//------------------------------------------------------------------------------

auto GraphemeText::insert(
    std::size_t grapheme_index,
    std::string_view utf8
) -> std::size_t {
    const auto current = this->utf8();
    const GraphemeSegmenter current_segmenter{current};

    grapheme_index = std::min(
        grapheme_index,
        current_segmenter.count()
    );

    const auto insertion_byte =
        current_segmenter.byteOffset(grapheme_index);

    const auto cursor_byte = insertion_byte + utf8.size();

    auto updated = current;
    updated.insert(insertion_byte, utf8);

    const GraphemeSegmenter updated_segmenter{updated};

    const auto updated_count = updated_segmenter.count();

    rebuild(updated);

    for (std::size_t index = 0; index <= updated_count; ++index) {
        if (updated_segmenter.byteOffset(index) >= cursor_byte) {
            return index;
        }
    }

    return updated_count;
}

void GraphemeText::erase(
    std::size_t grapheme_index,
    std::size_t grapheme_count
) {
    replace(grapheme_index, grapheme_count, {});
}

void GraphemeText::replace(
    std::size_t grapheme_index,
    std::size_t grapheme_count,
    std::string_view replacement
) {
    auto current = this->utf8();

    const GraphemeSegmenter segmenter{current};

    const auto begin_index = std::min(
        grapheme_index,
        segmenter.count()
    );

    const auto end_index = std::min(
        begin_index + grapheme_count,
        segmenter.count()
    );

    const auto begin_byte = segmenter.byteOffset(begin_index);
    const auto end_byte = segmenter.byteOffset(end_index);

    current.replace(
        begin_byte,
        end_byte - begin_byte,
        replacement
    );

    rebuild(current);
}

void GraphemeText::clear() {
    encoded_.clear();
    grapheme_count_ = 0;
}

//------------------------------------------------------------------------------
//  Internal implementation.
//------------------------------------------------------------------------------

auto GraphemeText::byteOffset(
    std::string_view utf8,
    std::size_t index
) const -> std::size_t {
    const GraphemeSegmenter segmenter{utf8};

    return segmenter.byteOffset(
        std::min(index, segmenter.count())
    );
}

void GraphemeText::rebuild(std::string_view utf8) {
    const GraphemeSegmenter segmenter{utf8};

    std::vector<GlyphReference> references;
    references.reserve(segmenter.count());

    for (std::size_t i = 0; i < segmenter.count(); ++i) {
        const auto begin = segmenter.byteOffset(i);
        const auto end = segmenter.byteOffset(i + 1);

        const auto grapheme = utf8.substr(begin, end - begin);

        references.push_back(dictionary_->intern(grapheme));
    }

    auto encoded = GlyphEncoder::encode(references);

    encoded_ = std::move(encoded);
    grapheme_count_ = segmenter.count();
}

} // namespace Grain::Text
