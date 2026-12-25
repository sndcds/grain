#include <catch2/catch_test_macros.hpp>

#include <grain/Text/Utf16Map.hpp>

#include <string>

using namespace Grain;
using namespace Grain::Text;

TEST_CASE("Utf16Map maps UTF-8 boundaries in both directions", "[Text][Utf16Map]") {
    const Utf16Map map("Aé😀B");

    CHECK(map.utf16Length() == 5);

    CHECK(map.utf16OffsetAtByteOffset(0) == 0);
    CHECK(map.utf16OffsetAtByteOffset(1) == 1);
    CHECK(map.utf16OffsetAtByteOffset(2) == Utf16Map::npos);
    CHECK(map.utf16OffsetAtByteOffset(3) == 2);
    CHECK(map.utf16OffsetAtByteOffset(4) == Utf16Map::npos);
    CHECK(map.utf16OffsetAtByteOffset(7) == 4);
    CHECK(map.utf16OffsetAtByteOffset(8) == 5);
    CHECK(map.utf16OffsetAtByteOffset(9) == Utf16Map::npos);

    CHECK(map.byteOffsetAtUtf16Offset(0) == 0);
    CHECK(map.byteOffsetAtUtf16Offset(1) == 1);
    CHECK(map.byteOffsetAtUtf16Offset(2) == 3);
    CHECK(map.byteOffsetAtUtf16Offset(3) == Utf16Map::npos);
    CHECK(map.byteOffsetAtUtf16Offset(4) == 7);
    CHECK(map.byteOffsetAtUtf16Offset(5) == 8);
    CHECK(map.byteOffsetAtUtf16Offset(6) == Utf16Map::npos);
}

TEST_CASE("Utf16Map handles combining sequences and empty input", "[Text][Utf16Map]") {
    const Utf16Map combining("a\u0301");
    CHECK(combining.utf16Length() == 2);
    CHECK(combining.utf16OffsetAtByteOffset(0) == 0);
    CHECK(combining.utf16OffsetAtByteOffset(1) == 1);
    CHECK(combining.utf16OffsetAtByteOffset(3) == 2);
    CHECK(combining.byteOffsetAtUtf16Offset(2) == 3);

    const Utf16Map empty("");
    CHECK(empty.utf16Length() == 0);
    CHECK(empty.utf16OffsetAtByteOffset(0) == 0);
    CHECK(empty.byteOffsetAtUtf16Offset(0) == 0);
    CHECK(empty.byteOffsetAtUtf16Offset(1) == Utf16Map::npos);
}

TEST_CASE("Utf16Map treats malformed bytes as deterministic single units", "[Text][Utf16Map]") {
    const std::string invalid{static_cast<char>(0xC3), static_cast<char>(0x28)};
    const Utf16Map map(invalid);

    CHECK(map.utf16Length() == 2);
    CHECK(map.utf16OffsetAtByteOffset(0) == 0);
    CHECK(map.utf16OffsetAtByteOffset(1) == 1);
    CHECK(map.utf16OffsetAtByteOffset(2) == 2);
    CHECK(map.byteOffsetAtUtf16Offset(0) == 0);
    CHECK(map.byteOffsetAtUtf16Offset(1) == 1);
    CHECK(map.byteOffsetAtUtf16Offset(2) == 2);
}
