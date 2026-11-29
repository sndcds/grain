
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <numbers>
#include <vector>

#include <Grain.hpp>


namespace {

constexpr std::size_t FFTSize = 2048;
constexpr std::size_t HopSize = FFTSize / 4;

constexpr float Pi = std::numbers::pi_v<float>;

enum class SpectralEffect {
    PitchShift,
    LowPass,
    PhaseShift
};




//------------------------------------------------------------------------------
//  Modify spectral bins
//------------------------------------------------------------------------------

void applyEffect(
    Grain::Partials& partials,
    std::vector<std::complex<float>>& sourceSpectrum,
    SpectralEffect effect,
    float sampleRate
)
{
    std::span<std::complex<float>> spectrum = partials.mutSpectrum();

    std::copy(
        spectrum.begin(),
        spectrum.end(),
        sourceSpectrum.begin()
    );

    const std::size_t binCount = spectrum.size();
    const std::size_t nyquistBin = FFTSize / 2;

    switch (effect) {

        //----------------------------------------------------------------------
        //  Pitch shift: one octave up
        //----------------------------------------------------------------------

        case SpectralEffect::PitchShift: {

            constexpr float PitchRatio = 2.0f;

            std::fill(
                spectrum.begin(),
                spectrum.end(),
                std::complex<float>{0.0f, 0.0f}
            );

            // Preserve DC.
            spectrum[0] = sourceSpectrum[0];

            // Move each frequency bin one octave higher.
            for (std::size_t sourceBin = 1;
                 sourceBin < nyquistBin;
                 ++sourceBin) {

                const float targetPosition =
                    static_cast<float>(sourceBin) * PitchRatio;

                if (targetPosition >= static_cast<float>(nyquistBin - 1)) {
                    continue;
                }

                const std::size_t lowerBin =
                    static_cast<std::size_t>(targetPosition);

                const std::size_t upperBin = lowerBin + 1;

                const float fraction =
                    targetPosition - static_cast<float>(lowerBin);

                spectrum[lowerBin] +=
                    sourceSpectrum[sourceBin] * (1.0f - fraction);

                spectrum[upperBin] +=
                    sourceSpectrum[sourceBin] * fraction;
            }

            // Keep the Nyquist bin real.
            spectrum[nyquistBin] = {0.0f, 0.0f};

            break;
        }

        //----------------------------------------------------------------------
        //  Strong spectral low-pass filter
        //----------------------------------------------------------------------

        case SpectralEffect::LowPass: {

            constexpr float CutoffFrequency = 700.0f;
            constexpr float FilterOrder = 12.0f;

            const float cutoffFrequency =
                std::min(CutoffFrequency, sampleRate * 0.35f);

            for (std::size_t bin = 1; bin < binCount; ++bin) {

                const float frequency =
                    static_cast<float>(bin) * sampleRate /
                    static_cast<float>(FFTSize);

                const float ratio = frequency / cutoffFrequency;

                const float gain =
                    1.0f / std::sqrt(
                        1.0f + std::pow(ratio, FilterOrder)
                    );

                spectrum[bin] *= gain;
            }

            break;
        }

        //----------------------------------------------------------------------
        //  Strong frequency-dependent phase distortion
        //----------------------------------------------------------------------

        case SpectralEffect::PhaseShift: {

            constexpr float PhaseDepth = 3.0f;
            constexpr float ModulationFrequency = 600.0f;

            // Leave DC and Nyquist unchanged.
            for (std::size_t bin = 1;
                 bin < nyquistBin;
                 ++bin) {

                const float frequency =
                    static_cast<float>(bin) * sampleRate /
                    static_cast<float>(FFTSize);

                const float phaseOffset =
                    PhaseDepth * std::sin(
                        2.0f * Pi * frequency / ModulationFrequency
                    );

                // Change phase without changing magnitude.
                spectrum[bin] *= std::polar(1.0f, phaseOffset);
            }

            break;
        }
    }
}


//------------------------------------------------------------------------------
//  Process one channel using STFT and overlap-add
//------------------------------------------------------------------------------

auto processChannel(
    const Grain::Signal& input,
    int32_t channel,
    Grain::Signal& output,
    Grain::FFT& fft,
    Grain::Partials& partials,
    const std::vector<float>& window,
    std::vector<std::complex<float>>& sourceSpectrum,
    std::vector<float>& inputFrame,
    std::vector<float>& outputFrame,
    SpectralEffect effect
) -> Grain::Result
{
    const int64_t sampleCount = input.sampleCount();
    const float sampleRate = static_cast<float>(input.sampleRate());

    std::vector<float> inputSamples(
        static_cast<std::size_t>(sampleCount)
    );

    std::vector<float> outputSamples(
        static_cast<std::size_t>(sampleCount),
        0.0f
    );

    std::vector<float> normalization(
        static_cast<std::size_t>(sampleCount),
        0.0f
    );

    Grain::Result result = input.readChannel(
        channel,
        0,
        inputSamples
    );

    if (result != Grain::Result::Success) {
        return result;
    }


    //--------------------------------------------------------------------------
    //  Process overlapping frames
    //--------------------------------------------------------------------------

    const int64_t firstFrameStart =
        -static_cast<int64_t>(FFTSize - HopSize);

    for (int64_t frameStart = firstFrameStart;
         frameStart < sampleCount;
         frameStart += static_cast<int64_t>(HopSize)) {

        // Read and window the current frame.
        std::fill(inputFrame.begin(), inputFrame.end(), 0.0f);

        for (std::size_t i = 0; i < FFTSize; ++i) {

            const int64_t sampleIndex =
                frameStart + static_cast<int64_t>(i);

            if (sampleIndex >= 0 && sampleIndex < sampleCount) {

                inputFrame[i] =
                    inputSamples[static_cast<std::size_t>(sampleIndex)]
                    * window[i];
            }
        }


        //------------------------------------------------------------------
        //  Forward FFT: audio -> partials
        //------------------------------------------------------------------

        result = fft.forward(
            inputFrame,
            partials.mutSpectrum()
        );

        if (result != Grain::Result::Success) {
            return result;
        }


        //------------------------------------------------------------------
        //  Modify the partials
        //------------------------------------------------------------------

        applyEffect(
            partials,
            sourceSpectrum,
            effect,
            sampleRate
        );


        //------------------------------------------------------------------
        //  Inverse FFT: partials -> audio
        //------------------------------------------------------------------

        result = fft.inverse(
            partials.spectrum(),
            outputFrame
        );

        if (result != Grain::Result::Success) {
            return result;
        }


        //------------------------------------------------------------------
        //  Overlap-add reconstruction
        //------------------------------------------------------------------

        for (std::size_t i = 0; i < FFTSize; ++i) {

            const int64_t sampleIndex =
                frameStart + static_cast<int64_t>(i);

            if (sampleIndex < 0 || sampleIndex >= sampleCount) {
                continue;
            }

            const std::size_t outputIndex =
                static_cast<std::size_t>(sampleIndex);

            outputSamples[outputIndex] +=
                outputFrame[i] * window[i];

            normalization[outputIndex] +=
                window[i] * window[i];
        }
    }


    //--------------------------------------------------------------------------
    //  Normalize overlap-add
    //--------------------------------------------------------------------------

    for (std::size_t i = 0; i < outputSamples.size(); ++i) {

        if (normalization[i] > 1.0e-8f) {
            outputSamples[i] /= normalization[i];
        }
    }

    return output.writeChannel(
        channel,
        0,
        outputSamples
    );
}


//------------------------------------------------------------------------------
//  Process and save one effect
//------------------------------------------------------------------------------

auto processAndSave(
    const Grain::Signal& input,
    const std::filesystem::path& outputPath,
    SpectralEffect effect
) -> bool
{
    const int32_t channelCount = input.channelCount();
    const int32_t sampleRate = input.sampleRate();
    const int64_t sampleCount = input.sampleCount();

    Grain::Signal output;

    if (output.configure(
        channelCount,
        sampleRate,
        sampleCount,
        Grain::SignalSampleType::Float32
    ) != 0) {

        std::fprintf(stderr, "Failed to configure output signal.\n");
        return false;
    }


    //--------------------------------------------------------------------------
    //  Create FFT
    //--------------------------------------------------------------------------

    std::unique_ptr<Grain::FFT> fft;

    Grain::Result result = Grain::FFT::create(
        Grain::FFTConfiguration{FFTSize},
        fft
    );

    if (result != Grain::Result::Success) {
        std::fprintf(stderr, "Failed to create FFT.\n");
        return false;
    }


    //--------------------------------------------------------------------------
    //  Create partial spectrum
    //--------------------------------------------------------------------------

    std::unique_ptr<Grain::Partials> partials;

    result = Grain::Partials::create(
        FFTSize,
        partials
    );

    if (result != Grain::Result::Success) {
        std::fprintf(stderr, "Failed to create partial spectrum.\n");
        return false;
    }


    //--------------------------------------------------------------------------
    //  Prepare working buffers
    //--------------------------------------------------------------------------

    std::vector<float> window(FFTSize);

    if (!Grain::DSPWindow::hanningWindowPeriodic(
        static_cast<int32_t>(FFTSize),
        window.data()
    )) {
        std::fprintf(stderr, "Failed to create analysis window.\n");
        return false;
    }

    std::vector<std::complex<float>> sourceSpectrum(
        fft->binCount()
    );

    std::vector<float> inputFrame(FFTSize);
    std::vector<float> outputFrame(FFTSize);


    //--------------------------------------------------------------------------
    //  Process channels
    //--------------------------------------------------------------------------

    for (int32_t channel = 0; channel < channelCount; ++channel) {

        result = processChannel(
            input,
            channel,
            output,
            *fft,
            *partials,
            window,
            sourceSpectrum,
            inputFrame,
            outputFrame,
            effect
        );

        if (result != Grain::Result::Success) {

            std::fprintf(
                stderr,
                "Failed to process channel %d (error: %d).\n",
                channel,
                static_cast<int>(result)
            );

            return false;
        }
    }


    //--------------------------------------------------------------------------
    //  Protect WAV output from clipping
    //--------------------------------------------------------------------------

    float peak = 0.0f;

    for (int32_t channel = 0; channel < channelCount; ++channel) {

        for (int64_t i = 0; i < sampleCount; ++i) {

            peak = std::max(
                peak,
                std::abs(output.readFloat(channel, i))
            );
        }
    }

    if (peak > 0.98f) {

        const float scale = 0.98f / peak;

        for (int32_t channel = 0; channel < channelCount; ++channel) {

            for (int64_t i = 0; i < sampleCount; ++i) {

                output.writeFloat(
                    channel,
                    i,
                    output.readFloat(channel, i) * scale
                );
            }
        }
    }


    //--------------------------------------------------------------------------
    //  Save output
    //--------------------------------------------------------------------------

    Grain::AudioFileOptions options;
    options.format = Grain::AudioFileFormat::WAV;
    options.overwrite = true;

    const Grain::AudioFileError saveError =
        Grain::AudioFile::save(output, outputPath, options);

    if (saveError != Grain::AudioFileError::None) {

        std::fprintf(
            stderr,
            "Failed to save %s (error: %d).\n",
            outputPath.string().c_str(),
            static_cast<int>(saveError)
        );

        return false;
    }

    std::printf(
        "Saved: %s\n",
        outputPath.filename().string().c_str()
    );

    return true;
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

    if (input.sampleRate() <= 0 ||
        input.channelCount() <= 0 ||
        input.sampleCount() <= 0) {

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
    //  Pitch shift
    //--------------------------------------------------------------------------

    std::printf("\nPitch shift:\n");

    if (!processAndSave(
        input,
        outputDirectory / "fft_pitch_shift.wav",
        SpectralEffect::PitchShift
    )) return 1;


    //--------------------------------------------------------------------------
    //  Spectral low-pass filter
    //--------------------------------------------------------------------------

    std::printf("\nSpectral low-pass filter:\n");

    if (!processAndSave(
        input,
        outputDirectory / "fft_lowpass.wav",
        SpectralEffect::LowPass
    )) return 1;


    //--------------------------------------------------------------------------
    //  Spectral phase effect
    //--------------------------------------------------------------------------

    std::printf("\nSpectral phase effect:\n");

    if (!processAndSave(
        input,
        outputDirectory / "fft_phase.wav",
        SpectralEffect::PhaseShift
    )) return 1;


    std::printf(
        "\nAll FFT partials examples were saved to:\n%s\n",
        outputDirectory.string().c_str()
    );

    return 0;
}
