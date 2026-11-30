
#include <Grain.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <numbers>
#include <vector>

namespace {

constexpr std::size_t FFTSize = 2048;
constexpr std::size_t HopSize = FFTSize / 4;

constexpr float Pi = std::numbers::pi_v<float>;

//------------------------------------------------------------------------------
//  Pitch shift
//------------------------------------------------------------------------------

class PitchShift final : public Grain::DSP::SpectralEffect {
public:
    explicit PitchShift(float ratio = 2.0f) noexcept
        : ratio_(ratio)
    {
    }

    [[nodiscard]]
    auto process(
        Grain::Partials& partials,
        const Grain::DSP::SpectralContext& context
    ) noexcept -> Grain::Result override
    {
        if (!std::isfinite(ratio_) || ratio_ <= 0.0f) {
            return Grain::Result::InvalidArgument;
        }

        const std::size_t nyquistBin = context.fft_size / 2;

        auto spectrum = partials.mutSpectrum();

        try {
            sourceSpectrum_.assign(spectrum.begin(), spectrum.end());
        }
        catch (const std::bad_alloc&) {
            return Grain::Result::OutOfMemory;
        }

        std::fill(
            spectrum.begin(),
            spectrum.end(),
            std::complex<float>{0.0f, 0.0f}
        );

        // Preserve DC.
        spectrum[0] = sourceSpectrum_[0];

        for (std::size_t sourceBin = 1;
             sourceBin < nyquistBin;
             ++sourceBin) {

            const float targetPosition =
                static_cast<float>(sourceBin) * ratio_;

            if (targetPosition >= static_cast<float>(nyquistBin - 1)) {
                continue;
            }

            const std::size_t lowerBin =
                static_cast<std::size_t>(targetPosition);

            const std::size_t upperBin = lowerBin + 1;

            const float fraction =
                targetPosition - static_cast<float>(lowerBin);

            spectrum[lowerBin] +=
                sourceSpectrum_[sourceBin] * (1.0f - fraction);

            spectrum[upperBin] +=
                sourceSpectrum_[sourceBin] * fraction;
        }

        // Keep Nyquist real.
        spectrum[nyquistBin] = {0.0f, 0.0f};

        return Grain::Result::Success;
    }

private:
    float ratio_ = 2.0f;
    std::vector<std::complex<float>> sourceSpectrum_;
};

//------------------------------------------------------------------------------
//  Spectral phase effect
//------------------------------------------------------------------------------

class PhaseShift final : public Grain::DSP::SpectralEffect {
public:
    explicit PhaseShift(
        float depth = 3.0f,
        float modulationFrequency = 600.0f
    ) noexcept
        : depth_(depth),
          modulationFrequency_(modulationFrequency)
    {
    }

    [[nodiscard]]
    auto process(
        Grain::Partials& partials,
        const Grain::DSP::SpectralContext& context
    ) noexcept -> Grain::Result override
    {
        if (
            !std::isfinite(depth_) ||
            !std::isfinite(modulationFrequency_) ||
            modulationFrequency_ <= 0.0f ||
            !std::isfinite(context.sample_rate) ||
            context.sample_rate <= 0.0f
        ) {
            return Grain::Result::InvalidArgument;
        }

        const std::size_t nyquistBin = context.fft_size / 2;

        auto spectrum = partials.mutSpectrum();

        // Leave DC and Nyquist unchanged.
        for (std::size_t bin = 1; bin < nyquistBin; ++bin) {
            const float frequency =
                static_cast<float>(bin) * context.sample_rate /
                static_cast<float>(context.fft_size);

            const float phaseOffset =
                depth_ * std::sin(
                    2.0f * Pi * frequency / modulationFrequency_
                );

            spectrum[bin] *= std::polar(1.0f, phaseOffset);
        }

        return Grain::Result::Success;
    }

private:
    float depth_ = 3.0f;
    float modulationFrequency_ = 600.0f;
};

//------------------------------------------------------------------------------
//  Save processed signal
//------------------------------------------------------------------------------

auto saveSignal(
    Grain::Signal& signal,
    const std::filesystem::path& outputPath
) -> bool
{
    const int32_t channelCount = signal.channelCount();
    const int64_t sampleCount = signal.sampleCount();

    try {
        std::vector<float> samples(
            static_cast<std::size_t>(sampleCount)
        );

        float peak = 0.0f;

        // Find global peak.
        for (int32_t channel = 0; channel < channelCount; ++channel) {
            Grain::Result result = signal.readChannel(
                channel,
                0,
                samples
            );

            if (result != Grain::Result::Success) {
                std::fprintf(stderr, "Failed to read output signal.\n");
                return false;
            }

            for (float sample : samples) {
                peak = std::max(peak, std::abs(sample));
            }
        }

        // Prevent clipping.
        if (peak > 0.98f) {
            const float scale = 0.98f / peak;

            for (int32_t channel = 0; channel < channelCount; ++channel) {
                Grain::Result result = signal.readChannel(
                    channel,
                    0,
                    samples
                );

                if (result != Grain::Result::Success) {
                    return false;
                }

                for (float& sample : samples) {
                    sample *= scale;
                }

                result = signal.writeChannel(channel, 0, samples);

                if (result != Grain::Result::Success) {
                    return false;
                }
            }
        }
    }
    catch (const std::bad_alloc&) {
        std::fprintf(stderr, "Out of memory while saving signal.\n");
        return false;
    }

    Grain::AudioFileOptions options;
    options.format = Grain::AudioFileFormat::WAV;
    options.overwrite = true;

    const Grain::AudioFileError error =
        Grain::AudioFile::save(signal, outputPath, options);

    if (error != Grain::AudioFileError::None) {
        std::fprintf(
            stderr,
            "Failed to save %s (error: %d).\n",
            outputPath.string().c_str(),
            static_cast<int>(error)
        );

        return false;
    }

    std::printf("Saved: %s\n", outputPath.filename().string().c_str());

    return true;
}

//------------------------------------------------------------------------------
//  Process one spectral effect
//------------------------------------------------------------------------------

auto processAndSave(
    const Grain::Signal& input,
    const std::filesystem::path& outputPath,
    Grain::DSP::SpectralEffect& effect
) -> bool
{
    Grain::DSP::SpectralProcessorConfiguration configuration;
    configuration.fft_size = FFTSize;
    configuration.hop_size = HopSize;
    configuration.window_type = Grain::DSPWindow::WindowType::Hanning;
    configuration.fft_backend = Grain::FFTBackendType::Automatic;

    std::unique_ptr<Grain::DSP::SpectralProcessor> processor;

    Grain::Result result = Grain::DSP::SpectralProcessor::create(
        configuration,
        processor
    );

    if (result != Grain::Result::Success) {
        std::fprintf(stderr, "Failed to create spectral processor.\n");
        return false;
    }

    Grain::Signal output;

    result = processor->process(input, output, effect);

    if (result != Grain::Result::Success) {
        std::fprintf(
            stderr,
            "Spectral processing failed (error: %d).\n",
            static_cast<int>(result)
        );

        return false;
    }

    return saveSignal(output, outputPath);
}

} // namespace

//------------------------------------------------------------------------------
//  Main
//------------------------------------------------------------------------------

int main(int argc, char* argv[])
{
    if (argc != 3) {
        std::fprintf(
            stderr,
            "Usage: fft_partials_demo <input-file> <output-directory>\n"
        );

        return 1;
    }

    const std::filesystem::path inputPath = argv[1];
    const std::filesystem::path outputDirectory = argv[2];

    //--------------------------------------------------------------------------
    //  Load input
    //--------------------------------------------------------------------------

    Grain::Signal input;

    const Grain::AudioFileError loadError =
        Grain::AudioFile::load(input, inputPath);

    if (loadError != Grain::AudioFileError::None) {
        std::fprintf(
            stderr,
            "Failed to load input audio (error: %d).\n",
            static_cast<int>(loadError)
        );

        return 1;
    }

    if (
        input.sampleRate() <= 0 ||
        input.channelCount() <= 0 ||
        input.sampleCount() <= 0
    ) {
        std::fprintf(stderr, "Input signal has invalid dimensions.\n");
        return 1;
    }

    std::printf(
        "Loaded: %s\n"
        "  Channels:    %d\n"
        "  Sample rate: %d Hz\n"
        "  Samples:     %lld\n"
        "  FFT size:    %zu\n"
        "  Hop size:    %zu\n",
        inputPath.string().c_str(),
        input.channelCount(),
        input.sampleRate(),
        static_cast<long long>(input.sampleCount()),
        FFTSize,
        HopSize
    );

    //--------------------------------------------------------------------------
    //  Create output directory
    //--------------------------------------------------------------------------

    std::error_code filesystemError;

    std::filesystem::create_directories(
        outputDirectory,
        filesystemError
    );

    if (filesystemError) {
        std::fprintf(
            stderr,
            "Failed to create output directory: %s\n",
            filesystemError.message().c_str()
        );

        return 1;
    }

    //--------------------------------------------------------------------------
    //  Pitch shift: one octave up
    //--------------------------------------------------------------------------

    std::printf("\nPitch shift:\n");

    PitchShift pitchShift(2.0f);

    if (!processAndSave(
        input,
        outputDirectory / "fft_pitch_shift.wav",
        pitchShift
    )) {
        return 1;
    }

    //--------------------------------------------------------------------------
    //  Spectral low-pass filter
    //--------------------------------------------------------------------------

    std::printf("\nSpectral low-pass filter:\n");

    constexpr float CutoffFrequency = 700.0f;
    constexpr float TransitionWidth = 600.0f;

    Grain::DSP::SpectralLowPass lowPass(
        CutoffFrequency,
        TransitionWidth
    );

    if (!processAndSave(
        input,
        outputDirectory / "fft_lowpass.wav",
        lowPass
    )) {
        return 1;
    }

    //--------------------------------------------------------------------------
    //  Spectral phase effect
    //--------------------------------------------------------------------------

    std::printf("\nSpectral phase effect:\n");

    PhaseShift phaseShift(3.0f, 600.0f);

    if (!processAndSave(
        input,
        outputDirectory / "fft_phase.wav",
        phaseShift
    )) {
        return 1;
    }

    std::printf(
        "\nAll spectral examples were saved to:\n%s\n",
        outputDirectory.string().c_str()
    );

    return 0;
}
