
#pragma once

#include <grain/Core/Result.hpp>
#include <grain/DSP/DSPWindow.hpp>
#include <grain/DSP/FFT/FFT.hpp>
#include <grain/DSP/SpectralEffect.hpp>
#include <grain/Signal/Signal.hpp>

#include <cstddef>
#include <memory>

namespace Grain::DSP {

/**
 * Configuration of the spectral processing engine.
 */
struct SpectralProcessorConfiguration {
    /// Number of samples processed by each FFT frame.
    std::size_t fft_size = 2048;

    /// Distance between consecutive FFT frames.
    std::size_t hop_size = 512;

    /// FFT backend.
    FFTBackendType fft_backend = FFTBackendType::Automatic;

    /// Analysis and synthesis window.
    DSPWindow::WindowType window_type = DSPWindow::WindowType::Hanning;

    /// Window parameters.
    float alpha = 0.0f;
    float beta = 0.0f;

    /// Normalize the window to unity gain.
    bool unity_gain = false;
};

/**
 * Offline spectral processing engine.
 *
 * Processes a Signal using overlapping FFT frames and a SpectralEffect.
 */
class SpectralProcessor {
public:
    [[nodiscard]]
    static auto create(
        const SpectralProcessorConfiguration& configuration,
        std::unique_ptr<SpectralProcessor>& output
    ) noexcept -> Result;

    ~SpectralProcessor();

    SpectralProcessor(const SpectralProcessor&) = delete;
    auto operator = (const SpectralProcessor&) -> SpectralProcessor& = delete;

    SpectralProcessor(SpectralProcessor&&) noexcept;
    auto operator = (SpectralProcessor&&) noexcept -> SpectralProcessor&;

    /**
     * Processes all channels of an input signal.
     *
     * The output signal is configured to match the input signal.
     * The effect is applied independently to each spectral frame.
     */
    [[nodiscard]]
    auto process(
        const Signal& input,
        Signal& output,
        SpectralEffect& effect
    ) noexcept -> Result;

    [[nodiscard]]
    auto fftSize() const noexcept -> std::size_t;

    [[nodiscard]]
    auto hopSize() const noexcept -> std::size_t;

private:
    class Impl;

    explicit SpectralProcessor(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> impl_;
};

} // namespace Grain::DSP
