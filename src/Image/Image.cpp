
#include <grain/Image/Image.hpp>

#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <utility>


namespace Grain {

namespace {

[[nodiscard]]
auto bytesPerComponent(Image::PixelType pixel_type) noexcept -> size_t {
    switch (pixel_type) {
        case Image::PixelType::UInt8:
            return sizeof(uint8_t);

        case Image::PixelType::UInt16:
            return sizeof(uint16_t);

        case Image::PixelType::UInt32:
            return sizeof(uint32_t);

        case Image::PixelType::Float32:
            return sizeof(float);
    }

    return 0;
}

[[nodiscard]]
auto checkedMultiply(size_t a, size_t b, size_t& result) noexcept -> bool {
    if (a != 0 && b > std::numeric_limits<size_t>::max() / a) {
        return false;
    }

    result = a * b;
    return true;
}

[[nodiscard]]
auto calculateRowBytes(
    uint32_t width,
    uint8_t components_per_pixel,
    Image::PixelType pixel_type,
    size_t& result
) noexcept -> bool {
    const size_t component_size = bytesPerComponent(pixel_type);

    if (width == 0 ||
        components_per_pixel == 0 ||
        components_per_pixel > 4 ||
        component_size == 0) {
        return false;
    }

    size_t bytes_per_pixel = 0;

    if (!checkedMultiply(
            component_size,
            static_cast<size_t>(components_per_pixel),
            bytes_per_pixel)) {
        return false;
    }

    return checkedMultiply(
        static_cast<size_t>(width),
        bytes_per_pixel,
        result);
}

[[nodiscard]]
auto calculateDataSpan(
    uint32_t height,
    size_t row_stride,
    size_t row_bytes,
    size_t& result
) noexcept -> bool {
    if (height == 0 || row_stride < row_bytes) {
        return false;
    }

    size_t preceding_rows = 0;

    if (!checkedMultiply(
            static_cast<size_t>(height - 1),
            row_stride,
            preceding_rows)) {
        return false;
    }

    if (row_bytes >
        std::numeric_limits<size_t>::max() - preceding_rows) {
        return false;
    }

    result = preceding_rows + row_bytes;
    return true;
}

} // namespace


//------------------------------------------------------------------------------
//  Construction.
//------------------------------------------------------------------------------

Image::Image(Image&& other) noexcept
    : owned_data_(std::move(other.owned_data_)),
      data_(other.data_),
      width_(other.width_),
      height_(other.height_),
      components_per_pixel_(other.components_per_pixel_),
      pixel_type_(other.pixel_type_),
      storage_mode_(other.storage_mode_),
      frozen_(other.frozen_),
      row_stride_(other.row_stride_),
      data_size_(other.data_size_) {
#if defined(__APPLE__) && defined(__MACH__)
    cg_image_ref_ = other.cg_image_ref_;
    cg_image_data_ = other.cg_image_data_;
    other.cg_image_ref_ = nullptr;
    other.cg_image_data_ = nullptr;
#endif

    other.data_ = nullptr;
    other.width_ = 0;
    other.height_ = 0;
    other.components_per_pixel_ = 0;
    other.pixel_type_ = PixelType::UInt8;
    other.storage_mode_ = StorageMode::Empty;
    other.frozen_ = false;
    other.row_stride_ = 0;
    other.data_size_ = 0;
}


Image::~Image() noexcept {

#if defined(__APPLE__) && defined(__MACH__)
    macos_releaseCGImageRef();
#endif
}


auto Image::operator = (Image&& other) noexcept -> Image& {
    if (this == &other) {
        return *this;
    }

    invalidateCGImageCache();

#if defined(__APPLE__) && defined(__MACH__)
    cg_image_ref_ = other.cg_image_ref_;
    cg_image_data_ = other.cg_image_data_;
    other.cg_image_ref_ = nullptr;
    other.cg_image_data_ = nullptr;
#endif

    owned_data_ = std::move(other.owned_data_);

    data_ = other.data_;
    width_ = other.width_;
    height_ = other.height_;
    components_per_pixel_ = other.components_per_pixel_;
    pixel_type_ = other.pixel_type_;
    storage_mode_ = other.storage_mode_;
    frozen_ = other.frozen_;
    row_stride_ = other.row_stride_;
    data_size_ = other.data_size_;

    other.data_ = nullptr;
    other.width_ = 0;
    other.height_ = 0;
    other.components_per_pixel_ = 0;
    other.pixel_type_ = PixelType::UInt8;
    other.storage_mode_ = StorageMode::Empty;
    other.frozen_ = false;
    other.row_stride_ = 0;
    other.data_size_ = 0;

    return *this;
}

void Image::invalidateCGImageCache() noexcept {
    frozen_ = false;
#if defined(__APPLE__) && defined(__MACH__)
    macos_releaseCGImageRef();
#endif
}


//------------------------------------------------------------------------------
//  Storage.
//------------------------------------------------------------------------------

auto Image::create(
    uint32_t width,
    uint32_t height,
    uint8_t components_per_pixel,
    PixelType pixel_type
) noexcept -> bool {
    size_t row_bytes = 0;

    if (!calculateRowBytes(
            width,
            components_per_pixel,
            pixel_type,
            row_bytes)) {
        return false;
    }

    size_t data_size = 0;

    if (!checkedMultiply(
            row_bytes,
            static_cast<size_t>(height),
            data_size)) {
        return false;
    }

    auto new_data = std::unique_ptr<uint8_t[]>(
        new (std::nothrow) uint8_t[data_size]()
    );

    if (!new_data) {
        return false;
    }



    // Commit only after validation and allocation succeed.
    invalidateCGImageCache();
    owned_data_ = std::move(new_data);
    data_ = owned_data_.get();

    width_ = width;
    height_ = height;
    components_per_pixel_ = components_per_pixel;
    pixel_type_ = pixel_type;
    storage_mode_ = StorageMode::Owned;
    row_stride_ = row_bytes;
    data_size_ = data_size;

    return true;
}

auto Image::wrap(
    uint32_t width,
    uint32_t height,
    uint8_t components_per_pixel,
    PixelType pixel_type,
    uint8_t* data,
    size_t buffer_size,
    size_t row_stride
) noexcept -> bool {
    if (data == nullptr) {
        return false;
    }

    size_t row_bytes = 0;

    if (!calculateRowBytes(
            width,
            components_per_pixel,
            pixel_type,
            row_bytes)) {
        return false;
    }

    if (row_stride == 0) {
        row_stride = row_bytes;
    }

    if (row_stride < row_bytes) {
        return false;
    }

    size_t data_span = 0;

    if (!calculateDataSpan(
            height,
            row_stride,
            row_bytes,
            data_span)) {
        return false;
    }

    if (buffer_size < data_span) {
        return false;
    }

    // Reject every overlap with our own allocation, including interior pointers. Resetting
    // owned_data_ below would otherwise free the buffer that this wrap adopts.
    if (owned_data_ != nullptr) {
        const auto owned_begin = reinterpret_cast<std::uintptr_t>(owned_data_.get());
        const auto source_begin = reinterpret_cast<std::uintptr_t>(data);
        const bool overlaps = source_begin >= owned_begin
            ? source_begin - owned_begin < data_size_
            : owned_begin - source_begin < data_span;
        if (overlaps) {
            return false;
        }
    }

    // The external buffer is borrowed, never freed by Image.
    invalidateCGImageCache();
    owned_data_.reset();
    data_ = data;

    width_ = width;
    height_ = height;
    components_per_pixel_ = components_per_pixel;
    pixel_type_ = pixel_type;
    storage_mode_ = StorageMode::Borrowed;
    row_stride_ = row_stride;
    data_size_ = data_span;

    return true;
}

void Image::reset() noexcept {
    invalidateCGImageCache();
    owned_data_.reset();

    data_ = nullptr;
    width_ = 0;
    height_ = 0;
    components_per_pixel_ = 0;
    pixel_type_ = PixelType::UInt8;
    storage_mode_ = StorageMode::Empty;
    row_stride_ = 0;
    data_size_ = 0;
}


//------------------------------------------------------------------------------
//  State.
//------------------------------------------------------------------------------

auto Image::isUsable() const noexcept -> bool {
    if (data_ == nullptr ||
        storage_mode_ == StorageMode::Empty) {
        return false;
    }

    size_t row_bytes = 0;

    if (!calculateRowBytes(
            width_,
            components_per_pixel_,
            pixel_type_,
            row_bytes)) {
        return false;
    }

    size_t required_span = 0;

    if (!calculateDataSpan(
            height_,
            row_stride_,
            row_bytes,
            required_span)) {
        return false;
    }

    return data_size_ >= required_span;
}

auto Image::ownsPixelData() const noexcept -> bool {
    return storage_mode_ == StorageMode::Owned &&
           owned_data_ != nullptr &&
           data_ == owned_data_.get();
}

auto Image::freeze() noexcept -> bool {
    if (!isUsable() || !ownsPixelData()) {
        return false;
    }

    // Capture the current bytes even if an escaped pointer changed them since
    // the previous native cache build. Later mutable Image access unfreezes.
    invalidateCGImageCache();
    frozen_ = true;
    return true;
}


//------------------------------------------------------------------------------
//  Properties.
//------------------------------------------------------------------------------


auto Image::bytesPerPixel() const noexcept -> size_t {
    size_t result = 0;

    if (!checkedMultiply(
            bytesPerComponent(pixel_type_),
            static_cast<size_t>(components_per_pixel_),
            result)) {
        return 0;
    }

    return result;
}


//------------------------------------------------------------------------------
//  Pixel Data.
//------------------------------------------------------------------------------

auto Image::rowData(uint32_t y) noexcept -> uint8_t* {
    if (!isUsable() || y >= height_) {
        return nullptr;
    }

    invalidateCGImageCache();
    return data_ + (static_cast<size_t>(y) * row_stride_);
}

auto Image::rowData(uint32_t y) const noexcept -> const uint8_t* {
    if (!isUsable() || y >= height_) {
        return nullptr;
    }

    return data_ + (static_cast<size_t>(y) * row_stride_);
}



auto Image::createGraphicContext() noexcept -> std::unique_ptr<GraphicContext> {

}


auto Image::macos_cgImageRef() const noexcept -> CGImageRef {

    if (cg_image_ref_ != nullptr) {
        if (frozen_) {
            return cg_image_ref_;
        }

        if (cg_image_data_ != nullptr && pixelData() != nullptr) {
            const size_t size = pixelDataSize();
            const auto* snapshot = CFDataGetBytePtr(cg_image_data_);
            if (snapshot != nullptr &&
                static_cast<size_t>(CFDataGetLength(cg_image_data_)) == size &&
                (size == 0 || std::memcmp(snapshot, pixelData(), size) == 0)) {
                return cg_image_ref_;
            }
        }
    }

    macos_buildCGImageRef();
    return cg_image_ref_;
}


auto Image::macos_releaseCGImageRef() const noexcept -> void {

    if (cg_image_ref_ != nullptr) {
        CGImageRelease(cg_image_ref_);
        cg_image_ref_ = nullptr;
    }
    if (cg_image_data_ != nullptr) {
        CFRelease(cg_image_data_);
        cg_image_data_ = nullptr;
    }
}


auto Image::macos_buildCGImageRef() const noexcept -> bool {

    macos_releaseCGImageRef();

    if (!isUsable() ||
        pixelData() == nullptr ||
        pixelDataSize() == 0) {
        return false;
    }

    const size_t component_count = componentsPerPixel();
    const size_t component_size = bytesPerPixel() / component_count;

    if (component_count < 1 || component_count > 4 ||
        component_size == 0) {
        return false;
    }

    // Determine the bits per component.
    size_t bits_per_component = 0;
    CGBitmapInfo bitmap_info = kCGBitmapByteOrderDefault;

    switch (pixelType()) {

        case PixelType::UInt8:
            bits_per_component = 8;
            break;

        case PixelType::UInt16:
            bits_per_component = 16;
            bitmap_info |= kCGBitmapByteOrder16Little;
            break;

        case PixelType::UInt32:
            bits_per_component = 32;
            bitmap_info |= kCGBitmapByteOrder32Little;
            break;

        case PixelType::Float32:
            bits_per_component = 32;
            bitmap_info |=
                kCGBitmapFloatComponents |
                kCGBitmapByteOrder32Little;
            break;

        default:
            return false;
    }

    // Determine the color space.
    CGColorSpaceRef color_space = nullptr;

    if (component_count <= 2) {
        color_space = CGColorSpaceCreateDeviceGray();
    }
    else {
        color_space = CGColorSpaceCreateDeviceRGB();
    }

    if (color_space == nullptr) {
        return false;
    }

    // Components 2 and 4 have an alpha channel in the last position.
    if (component_count == 2 || component_count == 4) {
        bitmap_info |= kCGImageAlphaLast;
    }
    else {
        bitmap_info |= kCGImageAlphaNone;
    }

    const size_t width = this->width();
    const size_t height = this->height();

    const size_t bytes_per_pixel = bytesPerPixel();
    const size_t bytes_per_row = bytesPerRow();

    if (width == 0 || height == 0 ||
        width > std::numeric_limits<size_t>::max() / bytes_per_pixel) {
        CGColorSpaceRelease(color_space);
        return false;
    }

    const size_t minimum_row_size = width * bytes_per_pixel;

    if (bytes_per_row < minimum_row_size ||
        height > std::numeric_limits<size_t>::max() / bytes_per_row ||
        pixelDataSize() < bytes_per_row * height ||
        pixelDataSize() > static_cast<size_t>(
            std::numeric_limits<CFIndex>::max())) {

        CGColorSpaceRelease(color_space);
        return false;
    }

    // A CGImage and its provider can outlive this Image and the current draw call.
    // Own a snapshot of the pixels instead of borrowing storage that may be reused.
    CFDataRef data = CFDataCreate(
        kCFAllocatorDefault,
        pixelData(),
        static_cast<CFIndex>(pixelDataSize())
    );

    if (data == nullptr) {
        CGColorSpaceRelease(color_space);
        return false;
    }

    CGDataProviderRef provider =
        CGDataProviderCreateWithCFData(data);

    if (provider == nullptr) {
        CFRelease(data);
        CGColorSpaceRelease(color_space);
        return false;
    }

    cg_image_ref_ = CGImageCreate(
        width,
        height,
        bits_per_component,
        bytes_per_pixel * 8,
        bytes_per_row,
        color_space,
        bitmap_info,
        provider,
        nullptr,
        false,
        kCGRenderingIntentDefault
    );

    CGDataProviderRelease(provider);
    CGColorSpaceRelease(color_space);

    if (cg_image_ref_ != nullptr) {
        // Transfer our data reference to the cache. The provider retains its own reference.
        cg_image_data_ = data;
    } else {
        CFRelease(data);
    }

    return cg_image_ref_ != nullptr;
}


} // namespace Grain
