#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <span>
#include <vector>

#include "../../include/Grain.hpp"

#include <grain/Synth/ADSREnvelopeNode.hpp>
#include <grain/Synth/AudioGraph.hpp>
#include <grain/Synth/AudioGraphCompiler.hpp>
#include <grain/Synth/AudioGraphRenderer.hpp>
#include <grain/Synth/AudioOutputBlock.hpp>
#include <grain/Synth/AudioProcessContext.hpp>
#include <grain/Synth/AudioRenderPlan.hpp>
#include <grain/Synth/BiquadFilterNode.hpp>
#include <grain/Synth/GainNode.hpp>
#include <grain/Synth/LFONode.hpp>
#include <grain/Synth/SawtoothOscillatorNode.hpp>
#include <grain/Synth/Wire.hpp>

int main() {
    constexpr std::size_t channel_count = 2;
    constexpr std::size_t sample_rate = 48000;
    constexpr std::size_t duration_seconds = 5;

    constexpr std::size_t sample_count =
        sample_rate * duration_seconds;

    constexpr std::size_t maximum_block_size = 512;

    constexpr double oscillator_frequency = 110.0;
    constexpr double lfo_frequency = 0.5;

    constexpr float amplitude = 0.5F;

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
        std::fprintf(
            stderr,
            "Failed to configure signal (error code: %d).\n",
            configure_error
        );

        return 1;
    }

    float* samples = static_cast<float*>(signal.mutDataPtr());

    if (samples == nullptr) {
        std::fprintf(stderr, "Signal has no data buffer.\n");
        return 1;
    }

    //--------------------------------------------------------------------------
    //  Create the audio graph
    //--------------------------------------------------------------------------

    Grain::Synth::AudioGraph graph;

    auto oscillator =
        std::make_unique<Grain::Synth::SawtoothOscillatorNode>();

    auto filter =
        std::make_unique<Grain::Synth::BiquadFilterNode>(
            Grain::Synth::ChannelLayout::Stereo,
            Grain::Synth::BiquadFilterNode::Type::LowPass
        );

    auto lfo =
        std::make_unique<Grain::Synth::LFONode>();

    auto modulation_gain =
        std::make_unique<Grain::Synth::GainNode>();

    auto envelope =
        std::make_unique<Grain::Synth::ADSREnvelopeNode>();

    auto envelope_gain =
        std::make_unique<Grain::Synth::GainNode>();

    //--------------------------------------------------------------------------
    //  Configure the oscillator
    //--------------------------------------------------------------------------

    if (!oscillator->setFrequency(oscillator_frequency) ||
        !oscillator->setAmplitude(amplitude)) {
        std::fprintf(stderr, "Failed to configure oscillator.\n");
        return 1;
    }

    oscillator->setVibratoDepth(0.7);

    //--------------------------------------------------------------------------
    //  Configure the filter
    //--------------------------------------------------------------------------

    if (!filter->setFrequency(1200.0F) ||
        !filter->setQ(3.70710678F)) {
        std::fprintf(stderr, "Failed to configure filter.\n");
        return 1;
    }

    filter->setFrequencyModulationDepth(36.0F);


    //--------------------------------------------------------------------------
    //  Configure the LFO
    //--------------------------------------------------------------------------

    if (!lfo->setFrequency(lfo_frequency)) {
        std::fprintf(stderr, "Failed to configure LFO.\n");
        return 1;
    }

    //--------------------------------------------------------------------------
    //  Configure the gain stages
    //--------------------------------------------------------------------------

    modulation_gain->setGain(1.0F);
    envelope_gain->setGain(1.0F);

    //--------------------------------------------------------------------------
    //  Configure the ADSR envelope
    //--------------------------------------------------------------------------

    envelope->setUseDelay(true);
    envelope->setUseAttack(true);
    envelope->setUseHold(true);
    envelope->setUseSustain(true);
    envelope->setUseRelease(true);
    envelope->setAttackConvex(true);

    if (!envelope->setDelay(0.1) ||
        !envelope->setAttack(0.8) ||
        !envelope->setHold(0.2) ||
        !envelope->setDecay(0.8) ||
        !envelope->setSustain(0.75F) ||
        !envelope->setSustainDuration(2.0) ||
        !envelope->setRelease(1.1) ||
        !envelope->setFadeIn(0.02) ||
        !envelope->setFadeOut(0.05) ||
        !envelope->setAttackExponent(10.0F)) {
        std::fprintf(stderr, "Failed to configure ADSR envelope.\n");
        return 1;
    }

    //--------------------------------------------------------------------------
    //  Add nodes to the graph
    //--------------------------------------------------------------------------

    const auto oscillator_id =
        graph.addNode(std::move(oscillator));

    const auto filter_id =
        graph.addNode(std::move(filter));

    const auto lfo_id =
        graph.addNode(std::move(lfo));

    const auto modulation_gain_id =
        graph.addNode(std::move(modulation_gain));

    const auto envelope_id =
        graph.addNode(std::move(envelope));

    const auto envelope_gain_id =
        graph.addNode(std::move(envelope_gain));

    if (!oscillator_id ||
        !filter_id ||
        !lfo_id ||
        !modulation_gain_id ||
        !envelope_id ||
        !envelope_gain_id) {
        std::fprintf(stderr, "Failed to add nodes to audio graph.\n");
        return 1;
    }

    //--------------------------------------------------------------------------
    //  Connect the graph
    //
    //  SawtoothOscillator --Audio--> BiquadFilter --Audio----\
    //                                                         ModulationGain
    //  LFONode ------------Control--> Oscillator              |
    //                                                         |
    //  ADSREnvelope -------Control----------------------------|
    //                                                         |
    //                                                   EnvelopeGain
    //                                                         |
    //                                                       Output
    //--------------------------------------------------------------------------

    if (!graph.addWire({
            .source_node_id = *oscillator_id,
            .source_output_index = 0,
            .destination_node_id = *filter_id,
            .destination_input_index = 0
        }) ||
        !graph.addWire({
            .source_node_id = *filter_id,
            .source_output_index = 0,
            .destination_node_id = *modulation_gain_id,
            .destination_input_index = 0
        }) ||
        !graph.addWire({
            .source_node_id = *lfo_id,
            .source_output_index = 0,
            .destination_node_id = *oscillator_id,
            .destination_input_index = 0
        }) ||
        !graph.addWire({
            .source_node_id = *lfo_id,
            .source_output_index = 0,
            .destination_node_id = *filter_id,
            .destination_input_index = 1
        }) ||
        !graph.addWire({
            .source_node_id = *modulation_gain_id,
            .source_output_index = 0,
            .destination_node_id = *envelope_gain_id,
            .destination_input_index = 0
        }) ||
        !graph.addWire({
            .source_node_id = *envelope_id,
            .source_output_index = 0,
            .destination_node_id = *envelope_gain_id,
            .destination_input_index = 1
        })) {
        std::fprintf(stderr, "Failed to connect audio graph.\n");
        return 1;
    }

    //--------------------------------------------------------------------------
    //  Compile the graph
    //--------------------------------------------------------------------------

    const Grain::Synth::AudioProcessContext process_context{
        .sample_rate = static_cast<double>(sample_rate),
        .maximum_block_size = maximum_block_size,
        .channel_count = channel_count
    };

    Grain::Synth::AudioGraphCompiler compiler;
    Grain::Synth::AudioRenderPlan render_plan;

    const Grain::Synth::AudioGraphCompileResult compile_result =
        compiler.compile(graph, process_context, render_plan);

    if (!compile_result.isSuccess()) {
        std::fprintf(
            stderr,
            "Failed to compile audio graph (error code: %d).\n",
            static_cast<int>(compile_result.error)
        );

        return 1;
    }

    //--------------------------------------------------------------------------
    //  Prepare the graph renderer
    //--------------------------------------------------------------------------

    Grain::Synth::AudioGraphRenderer renderer;

    const Grain::Synth::AudioGraphRenderResult prepare_result =
        renderer.prepare(render_plan, *envelope_gain_id, 0);

    if (!prepare_result.isSuccess()) {
        std::fprintf(
            stderr,
            "Failed to prepare audio renderer (error code: %d).\n",
            static_cast<int>(prepare_result.error)
        );

        return 1;
    }

    //--------------------------------------------------------------------------
    //  Render the graph into the signal buffer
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

        const Grain::Synth::AudioOutputBlock output_block{
            .channels = std::span<std::span<float>>{output_channels},
            .sample_count = block_sample_count
        };

        const Grain::Synth::AudioGraphRenderResult render_result =
            renderer.render(output_block);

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
            const std::size_t output_index =
                rendered_samples + sample_index;

            samples[output_index * channel_count + 0] =
                output_channels[0][sample_index];

            samples[output_index * channel_count + 1] =
                output_channels[1][sample_index];
        }

        rendered_samples += block_sample_count;
    }

    std::printf(
        "Rendered %zu samples using the Synth audio graph.\n",
        rendered_samples
    );

    //--------------------------------------------------------------------------
    //  Save the signal as WAV
    //--------------------------------------------------------------------------

    Grain::AudioFileOptions wav_options;

    wav_options.format = Grain::AudioFileFormat::WAV;
    wav_options.overwrite = true;

    const Grain::AudioFileError wav_error =
        Grain::AudioFile::save(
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

    const Grain::AudioFileError load_error =
        Grain::AudioFile::load(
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

    const Grain::AudioFileError mp3_error =
        Grain::AudioFile::save(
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