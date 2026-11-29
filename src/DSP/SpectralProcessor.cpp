
#include <grain/DSP/SpectralProcessor.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <utility>
#include <vector>

namespace Grain::DSP {

class SpectralProcessor::Impl {
public:
    SpectralProcessorConfiguration configuration;

    std::unique_ptr<FFT> fft;
    std::unique_ptr<Partials> partials;

    std::vector<float> window;
    std::vector<float> inputFrame;
    std::vector<float> outputFrame;
    std::vector<float> overlapBuffer;
    std::vector<float> normalizationBuffer;
};


SpectralProcessor::SpectralProcessor(std::unique_ptr<Impl> impl) noexcept
    : impl_(std::move(impl))
{
}


SpectralProcessor::~SpectralProcessor() = default;

SpectralProcessor::SpectralProcessor(SpectralProcessor&&) noexcept = default;

auto SpectralProcessor::operator = (SpectralProcessor&&) noexcept
    -> SpectralProcessor& = default;


auto SpectralProcessor::create(
    const SpectralProcessorConfiguration& configuration,
    std::unique_ptr<SpectralProcessor>& output
) noexcept -> Result
{
    output.reset();

    if (
        configuration.fftSize < 2 ||
        configuration.fftSize >
            static_cast<std::size_t>(std::numeric_limits<int32_t>::max()) ||
        configuration.hopSize == 0 ||
        configuration.hopSize > configuration.fftSize ||
        !std::isfinite(configuration.alpha) ||
        !std::isfinite(configuration.beta)
    ) {
        return Result::InvalidArgument;
    }

    try {
        auto impl = std::make_unique<Impl>();

        impl->configuration = configuration;

        // Create FFT.
        FFTConfiguration fftConfiguration;
        fftConfiguration.size = configuration.fftSize;
        fftConfiguration.backend = configuration.fftBackend;

        Result result = FFT::create(fftConfiguration, impl->fft);

        if (result != Result::Success) {
            return result;
        }

        // Create spectrum storage.
        result = Partials::create(configuration.fftSize, impl->partials);

        if (result != Result::Success) {
            return result;
        }

        // Allocate working buffers.
        const std::size_t fftSize = configuration.fftSize;

        impl->window.resize(fftSize);
        impl->inputFrame.resize(fftSize);
        impl->outputFrame.resize(fftSize);
        impl->overlapBuffer.resize(fftSize);
        impl->normalizationBuffer.resize(fftSize);

        // Generate the analysis and synthesis window.
        result = DSPWindow::window(
            static_cast<int32_t>(fftSize),
            configuration.windowType,
            configuration.alpha,
            configuration.beta,
            configuration.unityGain,
            impl->window.data()
        );

        if (result != Result::Success) {
            return result;
        }

        output.reset(new SpectralProcessor(std::move(impl)));

        return Result::Success;
    }
    catch (const std::bad_alloc&) {
        return Result::OutOfMemory;
    }
    catch (...) {
        return Result::Error;
    }
}


auto SpectralProcessor::fftSize() const noexcept -> std::size_t {
    return impl_ ? impl_->configuration.fftSize : 0;
}


auto SpectralProcessor::hopSize() const noexcept -> std::size_t {
    return impl_ ? impl_->configuration.hopSize : 0;
}

} // namespace Grain::DSP
