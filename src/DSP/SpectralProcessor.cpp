
#include <grain/DSP/SpectralProcessor.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <utility>
#include <vector>
#include <cstdint>
#include <span>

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


auto SpectralProcessor::process(
    const Signal& input,
    Signal& output,
    SpectralEffect& effect
) noexcept -> Result
{
    if (!impl_) {
        return Result::NotInitialized;
    }

    if (&input == &output || !input.isConfigured() || !input.hasData()) {
        return Result::InvalidArgument;
    }

    const int64_t sampleCount = input.sampleCount();

    if (sampleCount <= 0 ||
        static_cast<uint64_t>(sampleCount) >
            static_cast<uint64_t>(std::numeric_limits<std::size_t>::max())) {
        return Result::InvalidArgument;
    }

    try {
        const std::size_t fftSize = impl_->configuration.fftSize;
        const std::size_t hopSize = impl_->configuration.hopSize;
        const std::size_t sampleSize = static_cast<std::size_t>(sampleCount);

        const int32_t configureResult = output.configure(
            input.channelCount(),
            input.sampleRate(),
            sampleCount,
            input.sampleType()
        );

        if (configureResult != 0) {
            return Result::Error;
        }

        std::vector<float> channelInput(sampleSize);
        std::vector<float> channelOutput(sampleSize);

        impl_->overlapBuffer.resize(sampleSize);
        impl_->normalizationBuffer.resize(sampleSize);

        const std::span<const float> window(impl_->window);
        const std::span<float> inputFrame(impl_->inputFrame);
        const std::span<float> outputFrame(impl_->outputFrame);

        const std::span<std::complex<float>> spectrum =
            impl_->partials->mutSpectrum();

        for (int32_t channelIndex = 0;
             channelIndex < input.channelCount();
             ++channelIndex) {

            Result result = input.readChannel(
                channelIndex,
                0,
                channelInput
            );

            if (result != Result::Success) {
                return result;
            }

            std::fill(
                impl_->overlapBuffer.begin(),
                impl_->overlapBuffer.end(),
                0.0f
            );

            std::fill(
                impl_->normalizationBuffer.begin(),
                impl_->normalizationBuffer.end(),
                0.0f
            );

            effect.reset();

            std::size_t frameIndex = 0;

            // Start with a partially padded frame so that the beginning
            // of the signal is covered by the analysis window.
            int64_t frameStart =
                -static_cast<int64_t>(fftSize) +
                static_cast<int64_t>(hopSize);

            while (frameStart < sampleCount) {

                std::fill(
                    impl_->inputFrame.begin(),
                    impl_->inputFrame.end(),
                    0.0f
                );

                for (std::size_t i = 0; i < fftSize; ++i) {
                    const int64_t sourceIndex =
                        frameStart + static_cast<int64_t>(i);

                    if (sourceIndex >= 0 && sourceIndex < sampleCount) {
                        impl_->inputFrame[i] =
                            channelInput[static_cast<std::size_t>(sourceIndex)]
                            * impl_->window[i];
                    }
                }

                result = impl_->fft->forward(
                    inputFrame,
                    spectrum
                );

                if (result != Result::Success) {
                    return result;
                }

                const SpectralContext context {
                    .sampleRate = static_cast<float>(input.sampleRate()),
                    .fftSize = fftSize,
                    .hopSize = hopSize,
                    .frameIndex = frameIndex,
                    .frameStartSample = frameStart,
                    .channelIndex = channelIndex
                };

                result = effect.process(*impl_->partials, context);

                if (result != Result::Success) {
                    return result;
                }

                result = impl_->fft->inverse(
                    impl_->partials->spectrum(),
                    outputFrame
                );

                if (result != Result::Success) {
                    return result;
                }

                // Overlap-add with synthesis window.
                for (std::size_t i = 0; i < fftSize; ++i) {
                    const int64_t destinationIndex =
                        frameStart + static_cast<int64_t>(i);

                    if (destinationIndex >= 0 &&
                        destinationIndex < sampleCount) {

                        const std::size_t index =
                            static_cast<std::size_t>(destinationIndex);

                        const float windowValue = impl_->window[i];

                        impl_->overlapBuffer[index] +=
                            impl_->outputFrame[i] * windowValue;

                        impl_->normalizationBuffer[index] +=
                            windowValue * windowValue;
                    }
                }

                ++frameIndex;

                frameStart += static_cast<int64_t>(hopSize);
            }

            // Normalize the overlap-add result.
            for (std::size_t i = 0; i < sampleSize; ++i) {
                const float normalization =
                    impl_->normalizationBuffer[i];

                if (normalization > 1.0e-12f) {
                    channelOutput[i] =
                        impl_->overlapBuffer[i] / normalization;
                }
                else {
                    // Preserve the original sample if the selected
                    // window and hop size provide no coverage here.
                    channelOutput[i] = channelInput[i];
                }
            }

            result = output.writeChannel(
                channelIndex,
                0,
                channelOutput
            );

            if (result != Result::Success) {
                return result;
            }
        }

        return Result::Success;
    }
    catch (const std::bad_alloc&) {
        return Result::OutOfMemory;
    }
    catch (...) {
        return Result::Error;
    }
}


} // namespace Grain::DSP
