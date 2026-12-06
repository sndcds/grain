#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <vector>

#include "../../include/Grain.hpp"

int main(int argc, char* argv[]) {
    using namespace Grain::Synth;

    if (argc < 2) {
        std::fprintf(stderr, "Usage: SynthRenderDemo <synth-json-file>\n");
        return 1;
    }

    const Grain::String json_file_path{argv[1]};

    //--------------------------------------------------------------------------
    //  Audio configuration
    //--------------------------------------------------------------------------

    constexpr std::size_t channel_count = 2;
    constexpr std::size_t sample_rate = 48000;
    constexpr std::size_t duration_seconds = 5;
    constexpr std::size_t sample_count = sample_rate * duration_seconds;
    constexpr std::size_t maximum_block_size = 512;

    //--------------------------------------------------------------------------
    //  Configure the output signal
    //--------------------------------------------------------------------------

    Grain::Signal signal;

    const int32_t configure_error = signal.configure(
        static_cast<int32_t>(channel_count),
        static_cast<int32_t>(sample_rate),
        static_cast<int64_t>(sample_count),
        Grain::SignalSampleType::Float32
    );

    if (configure_error != 0) {
        std::fprintf(stderr, "Failed to configure signal (error code: %d).\n", configure_error);
        return 1;
    }

    float* samples = static_cast<float*>(signal.mutDataPtr());

    if (samples == nullptr) {
        std::fprintf(stderr, "Signal has no data buffer.\n");
        return 1;
    }

    //------------------------------------------------------------------------------
    //  Load the synth definition from JSON
    //------------------------------------------------------------------------------

    Grain::JSONWalker json_walker;

    if (!json_walker.loadFromFile(json_file_path)) {
        std::fprintf(
            stderr,
            "Failed to load synth-example.json: %s\n",
            json_walker.lastError().c_str()
        );
        return 1;
    }

    const Grain::JSONAccessor synth_document{json_walker.jsonRoot()};

    //------------------------------------------------------------------------------
    //  Build the synth from JSON
    //------------------------------------------------------------------------------

    const AudioProcessContext process_context{
        .sample_rate = static_cast<double>(sample_rate),
        .maximum_block_size = maximum_block_size,
        .channel_count = channel_count
    };

    SynthBuilder synth;
    SynthJSONLoader loader{synth};

    const SynthJSONLoadResult load_result = loader.load(
        synth_document,
        process_context
    );

    if (!load_result.isSuccess()) {
        std::fprintf(
            stderr,
            "Failed to load synth JSON (error code: %d).\n",
            static_cast<int>(load_result.error)
        );
        return 1;
    }

    std::printf("Successfully loaded synth from JSON.\n");

    //--------------------------------------------------------------------------
    //  Render the synth into the signal buffer
    //--------------------------------------------------------------------------

    std::vector<float> left_buffer(maximum_block_size);
    std::vector<float> right_buffer(maximum_block_size);

    std::array<std::span<float>, channel_count> output_channels{
        std::span<float>{left_buffer},
        std::span<float>{right_buffer}
    };

    std::size_t rendered_samples = 0;

    while (rendered_samples < sample_count) {
        const std::size_t block_sample_count = std::min(
            maximum_block_size,
            sample_count - rendered_samples
        );

        const AudioOutputBlock output_block{
            .channels = std::span<std::span<float>>{output_channels},
            .sample_count = block_sample_count
        };

        const AudioGraphRenderResult render_result = synth.render(output_block);

        if (!render_result.isSuccess()) {
            std::fprintf(
                stderr,
                "Audio rendering failed (error code: %d).\n",
                static_cast<int>(render_result.error)
            );
            return 1;
        }

        // Copy planar renderer output into the interleaved Signal buffer.

        for (std::size_t sample_index = 0;
             sample_index < block_sample_count;
             ++sample_index) {
            const std::size_t output_index = rendered_samples + sample_index;

            samples[output_index * channel_count] = output_channels[0][sample_index];
            samples[output_index * channel_count + 1] = output_channels[1][sample_index];
        }

        rendered_samples += block_sample_count;
    }

    std::printf(
        "Rendered %zu samples using SynthBuilder.\n",
        rendered_samples
    );

    //--------------------------------------------------------------------------
    //  Save the signal as WAV
    //--------------------------------------------------------------------------

    Grain::AudioFileOptions wav_options;
    wav_options.format = Grain::AudioFileFormat::WAV;
    wav_options.overwrite = true;

    const Grain::AudioFileError wav_error = Grain::AudioFile::save(
        signal,
        "demo.wav",
        wav_options
    );

    if (wav_error != Grain::AudioFileError::None) {
        std::fprintf(
            stderr,
            "Failed to save WAV file (error code: %d).\n",
            static_cast<int>(wav_error)
        );
        return 1;
    }

    std::printf("Saved demo.wav.\n");

    //--------------------------------------------------------------------------
    //  Load the WAV file into another signal
    //--------------------------------------------------------------------------

    Grain::Signal decoded_signal;

    const Grain::AudioFileError load_error = Grain::AudioFile::load(
        decoded_signal,
        "demo.wav"
    );

    if (load_error != Grain::AudioFileError::None) {
        std::fprintf(
            stderr,
            "Failed to load WAV file (error code: %d).\n",
            static_cast<int>(load_error)
        );
        return 1;
    }

    std::printf(
        "Loaded demo.wav (%d channels, %d Hz, %lld samples).\n",
        decoded_signal.channelCount(),
        decoded_signal.sampleRate(),
        static_cast<long long>(decoded_signal.sampleCount())
    );

    //--------------------------------------------------------------------------
    //  Save the decoded signal as MP3
    //--------------------------------------------------------------------------

    Grain::AudioFileOptions mp3_options;
    mp3_options.format = Grain::AudioFileFormat::MP3;
    mp3_options.bit_rate = 192000;
    mp3_options.overwrite = true;

    const Grain::AudioFileError mp3_error = Grain::AudioFile::save(
        decoded_signal,
        "demo.mp3",
        mp3_options
    );

    if (mp3_error != Grain::AudioFileError::None) {
        std::fprintf(
            stderr,
            "Failed to save MP3 file (error code: %d).\n",
            static_cast<int>(mp3_error)
        );
        return 1;
    }

    std::printf("Saved demo.mp3.\n");

    return 0;
}
