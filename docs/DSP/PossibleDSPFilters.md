# Possible next DSP filters for Grain

This note collects practical candidates for extending Grain's DSP filter
collection, taking the existing filter architecture into account.

## Already implemented

The current collection includes:

-   `BiquadFilter` --- low-pass, high-pass, band-pass, notch, peak,
    low-shelf and high-shelf.
-   `FirstOrderFilter` --- first-order low-pass and high-pass.
-   `ButterworthFilter` --- cascaded first- and second-order sections.
-   `LadderFilter` --- nonlinear resonant low-pass approximation.
-   `AllPassFilter` --- phase-shifting all-pass biquad.
-   `BandPassFilter` --- band-pass filter with a low/high frequency
    range.
-   `FormantFilter` --- parallel formant bands.
-   `CombFilter` --- feedback comb filter.
-   `FeedforwardCombFilter` --- feedforward comb filter.
-   `DelayFilter` --- pure sample delay.

All filters derive from the common `DSP::Filter` interface, which
supports sample processing, block processing and reset.

## Useful candidates for future implementation

### 1. StateVariableFilter (SVF)

A versatile multi-mode filter based on a state-variable topology.

Possible simultaneous outputs: - Low-pass - Band-pass - High-pass -
Notch - Peak

**Why implement it:** It provides several responses from one topology
and is useful for synthesizers, modulation and real-time parameter
changes. It complements `BiquadFilter` rather than replacing it.

### 2. DCBlocker

A simple high-pass filter designed specifically to remove DC offset and
very-low-frequency drift.

**Why implement it:** It is a small, practical utility for audio
input/output chains and can be used before dynamics, distortion or other
processing.

### 3. Phaser

A cascade of all-pass stages, usually with a modulated frequency and a
feedback path.

**Why implement it:** Grain already has `AllPassFilter`, so a phaser can
reuse an existing building block. The modulation source can remain
separate from the filter itself.

### 4. Flanger

A short, continuously modulated delay mixed with the dry signal, often
with feedback.

**Why implement it:** Grain now has delay-line and comb-filter building
blocks. A flanger would exercise modulated delay-time handling and
interpolation.

### 5. Chorus

One or more modulated delay lines mixed with the original signal,
generally with longer delay times and less pronounced feedback than a
flanger.

**Why implement it:** It builds naturally on delay-line infrastructure
and adds a useful stereo-oriented effect. A later stereo version could
use independent modulation phases.

### 6. Reverb building blocks

A practical first algorithmic reverb could combine parallel feedback
comb filters with serial all-pass diffusion stages (a Schroeder-style
design).

**Why implement it:** `CombFilter`, `AllPassFilter` and `DelayFilter`
provide much of the required foundation. A dedicated reverb class could
own and coordinate those components.

### 7. State-preserving utility filters

Other small, useful additions include: - A one-pole smoother for
parameter automation. - A slew-rate limiter for controlling how quickly
a signal can change. - A variable-frequency notch utility if a
higher-level API than `BiquadFilter` is desired.

These are narrower tools, but can be valuable in audio applications.

## Suggested implementation order

A reasonable progression is:

1.  **DCBlocker** --- small, well-defined and useful in many signal
    paths.
2.  **StateVariableFilter** --- adds a flexible general-purpose filter
    topology.
3.  **Phaser** --- reuses `AllPassFilter`.
4.  **Flanger** --- builds on delay and comb-filter infrastructure.
5.  **Chorus** --- extends modulated-delay processing.
6.  **Reverb** --- combines the existing delay, comb and all-pass
    components.

This order prioritizes reusable DSP building blocks before larger
effects.

## Design principles to preserve

-   Allocate memory during configuration, not during `process()`.
-   Keep sample processing `noexcept` and allocation-free.
-   Reuse the common `Filter` base class where the processing model
    fits.
-   Keep modulation/LFO generation separate from the filter or effect
    where practical.
-   Make parameter updates validate inputs and avoid leaving partially
    updated configurations.
-   Test scalar processing, block processing, in-place processing, reset
    behavior and invalid parameters.
