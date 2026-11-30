
#include <grain/DSP/Convolution.hpp>

#include <algorithm>
#include <complex>
#include <limits>
#include <new>
#include <vector>
#include <stdexcept>

namespace Grain {

auto Convolution::process(
    std::span<const float> input,
    std::span<const float> impulse_response,
    std::vector<float>& output,
    const ConvolutionConfiguration& configuration
) noexcept -> Result {

    output.clear();

    if (input.empty() || impulse_response.empty() ||
        configuration.partition_size == 0) {
        return Result::InvalidArgument;
    }

    const std::size_t partition_size = configuration.partition_size;

    if (partition_size > std::numeric_limits<std::size_t>::max() / 2) {
        return Result::InvalidArgument;
    }

    if (input.size() >
        std::numeric_limits<std::size_t>::max() - impulse_response.size() + 1) {
        return Result::InvalidArgument;
    }

    const std::size_t output_size =
        input.size() + impulse_response.size() - 1;

    const std::size_t fft_size = partition_size * 2;
    const std::size_t input_partition_count =
        1 + ((input.size() - 1) / partition_size);
    const std::size_t ir_partition_count =
        1 + ((impulse_response.size() - 1) / partition_size);
    const std::size_t output_partition_count =
        1 + ((output_size - 1) / partition_size);

    try {
        //----------------------------------------------------------------------
        //  Create FFT
        //----------------------------------------------------------------------

        FFTConfiguration fft_configuration;
        fft_configuration.size = fft_size;
        fft_configuration.backend = configuration.backend;

        std::unique_ptr<FFT> fft;

        const Result fft_result = FFT::create(fft_configuration, fft);

        if (fft_result != Result::Success) {
            return fft_result;
        }

        const std::size_t bin_count = fft->binCount();


        //----------------------------------------------------------------------
        //  Validate allocation sizes
        //----------------------------------------------------------------------

        const std::vector<std::complex<float>> spectrum_storage;

        if (input_partition_count > spectrum_storage.max_size() / bin_count ||
            ir_partition_count > spectrum_storage.max_size() / bin_count) {
            return Result::InvalidArgument;
            }

        if (output_size > output.max_size()) {
            return Result::InvalidArgument;
        }


        //----------------------------------------------------------------------
        //  Allocate working memory
        //----------------------------------------------------------------------

        std::vector<std::complex<float>> input_spectra(
            input_partition_count * bin_count
        );

        std::vector<std::complex<float>> ir_spectra(
            ir_partition_count * bin_count
        );

        std::vector<float> time_buffer(fft_size, 0.0f);
        std::vector<float> inverse_buffer(fft_size, 0.0f);

        std::vector<std::complex<float>> spectrum_buffer(bin_count);

        output.assign(output_size, 0.0f);


        //----------------------------------------------------------------------
        //  Transform input partitions
        //----------------------------------------------------------------------

        for (std::size_t partition = 0;
             partition < input_partition_count;
             ++partition) {

            std::fill(time_buffer.begin(), time_buffer.end(), 0.0f);

            const std::size_t offset = partition * partition_size;
            const std::size_t count = std::min(
                partition_size,
                input.size() - offset
            );

            std::copy_n(
                input.begin() + static_cast<std::ptrdiff_t>(offset),
                count,
                time_buffer.begin()
            );

            const std::span<std::complex<float>> spectrum(
                input_spectra.data() + partition * bin_count,
                bin_count
            );

            const Result result = fft->forward(time_buffer, spectrum);

            if (result != Result::Success) {
                output.clear();
                return result;
            }
        }

        //----------------------------------------------------------------------
        //  Transform impulse-response partitions
        //----------------------------------------------------------------------

        for (std::size_t partition = 0;
             partition < ir_partition_count;
             ++partition) {

            std::fill(time_buffer.begin(), time_buffer.end(), 0.0f);

            const std::size_t offset = partition * partition_size;
            const std::size_t count = std::min(
                partition_size,
                impulse_response.size() - offset
            );

            std::copy_n(
                impulse_response.begin() + static_cast<std::ptrdiff_t>(offset),
                count,
                time_buffer.begin()
            );

            const std::span<std::complex<float>> spectrum(
                ir_spectra.data() + partition * bin_count,
                bin_count
            );

            const Result result = fft->forward(time_buffer, spectrum);

            if (result != Result::Success) {
                output.clear();
                return result;
            }
        }

        //----------------------------------------------------------------------
        //  Partitioned convolution
        //----------------------------------------------------------------------

        for (std::size_t output_partition = 0;
             output_partition < output_partition_count;
             ++output_partition) {

            std::fill(
                spectrum_buffer.begin(),
                spectrum_buffer.end(),
                std::complex<float>{0.0f, 0.0f}
            );

            const std::size_t first_ir_partition =
                output_partition >= input_partition_count
                    ? output_partition - input_partition_count + 1
                    : 0;

            const std::size_t last_ir_partition =
                std::min(output_partition, ir_partition_count - 1);

            //------------------------------------------------------------------
            //  Accumulate frequency-domain products
            //------------------------------------------------------------------

            for (std::size_t ir_partition = first_ir_partition;
                 ir_partition <= last_ir_partition;
                 ++ir_partition) {

                const std::size_t input_partition =
                    output_partition - ir_partition;

                const std::complex<float>* input_spectrum =
                    input_spectra.data() + (input_partition * bin_count);

                const std::complex<float>* ir_spectrum =
                    ir_spectra.data() + (ir_partition * bin_count);

                for (std::size_t bin = 0; bin < bin_count; ++bin) {
                    spectrum_buffer[bin] +=
                        input_spectrum[bin] * ir_spectrum[bin];
                }
            }

            //------------------------------------------------------------------
            //  Inverse transform
            //------------------------------------------------------------------

            const Result result = fft->inverse(
                spectrum_buffer,
                inverse_buffer
            );

            if (result != Result::Success) {
                output.clear();
                return result;
            }

            //------------------------------------------------------------------
            //  Overlap-add
            //----------------------------------------------------------------------

            const std::size_t output_offset =
                output_partition * partition_size;

            const std::size_t count = std::min(
                fft_size,
                output_size - output_offset
            );

            for (std::size_t i = 0; i < count; ++i) {
                output[output_offset + i] += inverse_buffer[i];
            }
        }

        return Result::Success;
    }
    catch (const std::bad_alloc&) {
        output.clear();
        return Result::OutOfMemory;
    }
    catch (const std::length_error&) {
        output.clear();
        return Result::InvalidArgument;
    }
    catch (...) {
        output.clear();
        return Result::Error;
    }
}

} // namespace Grain
