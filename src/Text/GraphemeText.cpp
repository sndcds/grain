#include <grain/Text/GraphemeText.hpp>

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <utility>

namespace Grain::Text {

GraphemeText::State::State(std::string text) : utf8(std::move(text)), segmenter(utf8) {}

GraphemeText::GraphemeText() : state_(std::make_shared<State>(std::string{})) {}

GraphemeText::GraphemeText(std::string_view utf8) : GraphemeText() {
    assign(utf8);
}

void GraphemeText::assign(std::string_view utf8) {
    rebuild(std::string{utf8});
}

auto GraphemeText::insert(size_type grapheme_index, std::string_view utf8) -> size_type {
    const auto insertion_byte = checkedByteOffset(grapheme_index);

    if (utf8.empty()) {
        return grapheme_index;
    }

    auto updated = this->utf8();
    updated.insert(insertion_byte, utf8);

    const auto cursor_byte = insertion_byte + utf8.size();
    rebuild(std::move(updated));

    return graphemeIndexAtOrAfterByte(cursor_byte);
}

void GraphemeText::erase(size_type grapheme_index, size_type grapheme_count) {
    replace(grapheme_index, grapheme_count, {});
}

void GraphemeText::replace(size_type grapheme_index, size_type grapheme_count,
                           std::string_view replacement) {
    const auto begin_byte = checkedByteOffset(grapheme_index);
    const auto remaining = graphemeCount() - grapheme_index;

    if (grapheme_count > remaining) {
        throw std::out_of_range("GraphemeText replace range exceeds the text");
    }

    const auto end_byte = byteOffset(grapheme_index + grapheme_count);

    if (begin_byte == end_byte && replacement.empty()) {
        return;
    }

    auto updated = utf8();
    updated.replace(begin_byte, end_byte - begin_byte, replacement);

    rebuild(std::move(updated));
}

void GraphemeText::clear() {
    rebuild(std::string{});
}

auto GraphemeText::grapheme(size_type grapheme_index) const -> std::string_view {
    const auto begin = checkedByteOffset(grapheme_index);
    const auto end = byteOffset(grapheme_index + 1);

    if (end == npos) {
        throw std::out_of_range("GraphemeText grapheme index is out of range");
    }

    return {utf8().data() + begin, end - begin};
}

auto GraphemeText::checkedByteOffset(size_type grapheme_index) const -> size_type {
    const auto offset = byteOffset(grapheme_index);

    if (offset == npos) {
        throw std::out_of_range("GraphemeText grapheme index is out of range");
    }

    return offset;
}

auto GraphemeText::graphemeIndexAtOrAfterByte(size_type byte_offset) const noexcept -> size_type {
    if (byte_offset >= byteLength()) {
        return graphemeCount();
    }

    const auto& offsets = boundaries();
    const auto iterator = std::lower_bound(offsets.begin(), offsets.end(), byte_offset);

    return static_cast<size_type>(std::distance(offsets.begin(), iterator));
}

void GraphemeText::rebuild(std::string updated) {
    auto replacement = std::make_shared<State>(std::move(updated));

    // Validation and allocation finish before the current state is released.
    // Other copies retain the old immutable state; this object alone advances.
    state_ = std::move(replacement);
}

} // namespace Grain::Text
