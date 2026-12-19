
#include <grain/String/StringUtf8.hpp>

#include <grain/Text/Unicode/GraphemeSegmenter.hpp>
#include <grain/Text/GlyphDictionary.hpp>
#include <grain/Text/GlyphEncoder.hpp>
#include <grain/Text/GlyphDecoder.hpp>

#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

using namespace Grain;
using namespace Grain::Text;


//------------------------------------------------------------------------------
// File loading
//------------------------------------------------------------------------------

[[nodiscard]] auto readFile(
    const std::string& path
) -> std::string {

    std::ifstream file(path, std::ios::binary);

    if (!file) {
        throw std::runtime_error("Cannot open input file: " + path);
    }

    return {
        std::istreambuf_iterator<char>(file),
        std::istreambuf_iterator<char>()
    };
}


//------------------------------------------------------------------------------
// UTF-8 encoding
//------------------------------------------------------------------------------

[[nodiscard]] auto encodeText(
    std::string_view text,
    GlyphDictionary& dictionary
) -> std::vector<std::uint8_t> {

    const GraphemeSegmenter segmenter{text};

    std::vector<GlyphReference> references;
    references.reserve(segmenter.count());

    for (std::size_t i = 0; i < segmenter.count(); ++i) {

        const std::size_t begin = segmenter.byteOffset(i);
        const std::size_t end = segmenter.byteOffset(i + 1);

        const std::string_view grapheme = text.substr(
            begin,
            end - begin
        );

        references.push_back(
            dictionary.intern(grapheme)
        );
    }

    return GlyphEncoder::encode(references);
}


//------------------------------------------------------------------------------
// Intermediate decoding
//------------------------------------------------------------------------------

[[nodiscard]] auto decodeText(
    const std::vector<std::uint8_t>& encoded,
    const GlyphDictionary& dictionary
) -> std::string {

    const auto result = GlyphDecoder::decode(encoded);

    if (!result.valid) {
        throw std::runtime_error("Invalid intermediate encoding");
    }

    std::string decoded;

    for (const auto& reference : result.glyphs) {

        const std::string_view grapheme = dictionary.glyph(reference);

        if (grapheme.empty()) {
            throw std::runtime_error(
                "Invalid glyph reference: page " +
                std::to_string(reference.page_id) +
                ", index " +
                std::to_string(reference.glyph_index)
            );
        }

        decoded.append(grapheme);
    }

    return decoded;
}


//------------------------------------------------------------------------------
// Output
//------------------------------------------------------------------------------

void printEncodedBytes(
    const std::vector<std::uint8_t>& bytes
) {

    std::cout << "\nIntermediate encoding:\n";

    for (std::size_t i = 0; i < bytes.size(); ++i) {

        if (i % 16 == 0) {
            std::cout << "\n";
        }

        std::cout
            << std::hex
            << std::setw(2)
            << std::setfill('0')
            << static_cast<unsigned int>(bytes[i])
            << ' ';
    }

    std::cout << std::dec << "\n\n";
}


//------------------------------------------------------------------------------
// Main
//------------------------------------------------------------------------------

auto main(int argc, char* argv[]) -> int {

    try {

        if (argc < 2) {
            std::cerr
                << "Usage: glyph_encoding_demo <input-file>\n";

            return 1;
        }


        // Load input.
        const std::string source = readFile(argv[1]);

        std::cout << "Input file: " << argv[1] << "\n";
        std::cout << "UTF-8 bytes: " << source.size() << "\n";


        // Validate UTF-8.
        std::size_t invalid_byte = StringUtf8::npos;

        if (!StringUtf8::isValid(source, &invalid_byte)) {

            std::cerr
                << "Invalid UTF-8 at byte "
                << invalid_byte
                << "\n";

            return 1;
        }


        // Segment graphemes.
        const GraphemeSegmenter segmenter{source};

        std::cout
            << "Graphemes: "
            << segmenter.count()
            << "\n";


        // Build dictionary and encode.
        GlyphDictionary dictionary;

        const auto encoded = encodeText(
            source,
            dictionary
        );


        // Display encoding statistics.
        std::cout
            << "Dictionary pages: "
            << dictionary.pageCount()
            << "\n";

        std::cout
            << "Encoded bytes: "
            << encoded.size()
            << "\n";

        if (!source.empty()) {

            const double ratio =
                static_cast<double>(encoded.size()) /
                static_cast<double>(source.size());

            std::cout
                << "Encoded/original ratio: "
                << std::fixed
                << std::setprecision(3)
                << ratio
                << "\n";
        }


        // Display intermediate byte stream.
        printEncodedBytes(encoded);


        // Decode and reconstruct.
        const std::string decoded = decodeText(
            encoded,
            dictionary
        );


        // Verify.
        const bool identical = decoded == source;

        std::cout
            << "Decoded bytes: "
            << decoded.size()
            << "\n";

        std::cout
            << "Round-trip: "
            << (identical ? "SUCCESS" : "FAILED")
            << "\n";

        return identical ? 0 : 2;

    } catch (const std::exception& exception) {

        std::cerr
            << "Error: "
            << exception.what()
            << "\n";

        return 1;
    }
}
