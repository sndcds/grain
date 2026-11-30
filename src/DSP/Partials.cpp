
#include <grain/DSP/Partials.hpp>

#include <algorithm>
#include <cmath>
#include <new>
#include <stdexcept>
#include <utility>

namespace Grain {

Partials::Partials(std::size_t fft_size)
    : fft_size_(fft_size),
      bins_(fft_size / 2 + 1, std::complex<float>{0.0f, 0.0f}
) {
}


Partials::Partials(Partials&& other) noexcept
    : fft_size_(std::exchange(other.fft_size_, 0)),
      bins_(std::move(other.bins_)
) {
    other.bins_.clear();
}



auto Partials::operator = (Partials&& other) noexcept -> Partials& {
    if (this != &other) {
        fft_size_ = std::exchange(other.fft_size_, 0);
        bins_ = std::move(other.bins_);
        other.bins_.clear();
    }

    return *this;
}


auto Partials::create(
    std::size_t fft_size,
    std::unique_ptr<Partials>& output
) noexcept -> Result
{
    output.reset();

    if (fft_size == 0) {
        return Result::InvalidArgument;
    }

    try {
        output.reset(new Partials(fft_size));
    }
    catch (const std::bad_alloc&) {
        return Result::OutOfMemory;
    }
    catch (const std::length_error&) {
        return Result::InvalidArgument;
    }
    catch (...) {
        return Result::Error;
    }

    return Result::Success;
}


auto Partials::fftSize() const noexcept -> std::size_t {
    return fft_size_;
}


auto Partials::binCount() const noexcept -> std::size_t {
    return bins_.size();
}


auto Partials::hasNyquistBin() const noexcept -> bool {
    return fft_size_ > 0 && fft_size_ % 2 == 0;
}


auto Partials::dc() const noexcept -> float {
    return bins_.empty() ? 0.0f : bins_[0].real();
}


auto Partials::nyquist() const noexcept -> float {
    if (!hasNyquistBin()) {
        return 0.0f;
    }

    return bins_.back().real();
}


auto Partials::magnitude(std::size_t bin_index) const noexcept -> float {
    if (bin_index >= bins_.size()) {
        return 0.0f;
    }

    return std::abs(bins_[bin_index]);
}


auto Partials::phase(std::size_t bin_index) const noexcept -> float {
    if (bin_index >= bins_.size()) {
        return 0.0f;
    }

    return std::arg(bins_[bin_index]);
}


auto Partials::spectrum() const noexcept
    -> std::span<const std::complex<float>>
{
    return bins_;
}


auto Partials::mutSpectrum() noexcept
    -> std::span<std::complex<float>>
{
    return bins_;
}


auto Partials::setBin(
    std::size_t bin_index,
    std::complex<float> value
) noexcept -> Result
{
    if (bin_index >= bins_.size()) {
        return Result::InvalidArgument;
    }

    bins_[bin_index] = value;
    return Result::Success;
}


auto Partials::setMagnitude(
    std::size_t bin_index,
    float magnitude_value
) noexcept -> Result
{
    if (bin_index >= bins_.size() || magnitude_value < 0.0f) {
        return Result::InvalidArgument;
    }

    const std::complex<float> current = bins_[bin_index];
    const float current_magnitude = std::abs(current);

    if (current_magnitude > 0.0f) {
        bins_[bin_index] = current * (magnitude_value / current_magnitude);
    }
    else {
        bins_[bin_index] = {magnitude_value, 0.0f};
    }

    return Result::Success;
}


auto Partials::setPhase(
    std::size_t bin_index,
    float phase
) noexcept -> Result
{
    if (bin_index >= bins_.size()) {
        return Result::InvalidArgument;
    }

    const float current_magnitude = std::abs(bins_[bin_index]);

    bins_[bin_index] = std::polar(current_magnitude, phase);

    return Result::Success;
}


auto Partials::setFromSpectrum(
    std::span<const std::complex<float>> spectrum
) noexcept -> Result
{
    if (spectrum.size() != bins_.size()) {
        return Result::InvalidArgument;
    }

    std::copy(spectrum.begin(), spectrum.end(), bins_.begin());

    return Result::Success;
}


auto Partials::copyToSpectrum(
    std::span<std::complex<float>> spectrum
) const noexcept -> Result
{
    if (spectrum.size() != bins_.size()) {
        return Result::InvalidArgument;
    }

    std::copy(bins_.begin(), bins_.end(), spectrum.begin());

    return Result::Success;
}


void Partials::clear() noexcept {
    std::fill(
        bins_.begin(),
        bins_.end(),
        std::complex<float>{0.0f, 0.0f}
    );
}


auto Partials::scale(float factor) noexcept -> Result {
    if (!std::isfinite(factor)) {
        return Result::InvalidArgument;
    }

    for (std::complex<float>& bin : bins_) {
        bin *= factor;
    }

    return Result::Success;
}


auto Partials::multiply(const Partials& other) noexcept -> Result {
    if (fft_size_ != other.fft_size_) {
        return Result::InvalidArgument;
    }

    for (std::size_t i = 0; i < bins_.size(); ++i) {
        bins_[i] *= other.bins_[i];
    }

    return Result::Success;
}


auto Partials::interpolate(
    const Partials& other,
    float position
) noexcept -> Result
{
    if (fft_size_ != other.fft_size_ || !std::isfinite(position)) {
        return Result::InvalidArgument;
    }

    if (position < 0.0f || position > 1.0f) {
        return Result::InvalidArgument;
    }

    for (std::size_t i = 0; i < bins_.size(); ++i) {
        bins_[i] += position * (other.bins_[i] - bins_[i]);
    }

    return Result::Success;
}


} // namespace Grain
