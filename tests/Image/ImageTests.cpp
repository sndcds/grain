#include <grain/Image/Image.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

using namespace Grain;

TEST_CASE("Image moves transfer pixels and empty the source", "[Image]") {
    Image source;
    REQUIRE(source.create(2, 1, 4, Image::PixelType::UInt8));
    REQUIRE(source.setPixel(0, 0, 0, std::uint8_t{255}));
    REQUIRE(source.setPixel(0, 0, 3, std::uint8_t{255}));
    REQUIRE(source.setPixel(1, 0, 1, std::uint8_t{255}));
    REQUIRE(source.setPixel(1, 0, 3, std::uint8_t{255}));

    Image moved(std::move(source));
    CHECK_FALSE(source.isUsable());
    REQUIRE(moved.isUsable());
    CHECK(moved.pixel<std::uint8_t>(0, 0, 0) == 255);
    CHECK(moved.pixel<std::uint8_t>(1, 0, 1) == 255);

    Image assigned;
    assigned = std::move(moved);
    CHECK_FALSE(moved.isUsable());
    REQUIRE(assigned.isUsable());
    CHECK(assigned.pixel<std::uint8_t>(0, 0, 0) == 255);
    CHECK(assigned.pixel<std::uint8_t>(1, 0, 1) == 255);
}

TEST_CASE("Image freeze requires usable owned pixels", "[Image]") {
    Image image;
    CHECK_FALSE(image.freeze());
    REQUIRE(image.create(1, 1, 4, Image::PixelType::UInt8));
    CHECK(image.freeze());

    std::vector<std::uint8_t> bytes{255, 0, 0, 255};
    Image borrowed;
    REQUIRE(borrowed.wrap(1, 1, 4, Image::PixelType::UInt8, bytes.data(), bytes.size()));
    CHECK_FALSE(borrowed.freeze());
}

TEST_CASE("Image rejects wraps overlapping its owned allocation", "[Image]") {
    Image base_image;
    REQUIRE(base_image.create(2, 1, 4, Image::PixelType::UInt8));
    auto* base = base_image.mutPixelData();
    base[0] = 42;
    CHECK_FALSE(
        base_image.wrap(2, 1, 4, Image::PixelType::UInt8, base, base_image.pixelDataSize())
    );
    CHECK(base_image.isUsable());
    CHECK(base_image.ownsPixelData());
    CHECK(base_image.pixelData() == base);
    CHECK(base[0] == 42);

    Image interior_image;
    REQUIRE(interior_image.create(2, 1, 4, Image::PixelType::UInt8));
    auto* interior = interior_image.mutPixelData();
    interior[0] = 42;
    CHECK_FALSE(interior_image.wrap(
        1,
        1,
        4,
        Image::PixelType::UInt8,
        interior + 1,
        interior_image.pixelDataSize() - 1
    ));
    CHECK(interior_image.isUsable());
    CHECK(interior_image.ownsPixelData());
    CHECK(interior_image.pixelData() == interior);
    CHECK(interior[0] == 42);
}

#if defined(__APPLE__) && defined(__MACH__)

namespace {

class ScopedCGImage {
  public:
    explicit ScopedCGImage(CGImageRef image) : image_(image) {
        if (image_ != nullptr) {
            CGImageRetain(image_);
        }
    }

    ~ScopedCGImage() {
        if (image_ != nullptr) {
            CGImageRelease(image_);
        }
    }

    ScopedCGImage(const ScopedCGImage&) = delete;
    auto operator=(const ScopedCGImage&) -> ScopedCGImage& = delete;

    [[nodiscard]] auto get() const noexcept -> CGImageRef {
        return image_;
    }

  private:
    CGImageRef image_;
};

auto providerBytes(CGImageRef image) -> std::vector<std::uint8_t> {
    if (image == nullptr) {
        return {};
    }

    CGDataProviderRef provider = CGImageGetDataProvider(image);
    if (provider == nullptr) {
        return {};
    }

    CFDataRef data = CGDataProviderCopyData(provider);
    if (data == nullptr) {
        return {};
    }

    const auto* bytes = CFDataGetBytePtr(data);
    const auto length = static_cast<std::size_t>(CFDataGetLength(data));
    std::vector<std::uint8_t> result;
    if (bytes != nullptr && length > 0) {
        result.assign(bytes, bytes + length);
    }
    CFRelease(data);
    return result;
}

void setRGBA(Image& image, std::uint8_t red, std::uint8_t green, std::uint8_t blue) {
    auto* pixels = image.mutPixelData();
    pixels[0] = red;
    pixels[1] = green;
    pixels[2] = blue;
    pixels[3] = 255;
}

} // namespace

TEST_CASE(
    "Image mutable access invalidates cached CGImages but retained snapshots stay valid",
    "[Image][macOS]"
) {
    Image image;
    REQUIRE(image.create(1, 1, 4, Image::PixelType::UInt8));
    setRGBA(image, 255, 0, 0);

    CGImageRef first = image.macos_cgImageRef();
    REQUIRE(first != nullptr);
    ScopedCGImage retained_first(first);
    CHECK((providerBytes(first) == std::vector<std::uint8_t>{255, 0, 0, 255}));

    REQUIRE(image.setPixel(0, 0, 0, std::uint8_t{0}));
    REQUIRE(image.setPixel(0, 0, 2, std::uint8_t{255}));
    CGImageRef second = image.macos_cgImageRef();
    REQUIRE(second != nullptr);
    CHECK((providerBytes(second) == std::vector<std::uint8_t>{0, 0, 255, 255}));
    CHECK((providerBytes(retained_first.get()) == std::vector<std::uint8_t>{255, 0, 0, 255}));

    auto* pixels = image.mutPixelData();
    pixels[1] = 255;
    pixels[2] = 0;
    CGImageRef third = image.macos_cgImageRef();
    REQUIRE(third != nullptr);
    CHECK((providerBytes(third) == std::vector<std::uint8_t>{0, 255, 0, 255}));
    CHECK((providerBytes(retained_first.get()) == std::vector<std::uint8_t>{255, 0, 0, 255}));
}

TEST_CASE(
    "Image freeze snapshots current bytes and mutable access invalidates",
    "[Image][macOS]"
) {
    Image image;
    REQUIRE(image.create(1, 1, 4, Image::PixelType::UInt8));
    setRGBA(image, 255, 0, 0);
    auto* escaped = image.mutPixelData();
    CGImageRef initial = image.macos_cgImageRef();
    REQUIRE(initial != nullptr);
    ScopedCGImage retained_initial(initial);

    // Freeze must capture writes made since the previous cache build.
    escaped[0] = 0;
    escaped[2] = 255;
    REQUIRE(image.freeze());
    CGImageRef frozen = image.macos_cgImageRef();
    REQUIRE(frozen != nullptr);
    CHECK((providerBytes(frozen) == std::vector<std::uint8_t>{0, 0, 255, 255}));
    CHECK(image.macos_cgImageRef() == frozen);
    ScopedCGImage retained_frozen(frozen);

    REQUIRE(image.setPixel(0, 0, 1, std::uint8_t{255}));
    CGImageRef updated = image.macos_cgImageRef();
    REQUIRE(updated != nullptr);
    CHECK((providerBytes(updated) == std::vector<std::uint8_t>{0, 255, 255, 255}));
    CHECK((providerBytes(retained_frozen.get()) == std::vector<std::uint8_t>{0, 0, 255, 255}));
    CHECK((providerBytes(retained_initial.get()) == std::vector<std::uint8_t>{255, 0, 0, 255}));
}

TEST_CASE("Image detects writes through escaped pointers", "[Image][macOS]") {
    Image image;
    REQUIRE(image.create(1, 1, 4, Image::PixelType::UInt8));
    setRGBA(image, 255, 0, 0);
    auto* escaped = image.mutPixelData();

    CGImageRef first = image.macos_cgImageRef();
    REQUIRE(first != nullptr);
    ScopedCGImage retained_first(first);

    escaped[0] = 0;
    escaped[2] = 255;
    CGImageRef second = image.macos_cgImageRef();
    REQUIRE(second != nullptr);
    CHECK((providerBytes(second) == std::vector<std::uint8_t>{0, 0, 255, 255}));
    CHECK((providerBytes(retained_first.get()) == std::vector<std::uint8_t>{255, 0, 0, 255}));
    CHECK(image.macos_cgImageRef() == second);
}

TEST_CASE("Image detects direct borrowed-buffer mutations", "[Image][macOS]") {
    std::vector<std::uint8_t> bytes{255, 0, 0, 255};
    Image image;
    REQUIRE(image.wrap(1, 1, 4, Image::PixelType::UInt8, bytes.data(), bytes.size()));

    CGImageRef first = image.macos_cgImageRef();
    REQUIRE(first != nullptr);
    ScopedCGImage retained_first(first);

    bytes[0] = 0;
    bytes[2] = 255;
    CGImageRef second = image.macos_cgImageRef();
    REQUIRE(second != nullptr);
    CHECK((providerBytes(second) == std::vector<std::uint8_t>{0, 0, 255, 255}));
    CHECK((providerBytes(retained_first.get()) == std::vector<std::uint8_t>{255, 0, 0, 255}));

    bytes[1] = 255;
    bytes[2] = 0;
    CGImageRef third = image.macos_cgImageRef();
    REQUIRE(third != nullptr);
    CHECK((providerBytes(third) == std::vector<std::uint8_t>{0, 255, 0, 255}));
    CHECK((providerBytes(retained_first.get()) == std::vector<std::uint8_t>{255, 0, 0, 255}));
    CHECK(image.macos_cgImageRef() == third);
}

TEST_CASE("Image storage replacement invalidates cached CGImages", "[Image][macOS]") {
    Image image;
    REQUIRE(image.create(1, 1, 4, Image::PixelType::UInt8));
    setRGBA(image, 255, 0, 0);
    CGImageRef original = image.macos_cgImageRef();
    REQUIRE(original != nullptr);
    ScopedCGImage retained_original(original);

    REQUIRE(image.create(2, 1, 4, Image::PixelType::UInt8));
    CGImageRef created = image.macos_cgImageRef();
    REQUIRE(created != nullptr);
    CHECK(CGImageGetWidth(created) == 2);
    CHECK((providerBytes(created) == std::vector<std::uint8_t>{0, 0, 0, 0, 0, 0, 0, 0}));

    std::vector<std::uint8_t> borrowed{0, 0, 255, 255, 0, 255, 0, 255};
    REQUIRE(image.wrap(2, 1, 4, Image::PixelType::UInt8, borrowed.data(), borrowed.size()));
    CGImageRef wrapped = image.macos_cgImageRef();
    REQUIRE(wrapped != nullptr);
    CHECK(providerBytes(wrapped) == borrowed);

    image.reset();
    CHECK(image.macos_cgImageRef() == nullptr);
    CHECK((providerBytes(retained_original.get()) == std::vector<std::uint8_t>{255, 0, 0, 255}));
}

TEST_CASE("Image moves transfer or invalidate cached CGImages", "[Image][macOS]") {
    Image source;
    REQUIRE(source.create(1, 1, 4, Image::PixelType::UInt8));
    setRGBA(source, 255, 0, 0);
    CGImageRef source_image = source.macos_cgImageRef();
    REQUIRE(source_image != nullptr);
    ScopedCGImage retained_source(source_image);

    Image moved(std::move(source));
    CHECK(source.macos_cgImageRef() == nullptr);
    CHECK((providerBytes(moved.macos_cgImageRef()) == std::vector<std::uint8_t>{255, 0, 0, 255}));

    Image destination;
    REQUIRE(destination.create(1, 1, 4, Image::PixelType::UInt8));
    setRGBA(destination, 0, 0, 255);
    CGImageRef destination_image = destination.macos_cgImageRef();
    REQUIRE(destination_image != nullptr);
    ScopedCGImage retained_destination(destination_image);

    destination = std::move(moved);
    CHECK(moved.macos_cgImageRef() == nullptr);
    CHECK(
        (providerBytes(destination.macos_cgImageRef()) == std::vector<std::uint8_t>{255, 0, 0, 255})
    );
    CHECK((providerBytes(retained_destination.get()) == std::vector<std::uint8_t>{0, 0, 255, 255}));
    CHECK((providerBytes(retained_source.get()) == std::vector<std::uint8_t>{255, 0, 0, 255}));
}

#endif
