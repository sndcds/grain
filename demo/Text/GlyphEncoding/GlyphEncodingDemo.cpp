#include <grain/String/StringUtf8.hpp>

#include <grain/Text/Unicode/GraphemeSegmenter.hpp>
#include <grain/Text/GlyphDictionary.hpp>
#include <grain/Text/GlyphEncoder.hpp>
#include <grain/Text/GlyphDecoder.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

using namespace Grain;
using namespace Grain::Text;
namespace fs = std::filesystem;


//------------------------------------------------------------------------------
// Statistics
//------------------------------------------------------------------------------

struct TestStatistics {
    std::size_t filesTested = 0;
    std::size_t filesPassed = 0;
    std::size_t filesFailed = 0;
    std::size_t filesSkipped = 0;

    std::size_t originalBytes = 0;
    std::size_t encodedBytes = 0;
    std::size_t graphemes = 0;
    std::size_t dictionaryPages = 0;
};


//------------------------------------------------------------------------------
// File loading
//------------------------------------------------------------------------------

[[nodiscard]] auto readFile(
    const fs::path& path
) -> std::string {

    std::ifstream file(path, std::ios::binary);

    if (!file) {
        throw std::runtime_error(
            "Cannot open input file: " + path.string()
        );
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
        throw std::runtime_error(
            "Invalid intermediate encoding"
        );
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
// Round-trip verification
//------------------------------------------------------------------------------

[[nodiscard]] auto verifyRoundTrip(
    std::string_view original,
    std::string_view decoded
) -> bool {

    if (original == decoded) {
        std::cout << "Round-trip: SUCCESS\n";
        std::cout << "Byte comparison: identical\n";
        return true;
    }

    std::cout << "Round-trip: FAILED\n";

    const std::size_t commonSize = std::min(
        original.size(),
        decoded.size()
    );

    std::size_t mismatch = 0;

    while (
        mismatch < commonSize &&
        original[mismatch] == decoded[mismatch]
    ) {
        ++mismatch;
    }

    std::cout << "First mismatch at byte: " << mismatch << '\n';

    if (mismatch < original.size()) {
        std::cout
            << "Original byte: 0x"
            << std::hex
            << std::setw(2)
            << std::setfill('0')
            << static_cast<unsigned int>(
                static_cast<unsigned char>(original[mismatch])
            )
            << std::dec
            << '\n';
    } else {
        std::cout << "Original: end of data\n";
    }

    if (mismatch < decoded.size()) {
        std::cout
            << "Decoded byte:  0x"
            << std::hex
            << std::setw(2)
            << std::setfill('0')
            << static_cast<unsigned int>(
                static_cast<unsigned char>(decoded[mismatch])
            )
            << std::dec
            << '\n';
    } else {
        std::cout << "Decoded: end of data\n";
    }

    std::cout << "Original bytes: " << original.size() << '\n';
    std::cout << "Decoded bytes:  " << decoded.size() << '\n';

    return false;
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
            std::cout << '\n';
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
// Test one file
//------------------------------------------------------------------------------

[[nodiscard]] auto testFile(
    const fs::path& path,
    TestStatistics& statistics,
    bool verbose
) -> bool {

    try {

        const std::string source = readFile(path);

        // Validate UTF-8.

        std::size_t invalidByte = StringUtf8::npos;

        if (!StringUtf8::isValid(source, &invalidByte)) {

            throw std::runtime_error(
                "Invalid UTF-8 at byte " +
                std::to_string(invalidByte)
            );
        }


        // Segment graphemes.

        const GraphemeSegmenter segmenter{source};


        // Build dictionary and encode.

        GlyphDictionary dictionary;

        const auto encoded = encodeText(
            source,
            dictionary
        );


        // Decode and reconstruct.

        const std::string decoded = decodeText(
            encoded,
            dictionary
        );


        // Verify exact byte-for-byte reconstruction.

        const bool identical = source == decoded;


        // Update statistics.

        ++statistics.filesTested;

        statistics.originalBytes += source.size();
        statistics.encodedBytes += encoded.size();
        statistics.graphemes += segmenter.count();
        statistics.dictionaryPages += dictionary.pageCount();

        if (identical) {
            ++statistics.filesPassed;
        } else {
            ++statistics.filesFailed;
        }


        // Detailed output for single-file mode.

        if (verbose) {

            std::cout << "Input file: " << path.string() << '\n';
            std::cout << "UTF-8 bytes: " << source.size() << '\n';

            std::cout
                << "Graphemes: "
                << segmenter.count()
                << '\n';

            std::cout
                << "Dictionary pages: "
                << dictionary.pageCount()
                << '\n';

            std::cout
                << "Encoded bytes: "
                << encoded.size()
                << '\n';

            if (!source.empty()) {

                const double ratio =
                    static_cast<double>(encoded.size()) /
                    static_cast<double>(source.size());

                std::cout
                    << "Encoded/original ratio: "
                    << std::fixed
                    << std::setprecision(3)
                    << ratio
                    << '\n';

                std::cout
                    << "Size reduction: "
                    << std::setprecision(2)
                    << (1.0 - ratio) * 100.0
                    << "%\n";
            }

            printEncodedBytes(encoded);

            std::cout << "Decoded bytes: " << decoded.size() << '\n';

            verifyRoundTrip(source, decoded);
        }

        return identical;

    } catch (const std::exception& exception) {

        ++statistics.filesFailed;

        if (verbose) {
            std::cerr
                << "Error: "
                << exception.what()
                << '\n';
        }

        return false;
    }
}


//------------------------------------------------------------------------------
// Directory testing
//------------------------------------------------------------------------------

void testDirectory(
    const fs::path& directory,
    TestStatistics& statistics
) {

    for (
        const auto& entry :
        fs::recursive_directory_iterator(
            directory,
            fs::directory_options::skip_permission_denied
        )
    ) {

        if (!entry.is_regular_file()) {
            continue;
        }

        testFile(
            entry.path(),
            statistics,
            false
        );
    }
}


//------------------------------------------------------------------------------
// Summary
//------------------------------------------------------------------------------

void printSummary(
    const TestStatistics& statistics
) {

    std::cout << "\n";
    std::cout << "========================================\n";
    std::cout << "             TEST SUMMARY\n";
    std::cout << "========================================\n";

    std::cout
        << "Files tested:       "
        << statistics.filesTested
        << '\n';

    std::cout
        << "Files passed:       "
        << statistics.filesPassed
        << '\n';

    std::cout
        << "Files failed:       "
        << statistics.filesFailed
        << '\n';

    std::cout
        << "Files skipped:      "
        << statistics.filesSkipped
        << '\n';

    std::cout << "----------------------------------------\n";

    std::cout
        << "Total graphemes:    "
        << statistics.graphemes
        << '\n';

    std::cout
        << "Dictionary pages:   "
        << statistics.dictionaryPages
        << '\n';

    std::cout
        << "Original bytes:     "
        << statistics.originalBytes
        << '\n';

    std::cout
        << "Encoded bytes:      "
        << statistics.encodedBytes
        << '\n';

    std::cout << "----------------------------------------\n";

    if (statistics.originalBytes > 0) {

        const double ratio =
            static_cast<double>(statistics.encodedBytes) /
            static_cast<double>(statistics.originalBytes);

        const double reduction = (1.0 - ratio) * 100.0;

        std::cout
            << "Encoded/original:   "
            << std::fixed
            << std::setprecision(3)
            << ratio
            << '\n';

        std::cout
            << "Size reduction:     "
            << std::setprecision(2)
            << reduction
            << "%\n";

        std::cout
            << "Bytes saved:        "
            << static_cast<std::int64_t>(
                statistics.originalBytes
            ) - static_cast<std::int64_t>(
                statistics.encodedBytes
            )
            << '\n';
    }

    std::cout << "========================================\n";

    if (statistics.filesFailed == 0) {
        std::cout << "RESULT: ALL TESTS PASSED\n";
    } else {
        std::cout << "RESULT: SOME TESTS FAILED\n";
    }
}


//------------------------------------------------------------------------------
// Main
//------------------------------------------------------------------------------

auto main(int argc, char* argv[]) -> int {

    try {

        if (argc < 2) {

            std::cerr
                << "Usage: glyph_encoding_demo <file-or-directory>\n";

            return 1;
        }

        const fs::path inputPath = argv[1];

        if (!fs::exists(inputPath)) {
            throw std::runtime_error(
                "Input path does not exist: " + inputPath.string()
            );
        }

        TestStatistics statistics;

        if (fs::is_directory(inputPath)) {

            // Directory mode: test all files recursively.

            testDirectory(
                inputPath,
                statistics
            );

            printSummary(statistics);

            return statistics.filesFailed == 0 ? 0 : 2;
        }


        // Single-file mode: detailed output.

        testFile(
            inputPath,
            statistics,
            true
        );

        return statistics.filesFailed == 0 ? 0 : 2;

    } catch (const std::exception& exception) {

        std::cerr
            << "Error: "
            << exception.what()
            << '\n';

        return 1;
    }
}
