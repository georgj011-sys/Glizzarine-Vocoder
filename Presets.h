#pragma once
// Factory presets. Every preset starts from the default of every sound parameter and changes only
// what is listed. Values are in real units (semitones, seconds, 0..1); choices are the list index.
// Your setup (input, sample, output level, level match, latch) is never touched by a preset.
// Loudness: the output stage matches every preset to the level of your dry voice, so switching
// presets never jumps in volume.
#include <vector>
#include <utility>

struct FactoryPreset
{
    const char* name;
    const char* category;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<FactoryPreset>& factoryPresets()
{
    // chaos_div: 0 1/4, 1 1/8, 2 1/8T, 3 1/16, 4 1/16T, 5 1/32
    // dly_div:   0 1/16, 1 1/8T, 2 1/8, 3 1/8D, 4 1/4T, 5 1/4, 6 1/4D, 7 1/2
    // voc_wave:  0 Warm Saw, 1 Hollow, 2 Choir, 3 Glass, 4 Organ, 5 Air
    // dly_pitch: 0 Off, 1 Octave Down, 2 Octave Up
    static const std::vector<FactoryPreset> p =
    {
        { "Init", "Basic", {} },

        // ---------- voices
        { "Prophecy Narrator", "Voice", {
            { "demon_mix", 1.0f }, { "pitch", -12.0f }, { "formant", -9.0f }, { "growl", 0.25f }, { "metal", 0.12f }, { "metal_hz", 55.0f },
            { "tape_wow", 0.15f }, { "tape_drive", 0.25f }, { "tone_dark", 0.25f },
            { "dly_mix", 0.12f }, { "dly_div", 6.0f }, { "dly_fb", 0.35f },
            { "rev_mix", 0.28f }, { "rev_size", 0.85f }, { "rev_damp", 0.7f }, { "rev_decay", 1.3f }, { "width", 1.1f } } },

        { "1420 MHz Transmission", "Voice", {
            { "demon_mix", 1.0f }, { "pitch", -7.0f }, { "formant", -4.0f }, { "radio", 0.6f }, { "metal", 0.2f }, { "metal_hz", 140.0f },
            { "tape_hiss", 0.3f }, { "tape_wow", 0.25f }, { "lofi_rate", 0.25f },
            { "dly_mix", 0.25f }, { "dly_div", 3.0f }, { "dly_fb", 0.55f }, { "dly_wobble", 0.5f },
            { "rev_mix", 0.3f }, { "rev_size", 0.8f } } },

        { "Abyss Demon", "Voice", {
            { "demon_mix", 1.0f }, { "pitch", -19.0f }, { "formant", -14.0f }, { "growl", 0.6f }, { "metal", 0.3f }, { "metal_hz", 41.0f },
            { "tape_drive", 0.35f }, { "tone_dark", 0.35f },
            { "dly_mix", 0.12f }, { "dly_pitch", 1.0f }, { "dly_fb", 0.5f },
            { "rev_mix", 0.35f }, { "rev_size", 1.0f }, { "rev_decay", 1.6f }, { "rev_damp", 0.75f } } },

        { "Metal Throat", "Voice", {
            { "demon_mix", 1.0f }, { "pitch", -5.0f }, { "formant", 3.0f }, { "metal", 0.75f }, { "metal_hz", 220.0f }, { "radio", 0.2f },
            { "dly_mix", 0.2f }, { "dly_div", 2.0f }, { "rev_mix", 0.2f } } },

        { "Chipmunk Choir From Hell", "Voice", {
            { "demon_mix", 1.0f }, { "pitch", 12.0f }, { "formant", -6.0f }, { "growl", 0.35f },
            { "chaos_amount", 0.25f }, { "cloud_mix", 0.25f }, { "cloud_pitch", 0.5f }, { "rev_mix", 0.25f } } },

        { "Numbers Station", "Voice", {
            { "demon_mix", 1.0f }, { "pitch", -3.0f }, { "formant", -2.0f }, { "radio", 0.8f },
            { "chaos_amount", 0.35f }, { "chaos_div", 1.0f }, { "w_gate", 1.0f }, { "w_repeat", 0.8f },
            { "w_reverse", 0.1f }, { "w_pitch", 0.1f }, { "w_tape", 0.1f }, { "w_shuffle", 0.1f },
            { "tape_hiss", 0.4f }, { "dly_mix", 0.2f }, { "dly_div", 6.0f }, { "rev_mix", 0.15f } } },

        // ---------- chop / chaos
        { "Father & Son Cut-Up", "Chaos", {
            { "chaos_amount", 0.65f }, { "chaos_div", 3.0f }, { "chaos_build", 0.5f }, { "chaos_length", 0.4f }, { "chaos_spread", 0.6f },
            { "w_repeat", 0.8f }, { "w_reverse", 0.9f }, { "w_pitch", 0.9f }, { "w_tape", 0.4f }, { "w_shuffle", 1.0f }, { "w_gate", 0.3f },
            { "demon_mix", 0.5f }, { "pitch", -2.0f }, { "formant", 1.0f },
            { "tape_wow", 0.3f }, { "tape_drive", 0.2f }, { "lofi_rate", 0.15f },
            { "rev_mix", 0.18f }, { "dly_mix", 0.12f } } },

        { "Backwards Sermon", "Chaos", {
            { "chaos_amount", 0.5f }, { "w_reverse", 1.0f }, { "w_repeat", 0.3f }, { "w_pitch", 0.2f }, { "w_tape", 0.2f }, { "w_shuffle", 0.3f }, { "w_gate", 0.0f },
            { "chaos_length", 0.6f },
            { "cloud_mix", 0.25f }, { "cloud_reverse", 0.9f }, { "tape_wow", 0.35f }, { "rev_mix", 0.35f }, { "rev_size", 0.9f } } },

        { "Snap Back On The One", "Chaos", {
            { "chaos_amount", 0.9f }, { "chaos_build", 0.9f }, { "chaos_snap", 1.0f }, { "chaos_div", 4.0f }, { "chaos_spread", 0.8f },
            { "w_repeat", 0.7f }, { "w_reverse", 0.7f }, { "w_pitch", 0.7f }, { "w_tape", 0.7f }, { "w_shuffle", 0.7f }, { "w_gate", 0.4f },
            { "rev_mix", 0.15f } } },

        { "Stutter Machine", "Chaos", {
            { "chaos_amount", 0.7f }, { "chaos_div", 3.0f }, { "chaos_length", 0.6f },
            { "w_repeat", 1.0f }, { "w_gate", 0.7f }, { "w_reverse", 0.0f }, { "w_pitch", 0.0f }, { "w_tape", 0.0f }, { "w_shuffle", 0.0f },
            { "dly_mix", 0.1f } } },

        { "Total Meltdown", "Chaos", {
            { "chaos_amount", 0.85f }, { "chaos_build", 0.3f }, { "chaos_spread", 0.9f },
            { "w_repeat", 1.0f }, { "w_reverse", 1.0f }, { "w_pitch", 1.0f }, { "w_tape", 1.0f }, { "w_shuffle", 1.0f }, { "w_gate", 1.0f },
            { "cloud_mix", 0.4f }, { "demon_mix", 1.0f }, { "pitch", -7.0f }, { "formant", -5.0f }, { "metal", 0.2f }, { "radio", 0.2f },
            { "tape_wow", 0.6f }, { "lofi_crush", 0.3f }, { "dly_mix", 0.3f }, { "rev_mix", 0.35f } } },

        // ---------- vocoder
        { "Warm Analog Vocoder", "Vocoder", {
            { "voc_mix", 1.0f }, { "voc_wave", 0.0f }, { "voc_detune", 0.4f }, { "voc_wobble", 0.35f }, { "voc_release", 0.6f },
            { "tape_wow", 0.2f }, { "tape_drive", 0.2f }, { "tone_dark", 0.15f },
            { "rev_mix", 0.25f }, { "dly_mix", 0.15f }, { "width", 1.2f } } },

        { "Hollow Choir Vocoder", "Vocoder", {
            { "voc_mix", 1.0f }, { "voc_wave", 2.0f }, { "voc_shift", -0.2f }, { "voc_sub", 0.2f }, { "voc_release", 0.9f },
            { "cloud_mix", 0.2f }, { "rev_mix", 0.35f }, { "rev_size", 0.9f } } },

        { "Broken Organ Hymn", "Vocoder", {
            { "voc_mix", 0.9f }, { "voc_wave", 4.0f }, { "voc_wobble", 0.5f },
            { "tape_wow", 0.45f }, { "tape_flutter", 0.3f }, { "lofi_crush", 0.25f }, { "tape_hiss", 0.25f }, { "rev_mix", 0.3f } } },

        { "Glass Ghost", "Vocoder", {
            { "voc_mix", 0.8f }, { "voc_wave", 3.0f }, { "voc_octave", 1.0f },
            { "cloud_mix", 0.35f }, { "cloud_pitch", 0.6f }, { "cloud_density", 0.7f },
            { "rev_mix", 0.45f }, { "rev_size", 1.0f }, { "rev_decay", 1.8f } } },

        { "Whisper Air", "Vocoder", {
            { "voc_mix", 1.0f }, { "voc_wave", 5.0f }, { "voc_response", 0.5f }, { "voc_sib", 0.6f },
            { "tape_hiss", 0.2f }, { "rev_mix", 0.3f } } },

        { "Pulse Robot Hymn", "Vocoder", {
            { "voc_mix", 1.0f }, { "voc_wave", 1.0f }, { "voc_response", 0.1f }, { "voc_sub", 0.4f }, { "voc_octave", -1.0f },
            { "chaos_amount", 0.3f }, { "w_gate", 1.0f }, { "w_repeat", 0.6f }, { "w_reverse", 0.2f }, { "w_pitch", 0.0f }, { "w_tape", 0.2f }, { "w_shuffle", 0.0f },
            { "dly_mix", 0.2f }, { "dly_div", 3.0f }, { "rev_mix", 0.2f } } },

        // ---------- texture / space
        { "Frozen Cassette Cloud", "Texture", {
            { "cloud_mix", 0.6f }, { "cloud_size", 0.25f }, { "cloud_density", 0.7f }, { "cloud_pitch", 0.4f }, { "cloud_reverse", 0.4f },
            { "tape_wow", 0.5f }, { "tape_drive", 0.25f }, { "tone_dark", 0.3f }, { "rev_mix", 0.35f } } },

        { "Tape Graveyard", "Texture", {
            { "tape_wow", 0.8f }, { "tape_flutter", 0.5f }, { "tape_drive", 0.5f }, { "tape_hiss", 0.45f }, { "lofi_crush", 0.35f },
            { "lofi_rate", 0.3f }, { "tone_dark", 0.45f },
            { "chaos_amount", 0.2f }, { "w_tape", 1.0f }, { "w_repeat", 0.1f }, { "w_reverse", 0.1f }, { "w_pitch", 0.1f }, { "w_shuffle", 0.1f }, { "w_gate", 0.0f } } },

        { "Octave Spiral Echoes", "Space", {
            { "dly_mix", 0.4f }, { "dly_pitch", 2.0f }, { "dly_fb", 0.6f }, { "dly_div", 3.0f }, { "dly_tone", 0.3f },
            { "rev_mix", 0.3f }, { "cloud_mix", 0.15f } } },

        { "Black Hole Echo", "Space", {
            { "dly_mix", 0.4f }, { "dly_pitch", 1.0f }, { "dly_fb", 0.7f }, { "dly_tone", 0.6f }, { "dly_div", 5.0f },
            { "rev_mix", 0.45f }, { "rev_size", 1.0f }, { "rev_decay", 2.0f },
            { "demon_mix", 0.5f }, { "pitch", -12.0f }, { "formant", -12.0f } } },

        { "Sunday Afternoon Film", "Texture", {
            { "voc_mix", 0.6f }, { "voc_wave", 0.0f }, { "voc_wobble", 0.6f },
            { "tape_wow", 0.55f }, { "tape_flutter", 0.25f }, { "tape_drive", 0.3f }, { "tape_hiss", 0.3f }, { "tone_dark", 0.4f },
            { "cloud_mix", 0.15f }, { "rev_mix", 0.3f }, { "dly_mix", 0.18f }, { "dly_div", 3.0f } } },
    };
    return p;
}
