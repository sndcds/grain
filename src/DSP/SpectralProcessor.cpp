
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
    std::vector<float> input_frame;
    std::vector<float> output_frame;
    std::vector<float> overlap_buffer;
    std::vector<float> normalization_buffer;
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
        configuration.fft_size < 2 ||
        configuration.fft_size >
            static_cast<std::size_t>(std::numeric_limits<int32_t>::max()) ||
        configuration.hop_size == 0 ||
        configuration.hop_size > configuration.fft_size ||
        !std::isfinite(configuration.alpha) ||
        !std::isfinite(configuration.beta)
    ) {
        return Result::InvalidArgument;
    }

    try {
        auto impl = std::make_unique<Impl>();

        impl->configuration = configuration;

        // Create FFT.
        FFTConfiguration fft_configuration;
        fft_configuration.size = configuration.fft_size;
        fft_configuration.backend = configuration.fft_backend;

        Result result = FFT::create(fft_configuration, impl->fft);

        if (result != Result::Success) {
            return result;
        }

        // Create spectrum storage.
        result = Partials::create(configuration.fft_size, impl->partials);

        if (result != Result::Success) {
            return result;
        }

        // Allocate working buffers.
        const std::size_t fft_size = configuration.fft_size;

        impl->window.resize(fft_size);
        impl->input_frame.resize(fft_size);
        impl->output_frame.resize(fft_size);
        impl->overlap_buffer.resize(fft_size);
        impl->normalization_buffer.resize(fft_size);

        // Generate the analysis and synthesis window.
        result = DSPWindow::window(
            static_cast<int32_t>(fft_size),
            configuration.window_type,
            configuration.alpha,
            configuration.beta,
            configuration.unity_gain,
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
    return impl_ ? impl_->configuration.fft_size : 0;
}


auto SpectralProcessor::hopSize() const noexcept -> std::size_t {
    return impl_ ? impl_->configuration.hop_size : 0;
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

    const int64_t sample_count = input.sampleCount();

    if (sample_count <= 0 ||
        static_cast<uint64_t>(sample_count) >
            static_cast<uint64_t>(std::numeric_limits<std::size_t>::max())) {
        return Result::InvalidArgument;
    }

    try {
        const std::size_t fft_size = impl_->configuration.fft_size;
        const std::size_t hop_size = impl_->configuration.hop_size;
        const std::size_t sample_size = static_cast<std::size_t>(sample_count);

        const int32_t configure_result = output.configure(
            input.channelCount(),
            input.sampleRate(),
            sample_count,
            input.sampleType()
        );

        if (configure_result != 0) {
            return Result::Error;
        }

        std::vector<float> channel_input(sample_size);
        std::vector<float> channel_output(sample_size);

        impl_->overlap_buffer.resize(sample_size);
        impl_->normalization_buffer.resize(sample_size);

        const std::span<const float> window(impl_->window);
        const std::span<float> input_frame(impl_->input_frame);
        const std::span<float> output_frame(impl_->output_frame);

        const std::span<std::complex<float>> spectrum =
            impl_->partials->mutSpectrum();

        for (int32_t channel_index = 0;
             channel_index < input.channelCount();
             ++channel_index) {

            Result result = input.readChannel(
                channel_index,
                0,
                channel_input
            );

            if (result != Result::Success) {
                return result;
            }

            std::fill(
                impl_->overlap_buffer.begin(),
                impl_->overlap_buffer.end(),
                0.0f
            );

            std::fill(
                impl_->normalization_buffer.begin(),
                impl_->normalization_buffer.end(),
                0.0f
            );

            effect.reset();

            std::size_t frame_index = 0;

            // Start with a partially padded frame so that the beginning
            // of the signal is covered by the analysis window.
            int64_t frame_start =
                -static_cast<int64_t>(fft_size) +
                static_cast<int64_t>(hop_size);

            while (frame_start < sample_count) {

                std::fill(
                    impl_->input_frame.begin(),
                    impl_->input_frame.end(),
                    0.0f
                );

                for (std::size_t i = 0; i < fft_size; ++i) {
                    const int64_t source_index =
                        frame_start + static_cast<int64_t>(i);

                    if (source_index >= 0 && source_index < sample_count) {
                        impl_->input_frame[i] =
                            channel_input[static_cast<std::size_t>(source_index)]
                            * impl_->window[i];
                    }
                }

                result = impl_->fft->forward(
                    input_frame,
                    spectrum
                );

                if (result != Result::Success) {
                    return result;
                }

                const SpectralContext context {
                    .sample_rate = static_cast<float>(input.sampleRate()),
                    .fft_size = fft_size,
                    .hop_size = hop_size,
                    .frame_index = frame_index,
                    .frame_start_sample = frame_start,
                    .channel_index = channel_index
                };

                result = effect.process(*impl_->partials, context);

                if (result != Result::Success) {
                    return result;
                }

                result = impl_->fft->inverse(
                    impl_->partials->spectrum(),
                    output_frame
                );

                if (result != Result::Success) {
                    return result;
                }

                // Overlap-add with synthesis window.
                for (std::size_t i = 0; i < fft_size; ++i) {
                    const int64_t destination_index =
                        frame_start + static_cast<int64_t>(i);

                    if (destination_index >= 0 &&
                        destination_index < sample_count) {

                        const std::size_t index =
                            static_cast<std::size_t>(destination_index);

                        const float window_value = impl_->window[i];

                        impl_->overlap_buffer[index] +=
                            impl_->output_frame[i] * window_value;

                        impl_->normalization_buffer[index] +=
                            window_value * window_value;
                    }
                }

                ++frame_index;

                frame_start += static_cast<int64_t>(hop_size);
            }

            // Normalize the overlap-add result.
            for (std::size_t i = 0; i < sample_size; ++i) {
                const float normalization =
                    impl_->normalization_buffer[i];

                if (normalization > 1.0e-12f) {
                    channel_output[i] =
                        impl_->overlap_buffer[i] / normalization;
                }
                else {
                    // Preserve the original sample if the selected
                    // window and hop size provide no coverage here.
                    channel_output[i] = channel_input[i];
                }
            }

            result = output.writeChannel(
                channel_index,
                0,
                channel_output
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
