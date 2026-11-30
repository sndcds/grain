#include <grain/Synth/ADSR.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <array>
#include <cmath>

using namespace Grain::Synth;

TEST_CASE("ADSR starts in Idle state", "[Synth][ADSR]")
{
    ADSR adsr;

    REQUIRE(adsr.stage() == ADSRStage::Idle);
    REQUIRE(adsr.level() == 0.0f);
}


TEST_CASE("ADSR enters Attack on noteOn", "[Synth][ADSR]")
{
    ADSR adsr;

    adsr.noteOn();

    REQUIRE(adsr.stage() == ADSRStage::Attack);
    REQUIRE(adsr.level() == 0.0f);
}


TEST_CASE("ADSR enters Release on noteOff", "[Synth][ADSR]")
{
    ADSR adsr;

    adsr.noteOn();
    adsr.noteOff();

    REQUIRE(adsr.stage() == ADSRStage::Release);
}


TEST_CASE("ADSR ignores noteOff while Idle", "[Synth][ADSR]")
{
    ADSR adsr;

    adsr.noteOff();

    REQUIRE(adsr.stage() == ADSRStage::Idle);
}


TEST_CASE("ADSR reset returns to Idle", "[Synth][ADSR]")
{
    ADSR adsr;

    adsr.noteOn();
    adsr.reset();

    REQUIRE(adsr.stage() == ADSRStage::Idle);
    REQUIRE(adsr.level() == 0.0f);
}


TEST_CASE("ADSR generates an attack envelope", "[Synth][ADSR]")
{
    std::array<float, 4> output_samples {};

    std::array<AudioBufferView, 1> outputs {
        AudioBufferView { output_samples }
    };

    const AudioProcessContext process_context {
        .sample_rate_ = 4.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    const AudioProcessorContext processor_context {
        .process_context_ = process_context,
        .inputs_ = {},
        .outputs_ = outputs
    };

    ADSR adsr;
    adsr.prepare(process_context);
    adsr.setAttack(1.0f);
    adsr.noteOn();
    adsr.process(processor_context);

    REQUIRE(output_samples[0] == Catch::Approx(0.25f));
    REQUIRE(output_samples[1] == Catch::Approx(0.5f));
    REQUIRE(output_samples[2] == Catch::Approx(0.75f));
    REQUIRE(output_samples[3] == Catch::Approx(1.0f));
    REQUIRE(adsr.stage() == ADSRStage::Decay);
}


TEST_CASE("ADSR transitions from Decay to Sustain", "[Synth][ADSR]")
{
    std::array<float, 4> output_samples {};

    std::array<AudioBufferView, 1> outputs {
        AudioBufferView { output_samples }
    };

    const AudioProcessContext process_context {
        .sample_rate_ = 4.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    const AudioProcessorContext processor_context {
        .process_context_ = process_context,
        .inputs_ = {},
        .outputs_ = outputs
    };

    ADSR adsr;
    adsr.prepare(process_context);
    adsr.setAttack(0.0f);
    adsr.setDecay(0.5f);
    adsr.setSustain(0.5f);
    adsr.noteOn();

    adsr.process(processor_context);

    REQUIRE(output_samples[0] == Catch::Approx(1.0f));
    REQUIRE(output_samples[1] == Catch::Approx(0.75f));
    REQUIRE(output_samples[2] == Catch::Approx(0.5f));
    REQUIRE(output_samples[3] == Catch::Approx(0.5f));

    REQUIRE(adsr.stage() == ADSRStage::Sustain);
}


TEST_CASE("ADSR generates a Release envelope", "[Synth][ADSR]")
{
    std::array<float, 4> output_samples {};

    std::array<AudioBufferView, 1> outputs {
        AudioBufferView { output_samples }
    };

    const AudioProcessContext process_context {
        .sample_rate_ = 4.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    const AudioProcessorContext processor_context {
        .process_context_ = process_context,
        .inputs_ = {},
        .outputs_ = outputs
    };

    ADSR adsr;
    adsr.prepare(process_context);
    adsr.setAttack(0.0f);
    adsr.setDecay(0.0f);
    adsr.setSustain(0.5f);
    adsr.setRelease(1.0f);

    adsr.noteOn();
    adsr.process(processor_context);

    adsr.noteOff();
    adsr.process(processor_context);

    REQUIRE(output_samples[0] == Catch::Approx(0.375f));
    REQUIRE(output_samples[1] == Catch::Approx(0.25f));
    REQUIRE(output_samples[2] == Catch::Approx(0.125f));
    REQUIRE(output_samples[3] == Catch::Approx(0.0f));

    REQUIRE(adsr.stage() == ADSRStage::Idle);
}


TEST_CASE("ADSR retriggers from zero", "[Synth][ADSR]")
{
    std::array<float, 4> output_samples {};

    std::array<AudioBufferView, 1> outputs {
        AudioBufferView { output_samples }
    };

    const AudioProcessContext process_context {
        .sample_rate_ = 4.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    const AudioProcessorContext processor_context {
        .process_context_ = process_context,
        .inputs_ = {},
        .outputs_ = outputs
    };

    ADSR adsr;
    adsr.prepare(process_context);
    adsr.setAttack(0.0f);
    adsr.setDecay(0.0f);
    adsr.setSustain(0.5f);

    adsr.noteOn();
    adsr.process(processor_context);

    REQUIRE(adsr.stage() == ADSRStage::Sustain);
    REQUIRE(adsr.level() == Catch::Approx(0.5f));

    adsr.setAttack(1.0f);
    adsr.noteOn();
    adsr.process(processor_context);

    REQUIRE(output_samples[0] == Catch::Approx(0.25f));
    REQUIRE(adsr.stage() == ADSRStage::Decay);
}


TEST_CASE("ADSR handles zero-duration Release", "[Synth][ADSR]")
{
    std::array<float, 4> output_samples {};

    std::array<AudioBufferView, 1> outputs {
        AudioBufferView { output_samples }
    };

    const AudioProcessContext process_context {
        .sample_rate_ = 4.0,
        .block_size_ = 4,
        .block_position_ = 0
    };

    const AudioProcessorContext processor_context {
        .process_context_ = process_context,
        .inputs_ = {},
        .outputs_ = outputs
    };

    ADSR adsr;
    adsr.prepare(process_context);
    adsr.setAttack(0.0f);
    adsr.setDecay(0.0f);
    adsr.setSustain(0.5f);
    adsr.setRelease(0.0f);

    adsr.noteOn();
    adsr.process(processor_context);

    adsr.noteOff();
    adsr.process(processor_context);

    REQUIRE(output_samples[0] == Catch::Approx(0.0f));
    REQUIRE(adsr.stage() == ADSRStage::Idle);
    REQUIRE(adsr.level() == Catch::Approx(0.0f));
}