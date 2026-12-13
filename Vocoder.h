#pragma once
// VOCODER: the KeyLab plays a warm, slightly broken analog synth; your voice (or the sample) shapes it.
//
// Click and noise safety, all in here:
//  - every note has a minimum attack (3 ms) and release (30 ms), and the envelope output is smoothed again
//  - when all voices are busy, the stolen voice fades out in 6 ms before the new note starts in it
//  - the synth level is divided by sqrt(number of sounding notes): 12 keys are not 12x louder
//  - the vocoder output is automatically matched to the level of your voice
#include "Dsp.h"

namespace gz
{

class VocoderSynth
{
public:
    static constexpr int numBands = 24, maxVoices = 12;
    enum Wave { WarmSaw = 0, Hollow, Choir, Glass, Organ, Air, NumWaves };

    struct Params
    {
        int wave = WarmSaw;
        float detune = 0.35f;     // 0..1
        float wobble = 0.3f;      // 0..1 tape drift on the synth
        float shift = 0.0f;       // -1..1 band shift (formant of the vocoder)
        float response = 0.35f;   // 0 talky .. 1 smooth
        float sibilance = 0.35f;
        float attack = 0.01f, release = 0.4f;   // seconds
        int octave = 0;
        float sub = 0.0f;
        float width = 0.7f;
        float bend = 0.0f;        // semitones from the pitch wheel
    };

    float bandLevel (int b) const { return (b >= 0 && b < numBands) ? envs[b] : 0.0f; }
    int soundingVoices() const { int c = 0; for (auto& v : voices) if (v.stage != 0) ++c; return c; }

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        const float hi = std::min (8500.0f, sr * 0.42f);
        for (int b = 0; b < numBands; ++b)
        {
            const float f = 90.0f * std::pow (hi / 90.0f, (float) b / (float) (numBands - 1));
            bandF[b] = f;
            modF[b].bandPass (f, 6.0f, sr);
            modF2[b] = modF[b];
            carL[b] = modF[b]; carR[b] = modF[b];
            envs[b] = 0.0f;
            const float side = (b & 1) ? 1.0f : -1.0f;
            bandPan[b] = side;
        }
        preEmph.highShelf (2500.0f, 6.0f, sr);
        modHp.highPass (90.0f, 0.7f, sr);
        sibHp.highPass (4500.0f, 0.7f, sr);
        carLpL.setLP (7000.0f, sr); carLpR.setLP (7000.0f, sr);
        for (auto& v : voices) v = Voice();
        for (int i = 0; i < maxVoices; ++i) voices[i].drift.prepare (sr, 0.25f + 0.07f * (float) i, rng);
        globalDrift.prepare (sr, 0.45f, rng);
        normSm.setTime (0.03f, sr); normSm.reset (1.0f);
        bendSm.setTime (0.02f, sr);
        keySm.setTime (0.012f, sr);
        levelGain = 10.0f; modMs = outMs = 0.0f;
        msC = onePoleCoef (0.25f, sr);
        lvC = onePoleCoef (0.3f, sr);
        killStep = 1.0f / (0.006f * sr);
        stealCounter = 0;
    }

    void setParams (const Params& p) { params = p; }

    void noteOn (int note, float vel)
    {
        Voice* v = nullptr;
        for (auto& x : voices) if (x.stage != 0 && x.note == note && x.stage != 4) { v = &x; break; }   // retrigger same key
        if (v != nullptr) { v->vel = vel; v->stage = 1; v->age = ++stealCounter; return; }
        for (auto& x : voices) if (x.stage == 0) { v = &x; break; }
        if (v == nullptr)
        {
            // steal: prefer a releasing voice, then the oldest. It fades out first (no click), then plays the new note.
            Voice* best = nullptr;
            for (auto& x : voices) if (x.stage == 3 && (best == nullptr || x.value < best->value)) best = &x;
            if (best == nullptr) for (auto& x : voices) if (best == nullptr || x.age < best->age) best = &x;
            best->pendingNote = note; best->pendingVel = vel; best->stage = 4; best->age = ++stealCounter;
            return;
        }
        start (*v, note, vel);
    }

    void noteOff (int note)
    {
        for (auto& v : voices)
        {
            if (v.stage == 4 && v.pendingNote == note) { v.pendingNote = -1; continue; }   // released before it even started
            if (v.note == note && (v.stage == 1 || v.stage == 2)) v.stage = 3;
        }
    }
    void allOff() { for (auto& v : voices) { if (v.stage == 1 || v.stage == 2) v.stage = 3; if (v.stage == 4) v.pendingNote = -1; } }

    // mod = mono voice in. Writes the vocoder into outL/outR and how "on" the keys are (0..1) into keyEnv.
    void process (const float* mod, float* outL, float* outR, float* keyEnv, int n)
    {
        const float envAtk = onePoleCoef (0.0015f, sr);
        const float envRel = onePoleCoef (0.008f + params.response * 0.14f, sr);
        const float shiftBands = params.shift * 5.0f;
        const float detC = 0.004f + params.detune * 0.022f;     // detune ratio for the unison voices
        const float wobbleCents = params.wobble * 22.0f;
        const float octMul = std::exp2 ((float) params.octave);
        const float atkStep = 1.0f / (std::max (0.003f, params.attack) * sr);
        const float relC = onePoleCoef (std::max (0.03f, params.release) * 0.22f, sr);   // ~ -40 dB after 'release'
        const float smC = onePoleCoef (0.0025f, sr);
        const float wR = std::sqrt (0.5f * (1.0f + params.width)), wL = std::sqrt (0.5f * (1.0f - params.width));

        for (int i = 0; i < n; ++i)
        {
            const float bend = bendSm.next (params.bend);
            const float gd = globalDrift.next (rng);

            // ---- carrier: every sounding note
            float cl = 0.0f, cr = 0.0f, envSum = 0.0f, envMax = 0.0f;
            for (int vi = 0; vi < maxVoices; ++vi)
            {
                Voice& v = voices[vi];
                if (v.stage == 0) continue;
                switch (v.stage)
                {
                    case 1: v.value += atkStep; if (v.value >= 1.0f) { v.value = 1.0f; v.stage = 2; } break;
                    case 2: break;
                    case 3: v.value -= v.value * relC; if (v.value < 1.0e-4f) v.value = 0.0f; break;
                    case 4: v.value -= killStep; if (v.value < 0.0f) v.value = 0.0f; break;
                    default: break;
                }
                v.out += smC * (v.value - v.out);
                if ((v.stage == 3 || v.stage == 4) && v.value <= 0.0f && v.out < 1.0e-4f)
                {
                    v.out = 0.0f;
                    if (v.stage == 4 && v.pendingNote >= 0) { const int nn = v.pendingNote; const float vv = v.pendingVel; start (v, nn, vv); }
                    else { v.stage = 0; continue; }
                }
                const float e = v.out;
                const float cents = wobbleCents * (0.6f * v.drift.next (rng) + 0.4f * gd);
                const float hz = 440.0f * octMul * std::exp2 ((float) (v.note - 69) / 12.0f + bend / 12.0f + cents / 1200.0f);
                float sl, sr2;
                osc (v, hz, detC, sl, sr2);
                const float a = e * (0.4f + 0.6f * v.vel);
                const float p = v.pan * params.width;
                cl += sl * a * std::sqrt (0.5f * (1.0f - p));
                cr += sr2 * a * std::sqrt (0.5f * (1.0f + p));
                envSum += a;
                envMax = std::max (envMax, e);
            }
            const float norm = normSm.next (1.0f / std::sqrt (std::max (1.0f, envSum)));
            // a whisper of noise for S/T/F inside the bands, only while notes sound
            const float nz = rng.bi() * 0.12f * std::min (1.0f, envSum);
            cl = carLpL.lp (cl * norm) + nz;
            cr = carLpR.lp (cr * norm) + nz;
            const float key = keySm.next (envMax);
            keyEnv[i] = key;

            // ---- analysis of the voice
            const float m = mod[i];
            const float me = preEmph.process (modHp.process (m));
            for (int b = 0; b < numBands; ++b)
            {
                const float a = std::abs (modF2[b].process (modF[b].process (me)));   // 4th order: cleaner bands
                envs[b] += (a > envs[b] ? envAtk : envRel) * (a - envs[b]);
            }

            // ---- synthesis
            float yl = 0.0f, yr = 0.0f;
            if (key > 1.0e-5f)
            {
                for (int b = 0; b < numBands; ++b)
                {
                    float src = (float) b - shiftBands;
                    src = clampf (src, 0.0f, (float) (numBands - 1));
                    const int s0 = (int) src; const int s1 = std::min (numBands - 1, s0 + 1); const float f = src - (float) s0;
                    const float g = envs[s0] + f * (envs[s1] - envs[s0]);
                    const float bl = carL[b].process (cl) * g, br = carR[b].process (cr) * g;
                    // alternate bands lean left/right: a wide vocoder that still sums to mono cleanly
                    const float side = bandPan[b] * params.width * 0.5f;
                    yl += bl * (1.0f - side);
                    yr += br * (1.0f + side);
                }
                const float sib = sibHp.process (m) * params.sibilance * key * 0.8f;
                yl += sib; yr += sib;
            }
            else
            {
                for (int b = 0; b < numBands; ++b) { carL[b].process (0.0f); carR[b].process (0.0f); }
                sibHp.process (m);
            }

            // ---- level match: the vocoder sits at the level of the voice that drives it
            modMs += msC * (m * m - modMs);
            outMs += msC * (0.5f * (yl * yl + yr * yr) - outMs);
            if (modMs > 1.0e-6f && outMs > 1.0e-10f && key > 0.5f)
            {
                const float target = clampf (std::sqrt (modMs / outMs) * 0.95f, 0.5f, 60.0f);
                levelGain += lvC * (target - levelGain);
            }
            outL[i] = yl * levelGain;
            outR[i] = yr * levelGain;
            (void) wL; (void) wR;
        }
    }

private:
    struct Voice
    {
        int note = 60, stage = 0, pendingNote = -1;   // stage: 0 idle, 1 attack, 2 sustain, 3 release, 4 steal fade
        float vel = 1.0f, pendingVel = 1.0f, value = 0.0f, out = 0.0f, pan = 0.0f;
        float ph[5] {}, sub = 0.0f, pwm = 0.0f;
        uint64_t age = 0;
        Drift drift;
    };

    void start (Voice& v, int note, float vel)
    {
        v.note = note; v.vel = clampf (vel, 0.0f, 1.0f);
        v.pendingNote = -1;
        v.stage = 1; v.value = 0.0f; v.out = 0.0f;
        for (auto& p : v.ph) p = rng.uni();
        v.sub = rng.uni();
        v.pan = ((note * 7) % 12) / 5.5f - 1.0f;   // spread notes across the stereo field, stable per key
        v.age = ++stealCounter;
    }

    static float blepSaw (float t, float dt)
    {
        float v = 2.0f * t - 1.0f;
        if (t < dt) { const float x = t / dt; v -= x + x - x * x - 1.0f; }
        else if (t > 1.0f - dt) { const float x = (t - 1.0f) / dt; v -= x * x + x + x + 1.0f; }
        return v;
    }
    static inline void adv (float& p, float d) { p += d; if (p >= 1.0f) p -= 1.0f; }

    // stereo oscillator: left and right use the detuned unison voices in different amounts
    void osc (Voice& v, float hz, float det, float& outL, float& outR)
    {
        const float dt = std::min (0.45f, hz / sr);
        const float d1 = std::min (0.45f, dt * (1.0f + det)), d2 = std::min (0.45f, dt * (1.0f - det));
        float a = 0.0f, b = 0.0f, c = 0.0f;
        switch (params.wave)
        {
            case Hollow:
            {
                adv (v.pwm, 0.18f / sr);
                const float w = 0.5f - 0.32f * (0.5f + 0.5f * std::sin (kTwoPi * v.pwm));
                float t2 = v.ph[0] + w; if (t2 >= 1.0f) t2 -= 1.0f;
                a = (blepSaw (v.ph[0], dt) - blepSaw (t2, dt)) * 0.55f;
                float t3 = v.ph[1] + w; if (t3 >= 1.0f) t3 -= 1.0f;
                b = (blepSaw (v.ph[1], d1) - blepSaw (t3, d1)) * 0.55f;
                adv (v.ph[0], dt); adv (v.ph[1], d1);
                c = a; break;
            }
            case Choir:
            {
                const float d3 = std::min (0.45f, dt * (1.0f + det * 2.1f)), d4 = std::min (0.45f, dt * (1.0f - det * 1.7f));
                a = (blepSaw (v.ph[0], dt) + blepSaw (v.ph[1], d1) + blepSaw (v.ph[3], d3)) * 0.33f;
                b = (blepSaw (v.ph[0], dt) + blepSaw (v.ph[2], d2) + blepSaw (v.ph[4], d4)) * 0.33f;
                adv (v.ph[0], dt); adv (v.ph[1], d1); adv (v.ph[2], d2); adv (v.ph[3], d3); adv (v.ph[4], d4);
                const float breath = rng.bi() * 0.18f;
                a += breath; b += breath;
                c = 0.5f * (a + b); break;
            }
            case Glass:
            {
                const float s1 = std::sin (kTwoPi * v.ph[0]), s2 = std::sin (kTwoPi * v.ph[1]), s3 = std::sin (kTwoPi * v.ph[2]);
                a = s1 * 0.7f + s2 * 0.3f + blepSaw (v.ph[3], dt) * 0.2f;
                b = s1 * 0.7f + s3 * 0.3f + blepSaw (v.ph[3], dt) * 0.2f;
                adv (v.ph[0], dt); adv (v.ph[1], std::min (0.45f, d1 * 2.0f)); adv (v.ph[2], std::min (0.45f, d2 * 3.0f)); adv (v.ph[3], dt);
                c = s1; break;
            }
            case Organ:
            {
                float s = 0.0f;
                const float amps[4] = { 0.6f, 0.4f, 0.28f, 0.2f };
                for (int k = 0; k < 4; ++k)
                {
                    const float dk = std::min (0.45f, dt * (float) (k + 1));
                    s += std::sin (kTwoPi * v.ph[k]) * amps[k];
                    adv (v.ph[k], dk);
                }
                s = softClip (s * 1.6f) * 0.8f;
                const float s2 = blepSaw (v.ph[4], d1) * 0.25f; adv (v.ph[4], d1);
                a = s + s2; b = s - s2 * 0.5f; c = s; break;
            }
            case Air:
            {
                const float nz = rng.bi();
                a = nz * 0.7f + blepSaw (v.ph[0], dt) * 0.3f;
                b = rng.bi() * 0.7f + blepSaw (v.ph[0], dt) * 0.3f;
                adv (v.ph[0], dt);
                c = a; break;
            }
            case WarmSaw:
            default:
            {
                const float s0 = blepSaw (v.ph[0], dt), s1 = blepSaw (v.ph[1], d1), s2 = blepSaw (v.ph[2], d2);
                a = (s0 + s1) * 0.5f;
                b = (s0 + s2) * 0.5f;
                adv (v.ph[0], dt); adv (v.ph[1], d1); adv (v.ph[2], d2);
                c = s0; break;
            }
        }
        // sub oscillator, one octave down, rounded square
        float sub = 0.0f;
        if (params.sub > 0.001f)
        {
            adv (v.sub, dt * 0.5f);
            sub = softClip (std::sin (kTwoPi * v.sub) * 2.5f) * params.sub * 0.6f;
        }
        (void) c;
        outL = a + sub; outR = b + sub;
    }

    Params params;
    float sr = 48000.0f;
    Biquad modF[numBands], modF2[numBands], carL[numBands], carR[numBands];
    float bandF[numBands] {}, bandPan[numBands] {}, envs[numBands] {};
    Biquad preEmph, modHp, sibHp;
    OnePole carLpL, carLpR;
    Voice voices[maxVoices];
    Drift globalDrift;
    Smooth normSm, bendSm, keySm;
    float levelGain = 3.0f, modMs = 0.0f, outMs = 0.0f, msC = 0.001f, lvC = 0.001f, killStep = 0.01f;
    uint64_t stealCounter = 0;
    Rng rng { 4242u };
};

} // namespace gz
