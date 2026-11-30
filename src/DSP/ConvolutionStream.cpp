
#include <grain/DSP/ConvolutionStream.hpp>

#include <algorithm>
#include <complex>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Grain {

class ConvolutionStream::Impl {
public:
    Impl(
        std::unique_ptr<FFT> fft,
        std::size_t partition_size,
        std::size_t bin_count
    )
        : fft_(std::move(fft)),
          partition_size_(partition_size),
          bin_count_(bin_count),
          input_partition_(partition_size, 0.0f),
          output_partition_(partition_size, 0.0f),
          overlap_(partition_size, 0.0f),
          spectrum_buffer_(bin_count),
          time_buffer_(partition_size * 2, 0.0f),
          inverse_buffer_(partition_size * 2, 0.0f) {
    }

    void reset() noexcept {
        std::fill(input_partition_.begin(), input_partition_.end(), 0.0f);
        std::fill(output_partition_.begin(), output_partition_.end(), 0.0f);
        std::fill(overlap_.begin(), overlap_.end(), 0.0f);
        std::fill(input_spectra_.begin(), input_spectra_.end(), std::complex<float>{});

        input_partition_fill_ = 0;
        input_spectrum_write_index_ = 0;

        output_read_index_ = 0;
        output_available_ = 0;

        input_samples_total_ = 0;
        output_samples_generated_ = 0;
        output_samples_total_ = 0;
        finish_target_samples_ = 0;

        finish_started_ = false;
        finished_ = false;
    }

    auto processPartition(std::size_t valid_output_samples) noexcept -> Result {
        if (impulse_partition_count_ == 0 ||
            valid_output_samples > partition_size_) {
            return Result::InvalidArgument;
        }

        // Transform the current input partition.
        const std::size_t write_offset =
            input_spectrum_write_index_ * bin_count_;

        std::span<std::complex<float>> input_spectrum(
            input_spectra_.data() + write_offset,
            bin_count_
        );

        Result result = fft_->forward(time_buffer_, input_spectrum);

        if (result != Result::Success) {
            return result;
        }

        // Accumulate the frequency-domain products.
        std::fill(spectrum_buffer_.begin(), spectrum_buffer_.end(),
                  std::complex<float>{});

        for (std::size_t partition_index = 0;
             partition_index < impulse_partition_count_;
             ++partition_index
        ) {
            const std::size_t history_index =
                (input_spectrum_write_index_ +
                 impulse_partition_count_ -
                 partition_index) % impulse_partition_count_;

            const std::size_t input_offset = history_index * bin_count_;
            const std::size_t impulse_offset = partition_index * bin_count_;

            for (std::size_t bin_index = 0; bin_index < bin_count_; ++bin_index) {
                spectrum_buffer_[bin_index] +=
                    input_spectra_[input_offset + bin_index] *
                    impulse_spectra_[impulse_offset + bin_index];
            }
        }

        // Transform the accumulated spectrum back to the time domain.
        result = fft_->inverse(spectrum_buffer_, inverse_buffer_);

        if (result != Result::Success) {
            return result;
        }

        // Overlap-add.
        for (std::size_t sample_index = 0;
             sample_index < partition_size_;
             ++sample_index
        ) {
            output_partition_[sample_index] =
                inverse_buffer_[sample_index] + overlap_[sample_index];

            overlap_[sample_index] =
                inverse_buffer_[partition_size_ + sample_index];
        }

        output_read_index_ = 0;
        output_available_ = valid_output_samples;

        output_samples_generated_ += valid_output_samples;

        // Advance the circular input-spectrum history.
        input_spectrum_write_index_ =
            (input_spectrum_write_index_ + 1) % impulse_partition_count_;

        std::fill(input_partition_.begin(), input_partition_.end(), 0.0f);
        input_partition_fill_ = 0;

        return Result::Success;
    }

    void copyPendingOutput(
        std::span<float> output,
        std::size_t& output_offset
    ) noexcept {
        const std::size_t copy_count = std::min(
            output_available_,
            output.size() - output_offset
        );

        if (copy_count == 0) {
            return;
        }

        std::copy_n(
            output_partition_.data() + output_read_index_,
            copy_count,
            output.data() + output_offset
        );

        output_read_index_ += copy_count;
        output_available_ -= copy_count;
        output_offset += copy_count;
        output_samples_total_ += copy_count;

        if (output_available_ == 0) {
            output_read_index_ = 0;
        }
    }

    std::unique_ptr<FFT> fft_;

    std::size_t partition_size_ = 0;
    std::size_t bin_count_ = 0;

    std::size_t impulse_response_size_ = 0;
    std::size_t impulse_partition_count_ = 0;
    bool impulse_response_set_ = false;

    std::vector<std::complex<float>> impulse_spectra_;
    std::vector<std::complex<float>> input_spectra_;

    std::vector<float> input_partition_;
    std::vector<float> output_partition_;
    std::vector<float> overlap_;

    std::vector<std::complex<float>> spectrum_buffer_;
    std::vector<float> time_buffer_;
    std::vector<float> inverse_buffer_;

    std::size_t input_partition_fill_ = 0;
    std::size_t input_spectrum_write_index_ = 0;

    std::size_t output_read_index_ = 0;
    std::size_t output_available_ = 0;

    std::size_t input_samples_total_ = 0;
    std::size_t output_samples_generated_ = 0;
    std::size_t output_samples_total_ = 0;
    std::size_t finish_target_samples_ = 0;

    bool finish_started_ = false;
    bool finished_ = false;
};


ConvolutionStream::ConvolutionStream(std::unique_ptr<Impl> impl) noexcept
    : impl_(std::move(impl)) {
}


ConvolutionStream::~ConvolutionStream() = default;

ConvolutionStream::ConvolutionStream(ConvolutionStream&&) noexcept = default;

auto ConvolutionStream::operator = (ConvolutionStream&&) noexcept
    -> ConvolutionStream& = default;


auto ConvolutionStream::create(
    const ConvolutionStreamConfiguration& configuration,
    std::unique_ptr<ConvolutionStream>& output
) noexcept -> Result {

    output.reset();

    if (configuration.partition_size == 0 ||
        configuration.partition_size > std::numeric_limits<std::size_t>::max() / 2) {
        return Result::InvalidArgument;
    }

    try {
        FFTConfiguration fft_configuration;
        fft_configuration.size = configuration.partition_size * 2;
        fft_configuration.backend = configuration.backend;

        std::unique_ptr<FFT> fft;

        const Result fftResult = FFT::create(fft_configuration, fft);

        if (fftResult != Result::Success) {
            return fftResult;
        }

        const std::size_t bin_count = fft->binCount();

        std::unique_ptr<Impl> impl = std::make_unique<Impl>(
            std::move(fft),
            configuration.partition_size,
            bin_count
        );

        output.reset(new ConvolutionStream(std::move(impl)));

        return Result::Success;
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
}


auto ConvolutionStream::setImpulseResponse(
    std::span<const float> impulse_response
) noexcept -> Result {

    if (!impl_) {
        return Result::NotInitialized;
    }

    if (impulse_response.empty()) {
        return Result::InvalidArgument;
    }

    try {
        const std::size_t partition_count =
            1 + ((impulse_response.size() - 1) / impl_->partition_size_);

        const std::size_t bin_count = impl_->bin_count_;

        const std::vector<std::complex<float>> storage;

        if (partition_count > storage.max_size() / bin_count) {
            return Result::InvalidArgument;
        }

        const std::size_t spectrum_size = partition_count * bin_count;

        std::vector<std::complex<float>> impulse_spectra(spectrum_size);
        std::vector<std::complex<float>> input_spectra(spectrum_size);

        for (std::size_t partition_index = 0;
             partition_index < partition_count;
             ++partition_index
        ) {
            const std::size_t input_offset =
                partition_index * impl_->partition_size_;

            const std::size_t sample_count = std::min(
                impl_->partition_size_,
                impulse_response.size() - input_offset
            );

            std::fill(
                impl_->time_buffer_.begin(),
                impl_->time_buffer_.end(),
                0.0f
            );

            std::copy_n(
                impulse_response.data() + input_offset,
                sample_count,
                impl_->time_buffer_.data()
            );

            std::span<std::complex<float>> spectrum(
                impulse_spectra.data() + partition_index * bin_count,
                bin_count
            );

            const Result result = impl_->fft_->forward(
                impl_->time_buffer_,
                spectrum
            );

            if (result != Result::Success) {
                return result;
            }
        }

        impl_->impulse_spectra_.swap(impulse_spectra);
        impl_->input_spectra_.swap(input_spectra);

        impl_->impulse_response_size_ = impulse_response.size();
        impl_->impulse_partition_count_ = partition_count;
        impl_->impulse_response_set_ = true;

        impl_->reset();

        return Result::Success;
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
}


auto ConvolutionStream::process(
    std::span<const float> input,
    std::span<float> output,
    std::size_t& input_consumed,
    std::size_t& output_produced
) noexcept -> Result {

    input_consumed = 0;
    output_produced = 0;

    if (!impl_) {
        return Result::NotInitialized;
    }

    if (!impl_->impulse_response_set_) {
        return Result::NotInitialized;
    }

    if (impl_->finish_started_) {
        return Result::InvalidArgument;
    }

    if (input.size() >
        std::numeric_limits<std::size_t>::max() - impl_->input_samples_total_) {
        return Result::InvalidArgument;
    }

    std::size_t output_offset = 0;

    while (true) {
        // First deliver any output left from the previous call.
        impl_->copyPendingOutput(output, output_offset);

        if (output_offset == output.size()) {
            break;
        }

        if (impl_->output_available_ > 0) {
            break;
        }

        // No more input to consume.
        if (input_consumed == input.size()) {
            break;
        }

        // Collect samples until one complete partition is available.
        const std::size_t copy_count = std::min(
            impl_->partition_size_ - impl_->input_partition_fill_,
            input.size() - input_consumed
        );

        std::copy_n(
            input.data() + input_consumed,
            copy_count,
            impl_->input_partition_.data() + impl_->input_partition_fill_
        );

        input_consumed += copy_count;
        impl_->input_partition_fill_ += copy_count;
        impl_->input_samples_total_ += copy_count;

        if (impl_->input_partition_fill_ < impl_->partition_size_) {
            break;
        }

        // The input partition is complete. Prepare the FFT input.
        std::copy(
            impl_->input_partition_.begin(),
            impl_->input_partition_.end(),
            impl_->time_buffer_.begin()
        );

        std::fill(
            impl_->time_buffer_.begin() +
                static_cast<std::ptrdiff_t>(impl_->partition_size_),
            impl_->time_buffer_.end(),
            0.0f
        );

        const Result result = impl_->processPartition(impl_->partition_size_);

        if (result != Result::Success) {
            return result;
        }
    }

    output_produced = output_offset;

    return Result::Success;
}


auto ConvolutionStream::finish(
    std::span<float> output,
    std::size_t& output_produced,
    bool& finished
) noexcept -> Result {

    output_produced = 0;
    finished = false;

    if (!impl_) {
        return Result::NotInitialized;
    }

    if (!impl_->impulse_response_set_) {
        return Result::NotInitialized;
    }

    if (impl_->finished_) {
        finished = true;
        return Result::Success;
    }

    if (!impl_->finish_started_) {
        if (impl_->input_samples_total_ == 0) {
            impl_->finish_started_ = true;
            impl_->finished_ = true;
            finished = true;
            return Result::Success;
        }

        if (impl_->impulse_response_size_ - 1 >
            std::numeric_limits<std::size_t>::max() - impl_->input_samples_total_) {
            return Result::InvalidArgument;
            }

        impl_->finish_target_samples_ =
            impl_->input_samples_total_ + impl_->impulse_response_size_ - 1;

        impl_->finish_started_ = true;
    }

    std::size_t output_offset = 0;

    while (output_offset < output.size()) {
        // Deliver any output already waiting.
        impl_->copyPendingOutput(output, output_offset);

        if (output_offset == output.size()) {
            break;
        }

        if (impl_->output_available_ > 0) {
            break;
        }

        if (impl_->output_samples_generated_ >= impl_->finish_target_samples_) {
            break;
        }

        // Prepare the next partition. This is either the final partial
        // input partition or a zero-input partition used to flush the tail.
        if (impl_->input_partition_fill_ < impl_->partition_size_) {
            std::fill(
                impl_->input_partition_.begin() +
                    static_cast<std::ptrdiff_t>(impl_->input_partition_fill_),
                impl_->input_partition_.end(),
                0.0f
            );
        }

        std::copy(
            impl_->input_partition_.begin(),
            impl_->input_partition_.end(),
            impl_->time_buffer_.begin()
        );

        std::fill(
            impl_->time_buffer_.begin() +
                static_cast<std::ptrdiff_t>(impl_->partition_size_),
            impl_->time_buffer_.end(),
            0.0f
        );

        const std::size_t remainingSamples =
            impl_->finish_target_samples_ - impl_->output_samples_generated_;

        const std::size_t valid_output_samples = std::min(
            impl_->partition_size_,
            remainingSamples
        );

        const Result result = impl_->processPartition(valid_output_samples);

        if (result != Result::Success) {
            return result;
        }
    }

    output_produced = output_offset;

    impl_->finished_ =
        impl_->output_samples_total_ == impl_->finish_target_samples_ &&
        impl_->output_available_ == 0;

    finished = impl_->finished_;

    return Result::Success;
}


void ConvolutionStream::reset() noexcept {
    if (impl_) {
        impl_->reset();
    }
}


auto ConvolutionStream::partitionSize() const noexcept -> std::size_t {
    return impl_ ? impl_->partition_size_ : 0;
}


auto ConvolutionStream::impulseResponseSize() const noexcept -> std::size_t {
    return impl_ ? impl_->impulse_response_size_ : 0;
}


auto ConvolutionStream::backend() const noexcept -> FFTBackendType {
    return impl_ ? impl_->fft_->backend() : FFTBackendType::Automatic;
}

} // namespace Grain
