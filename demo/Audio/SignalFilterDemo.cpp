
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <vector>

#include <Grain.hpp>


namespace {


auto processAndSave(
    const Grain::Signal& input,
    Grain::DSP::Filter& filter,
    const std::filesystem::path& output_path
) -> bool {

    const int32_t channel_count = input.channelCount();
    const int32_t sample_rate = input.sampleRate();
    const int64_t sample_count = input.sampleCount();

    Grain::Signal output;

    if (output.configure(
        channel_count,
        sample_rate,
        sample_count,
        Grain::SignalSampleType::Float32
    ) != 0) {

        std::fprintf(stderr, "Failed to configure output signal.\n");
        return false;
    }

    std::vector<float> samples(
        static_cast<std::size_t>(sample_count)
    );

    for (int32_t channel = 0; channel < channel_count; ++channel) {

        Grain::Signal mono_output;

        filter.reset();

        const Grain::Result process_result =
            Grain::SignalFilter::apply(
                input,
                channel,
                0,
                sample_count,
                filter,
                mono_output
            );

        if (process_result != Grain::Result::Success) {
            std::fprintf(
                stderr,
                "Failed to process channel %d (error: %d).\n",
                channel,
                static_cast<int>(process_result)
            );
            return false;
        }

        const Grain::Result read_result =
            mono_output.readChannel(0, 0, samples);

        if (read_result != Grain::Result::Success) {
            std::fprintf(stderr, "Failed to read processed channel.\n");
            return false;
        }

        const Grain::Result write_result =
            output.writeChannel(channel, 0, samples);

        if (write_result != Grain::Result::Success) {
            std::fprintf(stderr, "Failed to write processed channel.\n");
            return false;
        }
    }

    // Protect the 16-bit PCM WAV output from clipping.
    float peak = 0.0f;

    for (int32_t channel = 0; channel < channel_count; ++channel) {
        for (int64_t i = 0; i < sample_count; ++i) {
            peak = std::max(
                peak,
                std::abs(output.readFloat(channel, i))
            );
        }
    }

    if (peak > 0.98f) {
        const float scale = 0.98f / peak;

        for (int32_t channel = 0; channel < channel_count; ++channel) {
            for (int64_t i = 0; i < sample_count; ++i) {
                output.writeFloat(
                    channel,
                    i,
                    output.readFloat(channel, i) * scale
                );
            }
        }
    }

    Grain::AudioFileOptions options;
    options.format = Grain::AudioFileFormat::WAV;
    options.overwrite = true;

    const Grain::AudioFileError save_error =
        Grain::AudioFile::save(output, output_path, options);

    if (save_error != Grain::AudioFileError::None) {
        std::fprintf(
            stderr,
            "Failed to save %s (error: %d).\n",
            output_path.string().c_str(),
            static_cast<int>(save_error)
        );
        return false;
    }

    std::printf("Saved: %s\n", output_path.filename().string().c_str());
    return true;
}


auto runFilter(
    const Grain::Signal& input,
    const std::filesystem::path& output_directory,
    const char* filename,
    Grain::DSP::Filter& filter,
    Grain::Result configure_result
) -> bool {

    if (configure_result != Grain::Result::Success) {
        std::fprintf(
            stderr,
            "Failed to configure filter for %s (error: %d).\n",
            filename,
            static_cast<int>(configure_result)
        );
        return false;
    }

    return processAndSave(
        input,
        filter,
        output_directory / filename
    );
}


} // namespace


int main(int argc, char* argv[])
{
    //--------------------------------------------------------------------------
    //  Command-line arguments
    //--------------------------------------------------------------------------

    if (argc != 3) {
        std::fprintf(
            stderr,
            "Usage: signal_filter_demo <input-file> <output-directory>\n"
        );
        return 1;
    }

    const std::filesystem::path input_path = argv[1];
    const std::filesystem::path output_directory = argv[2];


    //--------------------------------------------------------------------------
    //  Load input signal
    //--------------------------------------------------------------------------

    Grain::Signal input_signal;

    const Grain::AudioFileError load_error =
        Grain::AudioFile::load(input_signal, input_path);

    if (load_error != Grain::AudioFileError::None) {
        std::fprintf(
            stderr,
            "Failed to load input file (error code: %d).\n",
            static_cast<int>(load_error)
        );
        return 1;
    }

    const int32_t sample_rate = input_signal.sampleRate();
    const float nyquist = static_cast<float>(sample_rate) * 0.5f;

    if (sample_rate <= 0 ||
        input_signal.channelCount() <= 0 ||
        input_signal.sampleCount() <= 0) {

        std::fprintf(stderr, "Input signal has invalid dimensions.\n");
        return 1;
    }

    std::printf(
        "Loaded: %s\n"
        "  Channels:    %d\n"
        "  Sample rate: %d Hz\n"
        "  Samples:     %lld\n",
        input_path.string().c_str(),
        input_signal.channelCount(),
        sample_rate,
        static_cast<long long>(input_signal.sampleCount())
    );


    //--------------------------------------------------------------------------
    //  Create output directory
    //--------------------------------------------------------------------------

    std::error_code filesystem_error;

    std::filesystem::create_directories(
        output_directory,
        filesystem_error
    );

    if (filesystem_error) {
        std::fprintf(
            stderr,
            "Failed to create output directory: %s\n",
            filesystem_error.message().c_str()
        );
        return 1;
    }


    //--------------------------------------------------------------------------
    //  Common filter parameters
    //--------------------------------------------------------------------------

    const float frequency = std::min(1000.0f, nyquist * 0.25f);
    const float low_frequency = frequency * 0.5f;
    const float high_frequency = frequency * 2.0f;

    if (frequency <= 0.0f) {
        std::fprintf(stderr, "Sample rate is too low for these examples.\n");
        return 1;
    }


    //--------------------------------------------------------------------------
    //  Biquad filters
    //--------------------------------------------------------------------------

    std::printf("\nBiquad filters:\n");

    {
        Grain::DSP::BiquadFilter filter;

        if (!runFilter(
            input_signal, output_directory, "biquad_lowpass.wav", filter,
            filter.configure(
                Grain::DSP::BiquadFilter::Type::LowPass,
                static_cast<float>(sample_rate),
                frequency
            )
        )) return 1;
    }

    {
        Grain::DSP::BiquadFilter filter;

        if (!runFilter(
            input_signal, output_directory, "biquad_highpass.wav", filter,
            filter.configure(
                Grain::DSP::BiquadFilter::Type::HighPass,
                static_cast<float>(sample_rate),
                frequency
            )
        )) return 1;
    }

    {
        Grain::DSP::BiquadFilter filter;

        if (!runFilter(
            input_signal, output_directory, "biquad_bandpass.wav", filter,
            filter.configure(
                Grain::DSP::BiquadFilter::Type::BandPass,
                static_cast<float>(sample_rate),
                frequency
            )
        )) return 1;
    }

    {
        Grain::DSP::BiquadFilter filter;

        if (!runFilter(
            input_signal, output_directory, "biquad_notch.wav", filter,
            filter.configure(
                Grain::DSP::BiquadFilter::Type::Notch,
                static_cast<float>(sample_rate),
                frequency
            )
        )) return 1;
    }

    {
        Grain::DSP::BiquadFilter filter;

        if (!runFilter(
            input_signal, output_directory, "biquad_peak.wav", filter,
            filter.configure(
                Grain::DSP::BiquadFilter::Type::Peak,
                static_cast<float>(sample_rate),
                frequency,
                1.0f,
                6.0f
            )
        )) return 1;
    }

    {
        Grain::DSP::BiquadFilter filter;

        if (!runFilter(
            input_signal, output_directory, "biquad_lowshelf.wav", filter,
            filter.configure(
                Grain::DSP::BiquadFilter::Type::LowShelf,
                static_cast<float>(sample_rate),
                frequency,
                0.70710678f,
                6.0f
            )
        )) return 1;
    }

    {
        Grain::DSP::BiquadFilter filter;

        if (!runFilter(
            input_signal, output_directory, "biquad_highshelf.wav", filter,
            filter.configure(
                Grain::DSP::BiquadFilter::Type::HighShelf,
                static_cast<float>(sample_rate),
                frequency,
                0.70710678f,
                6.0f
            )
        )) return 1;
    }


    //--------------------------------------------------------------------------
    //  First-order filters
    //--------------------------------------------------------------------------

    std::printf("\nFirst-order filters:\n");

    {
        Grain::DSP::FirstOrderFilter filter;

        if (!runFilter(
            input_signal, output_directory, "firstorder_lowpass.wav", filter,
            filter.configure(
                Grain::DSP::FirstOrderFilter::Type::LowPass,
                static_cast<float>(sample_rate),
                frequency
            )
        )) return 1;
    }

    {
        Grain::DSP::FirstOrderFilter filter;

        if (!runFilter(
            input_signal, output_directory, "firstorder_highpass.wav", filter,
            filter.configure(
                Grain::DSP::FirstOrderFilter::Type::HighPass,
                static_cast<float>(sample_rate),
                frequency
            )
        )) return 1;
    }


    //--------------------------------------------------------------------------
    //  Butterworth filters
    //--------------------------------------------------------------------------

    std::printf("\nButterworth filters:\n");

    {
        Grain::DSP::ButterworthFilter filter;

        if (!runFilter(
            input_signal, output_directory, "butterworth_lowpass.wav", filter,
            filter.configure(
                Grain::DSP::ButterworthFilter::Type::LowPass,
                static_cast<float>(sample_rate),
                frequency,
                4
            )
        )) return 1;
    }

    {
        Grain::DSP::ButterworthFilter filter;

        if (!runFilter(
            input_signal, output_directory, "butterworth_highpass.wav", filter,
            filter.configure(
                Grain::DSP::ButterworthFilter::Type::HighPass,
                static_cast<float>(sample_rate),
                frequency,
                4
            )
        )) return 1;
    }


    //--------------------------------------------------------------------------
    //  Ladder filter
    //--------------------------------------------------------------------------

    std::printf("\nLadder filter:\n");

    {
        Grain::DSP::LadderFilter filter;

        if (!runFilter(
            input_signal, output_directory, "ladder.wav", filter,
            filter.configure(
                static_cast<float>(sample_rate),
                frequency,
                0.35f,
                1.5f
            )
        )) return 1;
    }


    //--------------------------------------------------------------------------
    //  All-pass filter
    //--------------------------------------------------------------------------

    std::printf("\nAll-pass filter:\n");

    {
        Grain::DSP::AllPassFilter filter;

        if (!runFilter(
            input_signal, output_directory, "allpass.wav", filter,
            filter.configure(
                static_cast<float>(sample_rate),
                frequency
            )
        )) return 1;
    }


    //--------------------------------------------------------------------------
    //  Band-pass filter
    //--------------------------------------------------------------------------

    std::printf("\nBand-pass filter:\n");

    {
        Grain::DSP::BandPassFilter filter;

        if (!runFilter(
            input_signal, output_directory, "bandpass.wav", filter,
            filter.configure(
                static_cast<float>(sample_rate),
                low_frequency,
                high_frequency
            )
        )) return 1;
    }


    //--------------------------------------------------------------------------
    //  Formant filter
    //--------------------------------------------------------------------------

    std::printf("\nFormant filter:\n");

    {
        const std::array<Grain::DSP::Formant, 4> formants = {{
            { frequency * 0.7f, 180.0f, 0.0f },
            { frequency * 1.2f, 180.0f, -3.0f },
            { frequency * 2.0f, 200.0f, -6.0f },
            { frequency * 3.0f, 220.0f, -9.0f }
        }};

        Grain::DSP::FormantFilter filter;

        if (!runFilter(
            input_signal, output_directory, "formant.wav", filter,
            filter.configure(
                static_cast<float>(sample_rate),
                formants
            )
        )) return 1;
    }


    //--------------------------------------------------------------------------
    //  Feedback comb filter
    //--------------------------------------------------------------------------

    std::printf("\nFeedback comb filter:\n");

    {
        Grain::DSP::CombFilter filter;

        if (!runFilter(
            input_signal, output_directory, "comb.wav", filter,
            filter.configure(
                static_cast<float>(sample_rate),
                0.03f,
                0.5f
            )
        )) return 1;
    }


    //--------------------------------------------------------------------------
    //  Feedforward comb filter
    //--------------------------------------------------------------------------

    std::printf("\nFeedforward comb filter:\n");

    {
        Grain::DSP::FeedforwardCombFilter filter;

        if (!runFilter(
            input_signal, output_directory, "feedforward_comb.wav", filter,
            filter.configure(
                static_cast<float>(sample_rate),
                0.03f,
                0.5f
            )
        )) return 1;
    }


    //--------------------------------------------------------------------------
    //  Delay filter
    //--------------------------------------------------------------------------

    std::printf("\nDelay filter:\n");

    {
        Grain::DSP::DelayFilter filter;

        if (!runFilter(
            input_signal, output_directory, "delay.wav", filter,
            filter.configure(
                static_cast<float>(sample_rate),
                0.03f
            )
        )) return 1;
    }


    //--------------------------------------------------------------------------
    //  Multi-tap delay
    //--------------------------------------------------------------------------

    std::printf("\nMulti-tap delay:\n");

    {
        const std::array<Grain::DSP::DelayTap, 3> taps = {{
            { 0.03f, 0.60f },
            { 0.06f, 0.35f },
            { 0.09f, 0.20f }
        }};

        Grain::DSP::MultiTapDelay filter;

        if (!runFilter(
            input_signal, output_directory, "multitap_delay.wav", filter,
            filter.configure(
                static_cast<float>(sample_rate),
                taps.data(),
                taps.size()
            )
        )) return 1;
    }


    //--------------------------------------------------------------------------
    //  Finished
    //--------------------------------------------------------------------------

    std::printf(
        "\nAll filter examples were saved to:\n%s\n",
        output_directory.string().c_str()
    );

    return 0;
}
