#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ---------------------------------------------------------
   Configuration
   --------------------------------------------------------- */

#define SAMPLE_RATE             44100.0
#define HOST_BLOCK_SIZE         256

#define BUFFER_SIZE             44100 * 10

/* Use 12 to demonstrate segmented feedback processing.
   Use 4800 for the JSON delayTime of 0.1 seconds. */
#define DELAY_SAMPLES            20800

#define OSCILLATOR_FREQUENCY     55.0f
#define VIBRATO_FREQUENCY        0.06f
#define VIBRATO_DEPTH            0.1f

#define FILTER_FREQUENCY         50.0f
#define FILTER_MODULATION_DEPTH  48.0f

#define MIXER_LEVEL_1            1.0f
#define MIXER_LEVEL_2            0.7f

#define AMP_GAIN                 1.0f
#define AMP_ENVELOPE_DECAY_SECONDS     9.0f
#define FILTER_ENVELOPE_DECAY_SECONDS  4.5f


/* ---------------------------------------------------------
   DSP state
   --------------------------------------------------------- */

typedef struct {
    float phase;
} OscillatorState;

typedef struct {
    float phase;
} LFOState;

typedef struct {
    uint64_t elapsed_samples;
    uint64_t decay_samples;
    int active;
} EnvelopeState;

typedef struct {
    float previous_output;
} FilterState;

typedef struct {
    OscillatorState oscillator;
    LFOState lfo;
    EnvelopeState amp_envelope;
    EnvelopeState filter_envelope;
    FilterState filter;

    float delay_buffer[DELAY_SAMPLES];
    size_t delay_position;

} SynthState;


/* ---------------------------------------------------------
   Initialization
   --------------------------------------------------------- */

static void synth_init(SynthState *state)
{
    memset(state, 0, sizeof(*state));

    state->amp_envelope.decay_samples =
        (uint64_t)(AMP_ENVELOPE_DECAY_SECONDS * SAMPLE_RATE);

    state->filter_envelope.decay_samples =
        (uint64_t)(FILTER_ENVELOPE_DECAY_SECONDS * SAMPLE_RATE);
}

static void synth_note_on(SynthState *state)
{
    state->amp_envelope.elapsed_samples = 0;
    state->amp_envelope.active = 1;

    state->filter_envelope.elapsed_samples = 0;
    state->filter_envelope.active = 1;
}


/* ---------------------------------------------------------
   LFO
   --------------------------------------------------------- */

static void lfo_process_block(
    LFOState *state,
    float *output,
    size_t count)
{
    const float phase_increment =
        VIBRATO_FREQUENCY / SAMPLE_RATE;

    for (size_t i = 0; i < count; ++i) {
        output[i] = sinf(state->phase * 2.0f * (float)M_PI);

        state->phase += phase_increment;

        if (state->phase >= 1.0f) {
            state->phase -= 1.0f;
        }
    }
}


/* ---------------------------------------------------------
   Sawtooth oscillator
   --------------------------------------------------------- */

static void oscillator_process_block(
    OscillatorState *state,
    const float *modulation,
    float *output,
    size_t count)
{
    for (size_t i = 0; i < count; ++i) {

        const float frequency =
            OSCILLATOR_FREQUENCY *
            exp2f(modulation[i] * VIBRATO_DEPTH / 12.0f);

        output[i] = 2.0f * state->phase - 1.0f;

        state->phase += frequency / SAMPLE_RATE;

        if (state->phase >= 1.0f) {
            state->phase -= 1.0f;
        }
    }
}


/* ---------------------------------------------------------
   One-shot envelope

   Each envelope is triggered by synth_note_on() and decays
   linearly to zero without waiting for MIDI Note Off.
   --------------------------------------------------------- */

static void envelope_process_block(
    EnvelopeState *state,
    float *output,
    size_t count)
{
    for (size_t i = 0; i < count; ++i) {

        float value = 0.0f;

        if (state->active) {

            if (state->elapsed_samples < state->decay_samples) {

                value = 1.0f -
                    (float)state->elapsed_samples /
                    (float)state->decay_samples;

                ++state->elapsed_samples;

            } else {
                state->active = 0;
            }
        }

        output[i] = value;
    }
}


/* ---------------------------------------------------------
   Mixer
   --------------------------------------------------------- */

static void mixer_process_block(
    const float *input,
    const float *feedback,
    float *output,
    size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        output[i] =
            input[i] * MIXER_LEVEL_1 +
            feedback[i] * MIXER_LEVEL_2;
    }
}


/* ---------------------------------------------------------
   Simplified low-pass filter

   This is a one-pole low-pass filter for testing the
   compiler and scheduling model.

   Replace this function with Grain's actual ladder filter.
   --------------------------------------------------------- */

static void filter_process_block(
    FilterState *state,
    const float *input,
    const float *envelope,
    float *output,
    size_t count)
{
    for (size_t i = 0; i < count; ++i) {

        /* Envelope modulation in semitones. */
        float cutoff =
            FILTER_FREQUENCY *
            exp2f(
                envelope[i] *
                FILTER_MODULATION_DEPTH / 12.0f
            );

        if (cutoff > SAMPLE_RATE * 0.49f) {
            cutoff = SAMPLE_RATE * 0.49f;
        }

        const float alpha =
            1.0f - expf(
                -2.0f * (float)M_PI *
                cutoff / SAMPLE_RATE
            );

        state->previous_output +=
            alpha * (input[i] - state->previous_output);

        output[i] = state->previous_output;
    }
}


/* ---------------------------------------------------------
   Delay read

   Reads old samples without advancing the write position.
   --------------------------------------------------------- */

static void delay_read_block(
    const SynthState *state,
    float *output,
    size_t count)
{
    for (size_t i = 0; i < count; ++i) {

        const size_t position =
            (state->delay_position + i) % DELAY_SAMPLES;

        output[i] = state->delay_buffer[position];
    }
}


/* ---------------------------------------------------------
   Delay write

   Writes the newly calculated feedback samples and
   advances the ring buffer position.
   --------------------------------------------------------- */

static void delay_write_block(
    SynthState *state,
    const float *input,
    size_t count)
{
    for (size_t i = 0; i < count; ++i) {

        state->delay_buffer[state->delay_position] = input[i];

        ++state->delay_position;

        if (state->delay_position == DELAY_SAMPLES) {
            state->delay_position = 0;
        }
    }
}


/* ---------------------------------------------------------
   Amplifier
   --------------------------------------------------------- */

static void gain_process_block(
    const float *input,
    const float *envelope,
    float *output,
    size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        output[i] = input[i] * AMP_GAIN * envelope[i];
    }
}


//------------------------------------------------------------------------------
//  Synth renderer
//
//  Three execution stages:
//   1. Generate independent full-block signals.
//   2. Process feedback region in smaller segments.
//   3. Process the completed output block.
//------------------------------------------------------------------------------

static void synth_render(
    SynthState *state,
    float *output,
    size_t sample_count)
{
    float lfo_buffer[HOST_BLOCK_SIZE];
    float oscillator_buffer[HOST_BLOCK_SIZE];
    float amp_envelope_buffer[HOST_BLOCK_SIZE];
    float filter_envelope_buffer[HOST_BLOCK_SIZE];

    float feedback_buffer[HOST_BLOCK_SIZE];
    float mixer_buffer[HOST_BLOCK_SIZE];
    float filter_buffer[HOST_BLOCK_SIZE];

    size_t host_offset = 0;

    while (host_offset < sample_count) {

        size_t block_count = sample_count - host_offset;

        if (block_count > HOST_BLOCK_SIZE) {
            block_count = HOST_BLOCK_SIZE;
        }

        //----------------------------------------------------------------------
        //  Stage 1: independent full-block processing
        //----------------------------------------------------------------------

        lfo_process_block(
            &state->lfo,
            lfo_buffer,
            block_count
        );

        oscillator_process_block(
            &state->oscillator,
            lfo_buffer,
            oscillator_buffer,
            block_count
        );

        envelope_process_block(
            &state->amp_envelope,
            amp_envelope_buffer,
            block_count
        );

        envelope_process_block(
            &state->filter_envelope,
            filter_envelope_buffer,
            block_count
        );

        //----------------------------------------------------------------------
        //  Stage 2: feedback region
        //
        //  Segment size is limited by the delay length.
        //----------------------------------------------------------------------

        size_t region_offset = 0;

        while (region_offset < block_count) {

            size_t segment_count =
                block_count - region_offset;

            if (segment_count > DELAY_SAMPLES) {
                segment_count = DELAY_SAMPLES;
            }

            /* Read feedback before calculating new samples. */
            delay_read_block(
                state,
                feedback_buffer,
                segment_count
            );

            /* Mixer. */
            mixer_process_block(
                oscillator_buffer + region_offset,
                feedback_buffer,
                mixer_buffer,
                segment_count
            );

            /* Filter. */
            filter_process_block(
                &state->filter,
                mixer_buffer,
                filter_envelope_buffer + region_offset,
                filter_buffer + region_offset,
                segment_count
            );

            /* Store new feedback samples. */
            delay_write_block(
                state,
                filter_buffer + region_offset,
                segment_count
            );

            region_offset += segment_count;
        }

        /* ---------------------------------------------
           Stage 3: independent full-block output
           --------------------------------------------- */

        gain_process_block(
            filter_buffer,
            amp_envelope_buffer,
            output + host_offset,
            block_count
        );

        host_offset += block_count;
    }
}


static void write_wav(
    const char *filename,
    const float *samples,
    size_t sample_count)
{
    FILE *file = fopen(filename, "wb");

    if (!file) {
        perror("Could not create WAV file");
        return;
    }

    const uint16_t format = 3; /* IEEE float */
    const uint16_t channels = 1;
    const uint32_t sample_rate = (uint32_t)SAMPLE_RATE;
    const uint16_t bits_per_sample = 32;
    const uint16_t block_align = channels * (bits_per_sample / 8);
    const uint32_t byte_rate = sample_rate * block_align;
    const uint32_t data_size =
        (uint32_t)(sample_count * sizeof(float));

    fwrite("RIFF", 1, 4, file);

    uint32_t riff_size = 36 + data_size;
    fwrite(&riff_size, 4, 1, file);

    fwrite("WAVE", 1, 4, file);
    fwrite("fmt ", 1, 4, file);

    uint32_t fmt_size = 16;
    fwrite(&fmt_size, 4, 1, file);
    fwrite(&format, 2, 1, file);
    fwrite(&channels, 2, 1, file);
    fwrite(&sample_rate, 4, 1, file);
    fwrite(&byte_rate, 4, 1, file);
    fwrite(&block_align, 2, 1, file);
    fwrite(&bits_per_sample, 2, 1, file);

    fwrite("data", 1, 4, file);
    fwrite(&data_size, 4, 1, file);

    fwrite(samples, sizeof(float), sample_count, file);

    fclose(file);
}

/* ---------------------------------------------------------
   Test program
   --------------------------------------------------------- */

int main(void)
{
    static float output[BUFFER_SIZE];

    SynthState synth;

    synth_init(&synth);
    synth_note_on(&synth);

    synth_render(
        &synth,
        output,
        (size_t)BUFFER_SIZE
    );

    write_wav(
        "synth_output.wav",
        output,
        (size_t)BUFFER_SIZE
    );

    double sum_squares = 0.0;
    float peak = 0.0f;

    for (size_t i = 0; i < (size_t)BUFFER_SIZE; ++i) {

        const float sample = output[i];

        if (fabsf(sample) > peak) {
            peak = fabsf(sample);
        }

        sum_squares += (double)sample * sample;
    }

    const double rms =
        sqrt(sum_squares / (double)BUFFER_SIZE);

    printf("Synth render completed\n");
    printf("Sample rate: %.0f Hz\n", SAMPLE_RATE);
    printf("Buffer size: %d\n", BUFFER_SIZE);
    printf("Host block size: %d\n", HOST_BLOCK_SIZE);
    printf("Feedback delay: %d samples\n", DELAY_SAMPLES);
    printf("Peak: %.6f\n", peak);
    printf("RMS: %.6f\n", rms);

    return 0;
}
