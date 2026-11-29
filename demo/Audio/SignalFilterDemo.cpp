
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <numbers>
#include <utility>
#include <vector>

#include <Grain.hpp>


namespace {

constexpr float Pi = std::numbers::pi_v<float>;


//------------------------------------------------------------------------------
//  Modulated filter adapter
//------------------------------------------------------------------------------

template<typename FilterType, typename Modulator>
class ModulatedFilter final : public Grain::DSP::Filter {
public:
    ModulatedFilter(
        FilterType& filter,
        float sampleRate,
        float modulationRate,
        Modulator modulator
    ) noexcept
        : filter_(filter),
          sample_rate_(sampleRate),
          modulation_rate_(modulationRate),
          modulator_(std::move(modulator))
    {
    }

    using Grain::DSP::Filter::process;

    [[nodiscard]]
    auto process(float input) noexcept -> float override
    {
        const float phase =
            2.0f * Pi *
            modulation_rate_ *
            static_cast<float>(sample_index_) /
            sample_rate_;

        const float lfo = std::sin(phase);

        // Update the filter parameters for every single sample.
        const float wetMix = std::clamp(
            modulator_(filter_, lfo),
            0.0f,
            1.0f
        );

        ++sample_index_;

        const float wet = filter_.process(input);

        return input + (wet - input) * wetMix;
    }

    void reset() noexcept override
    {
        filter_.reset();
        sample_index_ = 0;
    }

private:
    FilterType& filter_;

    float sample_rate_ = 0.0f;
    float modulation_rate_ = 0.25f;

    Modulator modulator_;

    int64_t sample_index_ = 0;
};


//------------------------------------------------------------------------------
//  Modulation helpers
//------------------------------------------------------------------------------

[[nodiscard]]
auto modulatedFrequency(
    float baseFrequency,
    float lfo,
    float depthOctaves,
    float sampleRate
) noexcept -> float
{
    const float frequency =
        baseFrequency * std::exp2(depthOctaves * lfo);

    return std::clamp(
        frequency,
        1.0f,
        sampleRate * 0.45f
    );
}


[[nodiscard]]
auto modulatedValue(
    float baseValue,
    float lfo,
    float depth
) noexcept -> float
{
    return baseValue + depth * lfo;
}


//------------------------------------------------------------------------------
//  Audio processing and saving
//------------------------------------------------------------------------------

auto processAndSave(
    const Grain::Signal& input,
    Grain::DSP::Filter& filter,
    const std::filesystem::path& output_path
) -> bool
{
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


//------------------------------------------------------------------------------
//  Run a modulated filter
//------------------------------------------------------------------------------

template<typename FilterType, typename Modulator>
auto runModulated(
    const Grain::Signal& input,
    const std::filesystem::path& output_directory,
    const char* filename,
    FilterType& filter,
    Grain::Result configure_result,
    float sampleRate,
    float modulationRate,
    Modulator modulator
) -> bool
{
    if (configure_result != Grain::Result::Success) {
        std::fprintf(
            stderr,
            "Failed to configure filter for %s (error: %d).\n",
            filename,
            static_cast<int>(configure_result)
        );
        return false;
    }

    ModulatedFilter<FilterType, Modulator> modulatedFilter(
        filter,
        sampleRate,
        modulationRate,
        std::move(modulator)
    );

    return processAndSave(
        input,
        modulatedFilter,
        output_directory / filename
    );
}


} // namespace


//==============================================================================
//  Main
//==============================================================================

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
    const float sample_rate_f = static_cast<float>(sample_rate);
    const float nyquist = sample_rate_f * 0.5f;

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


    //==========================================================================
    //  Biquad filters
    //==========================================================================

    std::printf("\nBiquad filters:\n");

    {
        Grain::DSP::BiquadFilter filter;

        if (!runModulated(
            input_signal, output_directory, "biquad_lowpass.wav", filter,
            filter.configure(
                Grain::DSP::BiquadFilter::Type::LowPass,
                sample_rate_f, frequency
            ),
            sample_rate_f, 0.18f,
            [frequency, sample_rate_f](auto& f, float lfo) {
                static_cast<void>(f.setFrequency(
                    modulatedFrequency(frequency, lfo, 1.5f, sample_rate_f)
                ));
                static_cast<void>(f.setQ(
                    modulatedValue(0.707f, lfo, 0.35f)
                ));
                return 1.0f;
            }
        )) return 1;
    }

    {
        Grain::DSP::BiquadFilter filter;

        if (!runModulated(
            input_signal, output_directory, "biquad_highpass.wav", filter,
            filter.configure(
                Grain::DSP::BiquadFilter::Type::HighPass,
                sample_rate_f, frequency
            ),
            sample_rate_f, 0.22f,
            [frequency, sample_rate_f](auto& f, float lfo) {
                static_cast<void>(f.setFrequency(
                    modulatedFrequency(frequency, lfo, 1.5f, sample_rate_f)
                ));
                static_cast<void>(f.setQ(
                    modulatedValue(0.707f, lfo, 0.35f)
                ));
                return 1.0f;
            }
        )) return 1;
    }

    {
        Grain::DSP::BiquadFilter filter;

        if (!runModulated(
            input_signal, output_directory, "biquad_bandpass.wav", filter,
            filter.configure(
                Grain::DSP::BiquadFilter::Type::BandPass,
                sample_rate_f, frequency
            ),
            sample_rate_f, 0.16f,
            [frequency, sample_rate_f](auto& f, float lfo) {
                static_cast<void>(f.setFrequency(
                    modulatedFrequency(frequency, lfo, 1.5f, sample_rate_f)
                ));
                static_cast<void>(f.setQ(
                    modulatedValue(1.0f, lfo, 0.6f)
                ));
                return 1.0f;
            }
        )) return 1;
    }

    {
        Grain::DSP::BiquadFilter filter;

        if (!runModulated(
            input_signal, output_directory, "biquad_notch.wav", filter,
            filter.configure(
                Grain::DSP::BiquadFilter::Type::Notch,
                sample_rate_f, frequency
            ),
            sample_rate_f, 0.12f,
            [frequency, sample_rate_f](auto& f, float lfo) {
                static_cast<void>(f.setFrequency(
                    modulatedFrequency(frequency, lfo, 1.5f, sample_rate_f)
                ));
                static_cast<void>(f.setQ(
                    modulatedValue(2.0f, lfo, 1.0f)
                ));
                return 1.0f;
            }
        )) return 1;
    }

    {
        Grain::DSP::BiquadFilter filter;

        if (!runModulated(
            input_signal, output_directory, "biquad_peak.wav", filter,
            filter.configure(
                Grain::DSP::BiquadFilter::Type::Peak,
                sample_rate_f, frequency, 1.0f, 6.0f
            ),
            sample_rate_f, 0.20f,
            [frequency, sample_rate_f](auto& f, float lfo) {
                static_cast<void>(f.setFrequency(
                    modulatedFrequency(frequency, lfo, 1.0f, sample_rate_f)
                ));
                static_cast<void>(f.setQ(
                    modulatedValue(1.0f, lfo, 0.5f)
                ));
                static_cast<void>(f.setGainDB(
                    modulatedValue(6.0f, lfo, 6.0f)
                ));
                return 1.0f;
            }
        )) return 1;
    }

    {
        Grain::DSP::BiquadFilter filter;

        if (!runModulated(
            input_signal, output_directory, "biquad_lowshelf.wav", filter,
            filter.configure(
                Grain::DSP::BiquadFilter::Type::LowShelf,
                sample_rate_f, frequency, 0.70710678f, 6.0f
            ),
            sample_rate_f, 0.14f,
            [frequency, sample_rate_f](auto& f, float lfo) {
                static_cast<void>(f.setFrequency(
                    modulatedFrequency(frequency, lfo, 1.0f, sample_rate_f)
                ));
                static_cast<void>(f.setGainDB(
                    modulatedValue(6.0f, lfo, 6.0f)
                ));
                return 1.0f;
            }
        )) return 1;
    }

    {
        Grain::DSP::BiquadFilter filter;

        if (!runModulated(
            input_signal, output_directory, "biquad_highshelf.wav", filter,
            filter.configure(
                Grain::DSP::BiquadFilter::Type::HighShelf,
                sample_rate_f, frequency, 0.70710678f, 6.0f
            ),
            sample_rate_f, 0.14f,
            [frequency, sample_rate_f](auto& f, float lfo) {
                static_cast<void>(f.setFrequency(
                    modulatedFrequency(frequency, lfo, 1.0f, sample_rate_f)
                ));
                static_cast<void>(f.setGainDB(
                    modulatedValue(6.0f, lfo, 6.0f)
                ));
                return 1.0f;
            }
        )) return 1;
    }


    //==========================================================================
    //  First-order filters
    //==========================================================================

    std::printf("\nFirst-order filters:\n");

    {
        Grain::DSP::FirstOrderFilter filter;

        if (!runModulated(
            input_signal, output_directory, "firstorder_lowpass.wav", filter,
            filter.configure(
                Grain::DSP::FirstOrderFilter::Type::LowPass,
                sample_rate_f, frequency
            ),
            sample_rate_f, 0.17f,
            [frequency, sample_rate_f](auto& f, float lfo) {
                static_cast<void>(f.setFrequency(
                    modulatedFrequency(frequency, lfo, 2.0f, sample_rate_f)
                ));
                return 1.0f;
            }
        )) return 1;
    }

    {
        Grain::DSP::FirstOrderFilter filter;

        if (!runModulated(
            input_signal, output_directory, "firstorder_highpass.wav", filter,
            filter.configure(
                Grain::DSP::FirstOrderFilter::Type::HighPass,
                sample_rate_f, frequency
            ),
            sample_rate_f, 0.21f,
            [frequency, sample_rate_f](auto& f, float lfo) {
                static_cast<void>(f.setFrequency(
                    modulatedFrequency(frequency, lfo, 2.0f, sample_rate_f)
                ));
                return 1.0f;
            }
        )) return 1;
    }


    //==========================================================================
    //  Butterworth filters
    //==========================================================================

    std::printf("\nButterworth filters:\n");

    {
        Grain::DSP::ButterworthFilter filter;

        if (!runModulated(
            input_signal, output_directory, "butterworth_lowpass.wav", filter,
            filter.configure(
                Grain::DSP::ButterworthFilter::Type::LowPass,
                sample_rate_f, frequency, 4
            ),
            sample_rate_f, 0.13f,
            [frequency, sample_rate_f](auto& f, float lfo) {
                static_cast<void>(f.setFrequency(
                    modulatedFrequency(frequency, lfo, 1.5f, sample_rate_f)
                ));
                return 1.0f;
            }
        )) return 1;
    }

    {
        Grain::DSP::ButterworthFilter filter;

        if (!runModulated(
            input_signal, output_directory, "butterworth_highpass.wav", filter,
            filter.configure(
                Grain::DSP::ButterworthFilter::Type::HighPass,
                sample_rate_f, frequency, 4
            ),
            sample_rate_f, 0.19f,
            [frequency, sample_rate_f](auto& f, float lfo) {
                static_cast<void>(f.setFrequency(
                    modulatedFrequency(frequency, lfo, 1.5f, sample_rate_f)
                ));
                return 1.0f;
            }
        )) return 1;
    }


    //==========================================================================
    //  Ladder filter
    //==========================================================================

    std::printf("\nLadder filter:\n");

    {
        Grain::DSP::LadderFilter filter;

        if (!runModulated(
            input_signal, output_directory, "ladder.wav", filter,
            filter.configure(sample_rate_f, frequency, 0.35f, 1.5f),
            sample_rate_f, 0.11f,
            [frequency, sample_rate_f](auto& f, float lfo) {
                // Sweep cutoff frequency over two octaves.
                static_cast<void>(f.setFrequency(
                    modulatedFrequency(frequency, lfo, 2.0f, sample_rate_f)
                ));

                // Sweep resonance smoothly between 0.1 and 0.9.
                const float resonance =
                    0.5f + 0.4f * lfo;

                static_cast<void>(f.setResonance(
                    std::clamp(resonance, 0.1f, 0.9f)
                ));

                return 1.0f;
            }
        )) return 1;
    }


    //==========================================================================
    //  All-pass filter
    //==========================================================================

    std::printf("\nAll-pass filter:\n");

    {
        Grain::DSP::AllPassFilter filter;

        if (!runModulated(
            input_signal, output_directory, "allpass.wav", filter,
            filter.configure(sample_rate_f, frequency),
            sample_rate_f, 0.23f,
            [frequency, sample_rate_f](auto& f, float lfo) {
                static_cast<void>(f.setFrequency(
                    modulatedFrequency(frequency, lfo, 2.0f, sample_rate_f)
                ));
                static_cast<void>(f.setQ(
                    std::clamp(
                        modulatedValue(0.707f, lfo, 0.5f),
                        0.1f,
                        10.0f
                    )
                ));
                return 1.0f;
            }
        )) return 1;
    }


    //==========================================================================
    //  Band-pass filter
    //==========================================================================

    std::printf("\nBand-pass filter:\n");

    {
        Grain::DSP::BandPassFilter filter;

        if (!runModulated(
            input_signal, output_directory, "bandpass.wav", filter,
            filter.configure(sample_rate_f, low_frequency, high_frequency),
            sample_rate_f, 0.15f,
            [low_frequency, high_frequency, sample_rate_f](auto& f, float lfo) {
                const float modulation = std::exp2(1.5f * lfo);

                const float low = std::clamp(
                    low_frequency * modulation,
                    1.0f,
                    sample_rate_f * 0.20f
                );

                const float high = std::clamp(
                    high_frequency * modulation,
                    low * 1.05f,
                    sample_rate_f * 0.45f
                );

                static_cast<void>(f.setFrequencyRange(low, high));
                return 1.0f;
            }
        )) return 1;
    }


    //==========================================================================
    //  Formant filter
    //==========================================================================

    std::printf("\nFormant filter:\n");

    {
        const std::array<Grain::DSP::Formant, 4> formants = {{
            { frequency * 0.7f, 180.0f, 0.0f },
            { frequency * 1.2f, 180.0f, -3.0f },
            { frequency * 2.0f, 200.0f, -6.0f },
            { frequency * 3.0f, 220.0f, -9.0f }
        }};

        Grain::DSP::FormantFilter filter;

        if (!runModulated(
            input_signal, output_directory, "formant.wav", filter,
            filter.configure(sample_rate_f, formants),
            sample_rate_f, 0.12f,
            [](auto&, float lfo) {
                // FormantFilter currently has no parameter setters.
                // Modulate its wet/dry balance instead.
                return 0.55f + 0.35f * lfo;
            }
        )) return 1;
    }


    //==========================================================================
    //  Feedback comb filter
    //==========================================================================

    std::printf("\nFeedback comb filter:\n");

    {
        Grain::DSP::CombFilter filter;

        if (!runModulated(
            input_signal, output_directory, "comb.wav", filter,
            filter.configure(sample_rate_f, 0.03f, 0.5f),
            sample_rate_f, 0.18f,
            [](auto& f, float lfo) {
                const float feedback = std::clamp(
                    modulatedValue(0.45f, lfo, 0.35f),
                    -0.95f,
                    0.95f
                );

                static_cast<void>(f.setFeedback(feedback));
                return 1.0f;
            }
        )) return 1;
    }


    //==========================================================================
    //  Feedforward comb filter
    //==========================================================================

    std::printf("\nFeedforward comb filter:\n");

    {
        Grain::DSP::FeedforwardCombFilter filter;

        if (!runModulated(
            input_signal, output_directory, "feedforward_comb.wav", filter,
            filter.configure(sample_rate_f, 0.03f, 0.5f),
            sample_rate_f, 0.16f,
            [](auto& f, float lfo) {
                static_cast<void>(f.setGain(
                    modulatedValue(0.45f, lfo, 0.35f)
                ));
                return 1.0f;
            }
        )) return 1;
    }


    //==========================================================================
    //  Delay filter
    //==========================================================================

    std::printf("\nDelay filter:\n");

    {
        Grain::DSP::DelayFilter filter;

        if (!runModulated(
            input_signal, output_directory, "delay.wav", filter,
            filter.configure(sample_rate_f, 0.03f),
            sample_rate_f, 0.20f,
            [](auto&, float lfo) {
                // DelayFilter has no safe, allocation-free delay-time
                // modulation API. Modulate the wet/dry balance instead.
                return 0.50f + 0.40f * lfo;
            }
        )) return 1;
    }


    //==========================================================================
    //  Multi-tap delay
    //==========================================================================

    std::printf("\nMulti-tap delay:\n");

    {
        const std::array<Grain::DSP::DelayTap, 8> taps = {{
            { 0.030f, 0.65f },
            { 0.060f, 0.52f },
            { 0.090f, 0.42f },
            { 0.120f, 0.34f },
            { 0.180f, 0.27f },
            { 0.240f, 0.21f },
            { 0.320f, 0.16f },
            { 0.420f, 0.12f }
        }};

        Grain::DSP::MultiTapDelay filter;

        if (!runModulated(
            input_signal, output_directory, "multitap_delay.wav", filter,
            filter.configure(sample_rate_f, taps.data(), taps.size()),
            sample_rate_f, 0.14f,
            [baseTaps = taps](auto& f, float lfo) {
                for (std::size_t index = 0; index < f.tapCount(); ++index) {
                    Grain::DSP::DelayTap tap = baseTaps[index];

                    const float modulationDepth =
                        0.15f + 0.05f * static_cast<float>(index);

                    tap.gain *= 1.0f + modulationDepth * lfo;

                    static_cast<void>(f.setTap(index, tap));
                }

                return 1.0f;
            }
        )) return 1;
    }


    //--------------------------------------------------------------------------
    //  Finished
    //--------------------------------------------------------------------------

    std::printf(
        "\nAll modulated filter examples were saved to:\n%s\n",
        output_directory.string().c_str()
    );

    return 0;
}
