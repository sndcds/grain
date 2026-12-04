#include <grain/Signal/AudioFile.hpp>
#include <grain/Signal/Signal.hpp>

#include <grain/Synth/AudioGraph.hpp>
#include <grain/Synth/AudioGraphCompiler.hpp>
#include <grain/Synth/AudioGraphRenderer.hpp>
#include <grain/Synth/SawtoothOscillatorNode.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <span>
#include <vector>

int main() {
    using namespace Grain;
    using namespace Grain::Synth;

    constexpr int32_t channel_count = 2;
    constexpr int32_t sample_rate = 48000;
    constexpr int64_t duration_seconds = 3;

    constexpr int64_t total_sample_count =
        static_cast<int64_t>(sample_rate) * duration_seconds;

    constexpr std::size_t maximum_block_size = 512;

    // Create the oscillator.
    AudioGraph graph;

    auto oscillator = std::make_unique<SawtoothOscillatorNode>();
    SawtoothOscillatorNode* oscillator_ptr = oscillator.get();

    const auto oscillator_id = graph.addNode(std::move(oscillator));

    if (!oscillator_id.has_value()) {
        std::fprintf(stderr, "Failed to add oscillator to graph.\n");
        return 1;
    }

    if (!oscillator_ptr->setFrequency(440.0) ||
        !oscillator_ptr->setAmplitude(0.5F)) {
        std::fprintf(stderr, "Failed to configure oscillator.\n");
        return 1;
    }

    // Compile and prepare the graph.
    const AudioProcessContext process_context{
        .sample_rate = static_cast<double>(sample_rate),
        .maximum_block_size = maximum_block_size,
        .channel_count = channel_count
    };

    AudioGraphCompiler compiler;
    AudioRenderPlan plan;

    const AudioGraphCompileResult compile_result =
        compiler.compile(graph, process_context, plan);

    if (!compile_result.isSuccess()) {
        std::fprintf(stderr, "Failed to compile audio graph.\n");
        return 1;
    }

    AudioGraphRenderer renderer;

    const AudioGraphRenderResult prepare_result =
        renderer.prepare(plan, *oscillator_id, 0);

    if (!prepare_result.isSuccess()) {
        std::fprintf(stderr, "Failed to prepare audio renderer.\n");
        plan.unprepare();
        return 1;
    }

    // Configure the destination Signal.
    Signal signal;

    const int32_t configure_result = signal.configure(
        channel_count,
        sample_rate,
        total_sample_count,
        SignalSampleType::Float32
    );

    if (configure_result != SignalData::kErrNone) {
        std::fprintf(stderr, "Failed to configure Signal.\n");
        renderer.reset();
        plan.unprepare();
        return 1;
    }

    // Allocate reusable output buffers.
    std::array<std::vector<float>, 2> output_data{
        std::vector<float>(maximum_block_size),
        std::vector<float>(maximum_block_size)
    };

    std::array<std::span<float>, 2> output_channels{
        output_data[0],
        output_data[1]
    };

    // Render the complete signal in blocks.
    int64_t rendered_sample_count = 0;

    while (rendered_sample_count < total_sample_count) {
        const std::size_t remaining_samples =
            static_cast<std::size_t>(
                total_sample_count - rendered_sample_count
            );

        const std::size_t block_sample_count =
            std::min(maximum_block_size, remaining_samples);

        const AudioOutputBlock output{
            .channels = output_channels,
            .sample_count = block_sample_count
        };

        const AudioGraphRenderResult render_result =
            renderer.render(output);

        if (!render_result.isSuccess()) {
            std::fprintf(stderr, "Audio rendering failed.\n");
            renderer.reset();
            plan.unprepare();
            return 1;
        }

        const std::span<const float> left{
            output_data[0].data(),
            block_sample_count
        };

        const std::span<const float> right{
            output_data[1].data(),
            block_sample_count
        };

        if (signal.writeChannel(0, rendered_sample_count, left) != Result::Success ||
            signal.writeChannel(1, rendered_sample_count, right) != Result::Success) {
            std::fprintf(stderr, "Failed to copy rendered samples into Signal.\n");
            renderer.reset();
            plan.unprepare();
            return 1;
        }

        rendered_sample_count +=
            static_cast<int64_t>(block_sample_count);
    }

    // Release the rendering resources before saving.
    renderer.reset();
    plan.unprepare();

    // Save the completed signal as WAV.
    AudioFileOptions wav_options;
    wav_options.format = AudioFileFormat::WAV;
    wav_options.overwrite = true;

    const AudioFileError save_result =
        AudioFile::save(signal, "sawtooth.wav", wav_options);

    if (save_result != AudioFileError::None) {
        std::fprintf(
            stderr,
            "Failed to save WAV file (error code: %d).\n",
            static_cast<int>(save_result)
        );
        return 1;
    }

    std::printf(
        "Saved sawtooth.wav: %lld samples, %d Hz, %d channels.\n",
        static_cast<long long>(signal.sampleCount()),
        signal.sampleRate(),
        signal.channelCount()
    );

    return 0;
}
