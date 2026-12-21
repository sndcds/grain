
#include <grain/Text/GraphemeTranscoder.hpp>
#include <grain/Text/GlyphDictionary.hpp>
#include <grain/Text/Unicode/GraphemeSegmenter.hpp>

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace Grain::Text;
using Clock = std::chrono::steady_clock;

struct Paragraph {
    std::string_view text;
};

struct BenchmarkResult {
    std::size_t paragraph_count = 0;
    std::size_t grapheme_count = 0;
    std::size_t input_bytes = 0;
    std::size_t encoded_bytes = 0;

    Clock::duration encode_time{};
    Clock::duration decode_time{};

    bool valid = true;
};

[[nodiscard]]
auto readFile(const std::filesystem::path& path) -> std::string {
    std::ifstream file{path, std::ios::binary};

    if (!file) {
        throw std::runtime_error("Could not open input file: " + path.string());
    }

    return {
        std::istreambuf_iterator<char>{file},
        std::istreambuf_iterator<char>{}
    };
}

[[nodiscard]]
auto isBlankLine(std::string_view line) -> bool {
    if (!line.empty() && line.back() == '\r') {
        line.remove_suffix(1);
    }

    for (const char character : line) {
        if (character != ' ' && character != '\t') {
            return false;
        }
    }

    return true;
}

void printDuration(std::string_view label, Clock::duration duration) {
    const auto microseconds =
        std::chrono::duration<double, std::micro>{duration}.count();

    std::cout << std::left << std::setw(18) << label
              << std::right << std::fixed << std::setprecision(2)
              << microseconds << " us\n";
}


[[nodiscard]]
auto processFile(std::string_view input) -> bool {
    GlyphDictionary dictionary;

    std::string reconstructed;
    reconstructed.reserve(input.size());

    BenchmarkResult total;

    std::size_t paragraph_number = 0;
    std::size_t position = 0;

    while (position < input.size()) {
        const auto paragraph_start = position;

        // Find the next line ending.
        while (
            position < input.size() &&
            input[position] != '\n' &&
            input[position] != '\r'
        ) {
            ++position;
        }

        // Exclude the line ending from the paragraph.
        const auto paragraph = input.substr(
            paragraph_start,
            position - paragraph_start
        );

        // Preserve the line ending separately.
        const auto line_ending_start = position;

        if (position < input.size()) {
            if (
                input[position] == '\r' &&
                position + 1 < input.size() &&
                input[position + 1] == '\n'
            ) {
                position += 2;
            }
            else {
                ++position;
            }
        }

        const auto line_ending = input.substr(
            line_ending_start,
            position - line_ending_start
        );

        const GraphemeSegmenter segmenter{paragraph};

        // Encode.
        const auto encode_start = Clock::now();

        const auto encoded = GraphemeTranscoder::encode(
            paragraph,
            dictionary
        );

        const auto encode_end = Clock::now();

        // Decode.
        const auto decode_start = Clock::now();

        const auto decoded = GraphemeTranscoder::decode(
            encoded,
            dictionary
        );

        const auto decode_end = Clock::now();

        const bool paragraph_valid =
            decoded.valid &&
            decoded.bytes_consumed == encoded.size() &&
            decoded.utf8 == paragraph;

        // Reconstruct the original input, including its line ending.
        reconstructed.append(decoded.utf8);
        reconstructed.append(line_ending);

        ++paragraph_number;

        total.paragraph_count++;
        total.grapheme_count += segmenter.count();
        total.input_bytes += paragraph.size();
        total.encoded_bytes += encoded.size();
        total.encode_time += encode_end - encode_start;
        total.decode_time += decode_end - decode_start;
        total.valid = total.valid && paragraph_valid;

        std::cout << "\nParagraph " << paragraph_number << '\n';
        std::cout << "----------------------------------------\n";

        std::cout << "Graphemes:        " << segmenter.count() << '\n';
        std::cout << "UTF-8 bytes:      " << paragraph.size() << '\n';
        std::cout << "Encoded bytes:    " << encoded.size() << '\n';

        if (!paragraph.empty()) {
            const auto ratio =
                100.0 * static_cast<double>(encoded.size()) /
                static_cast<double>(paragraph.size());

            std::cout << "Size ratio:       "
                      << std::fixed << std::setprecision(2)
                      << ratio << "%\n";
        }

        printDuration("Encoding:", encode_end - encode_start);
        printDuration("Decoding:", decode_end - decode_start);

        std::cout << "Round trip:       "
                  << (paragraph_valid ? "OK" : "FAILED") << '\n';

        std::cout << "Line ending:      ";

        if (line_ending == "\r\n") {
            std::cout << "CRLF\n";
        }
        else if (line_ending == "\r") {
            std::cout << "CR\n";
        }
        else if (line_ending == "\n") {
            std::cout << "LF\n";
        }
        else {
            std::cout << "EOF\n";
        }
    }

    std::cout << "\n========================================\n";
    std::cout << "Total\n";
    std::cout << "========================================\n";

    std::cout << "Paragraphs:       " << total.paragraph_count << '\n';
    std::cout << "Graphemes:        " << total.grapheme_count << '\n';
    std::cout << "UTF-8 bytes:      " << total.input_bytes << '\n';
    std::cout << "Encoded bytes:    " << total.encoded_bytes << '\n';
    std::cout << "Dictionary pages: " << dictionary.pageCount() << '\n';

    if (total.input_bytes > 0) {
        const auto ratio =
            100.0 * static_cast<double>(total.encoded_bytes) /
            static_cast<double>(total.input_bytes);

        std::cout << "Size ratio:       "
                  << std::fixed << std::setprecision(2)
                  << ratio << "%\n";
    }

    printDuration("Total encoding:", total.encode_time);
    printDuration("Total decoding:", total.decode_time);

    const bool complete_match = reconstructed == input;

    std::cout << "\nFull file comparison: "
              << (complete_match ? "IDENTICAL" : "DIFFERENT")
              << '\n';

    return total.valid && complete_match;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: GraphemeTranscoderDemo <input-file>\n";
        return 1;
    }

    try {
        const auto input = readFile(argv[1]);

        std::cout << "Grapheme Transcoder Benchmark\n";
        std::cout << "Input: " << argv[1] << '\n';
        std::cout << "File size: " << input.size() << " bytes\n";

        return processFile(input) ? 0 : 2;
    }
    catch (const std::exception& exception) {
        std::cerr << "Error: " << exception.what() << '\n';
        return 1;
    }
}
