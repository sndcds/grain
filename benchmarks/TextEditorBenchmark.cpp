#include <grain/Text/TextDocument.hpp>
#include <grain/Text/TextDocumentEditor.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

using namespace Grain::Text;

int main() {
    constexpr std::size_t initial_characters = 2048;
    constexpr std::size_t insertions = 500;
    constexpr std::size_t rounds = 5;

    std::vector<double> samples;
    samples.reserve(rounds);
    std::size_t checksum = 0;

    for (std::size_t round = 0; round < rounds; ++round) {
        TextDocument document;
        document.assign(std::string(initial_characters, 'A'));

        TextDocumentEditor editor(document);
        auto position = TextPosition{0, initial_characters};

        const auto start = std::chrono::steady_clock::now();

        for (std::size_t index = 0; index < insertions; ++index) {
            position = editor.insertText(position, "x");
        }

        const auto end = std::chrono::steady_clock::now();
        const std::chrono::duration<double, std::milli> elapsed = end - start;
        samples.push_back(elapsed.count());
        checksum += document.plainText().size();
    }

    std::sort(samples.begin(), samples.end());

    std::cout << std::fixed << std::setprecision(3) << "initial_characters=" << initial_characters
              << '\n'
              << "insertions=" << insertions << '\n'
              << "median_ms=" << samples[samples.size() / 2] << '\n'
              << "checksum=" << checksum << '\n';

    return 0;
}
