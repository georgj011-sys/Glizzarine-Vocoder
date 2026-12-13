#pragma once
// VOICE section: pitch and formant move separately.
//   Pitch down + formant down = the huge, slow "prophecy" narrator / demon.
//   Growl adds a second voice one octave under it, Metal adds a ringing comb + ring modulator,
//   Radio squeezes everything into a broken transmitter.
#include "Dsp.h"

namespace gz
{

// Time-domain pitch shifter: three overlapping read heads glide through a short delay line.
// Each head fades in and out with a Hann window, the three windows always add up to the same level,
// so there are no clicks when a head jumps back.
class GrainShifter
{
public:
    void prepare (float sampleRate, float windowSec)
    {
        sr = sampleRate;
        hist.prepare ((int) (sampleRate * (windowSec + 0.02f)) + 16);
        window = windowSec * sampleRate;
        w = 0; phase = 0.0f;
    }
    void reset() { hist.clear(); phase = 0.0f; }

    inline float process (float x, float ratio)
    {
        hist.write (w, x);
        phase += (1.0f - ratio) / window;
        phase -= std::floor (phase);
        float out = 0.0f;
        for (int k = 0; k < 3; ++k)
        {
            float p = phase + (float) k * (1.0f / 3.0f);
            if (p >= 1.0f) p -= 1.0f;
            const double d = 3.0 + (double) (p * window);
            out += hist.read ((double) w - d) * hann (p);
        }
        ++w;
        return out * (2.0f / 3.0f);
    }

private:
    History hist;
    int64_t w = 0;
    float sr = 48000.0f, window = 2000.0f, phase = 0.0f;
};

// Formant mover: splits the (already pitch-shifted) signal into 28 bands, measures each band and
// re-weights it with the level the band "should" have when the formants sit somewhere else.
// Written as a difference on top of the input, so with no formant change the signal passes untouched.
class FormantMover
{
public:
    static constexpr int B = 28;

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        const float lo = 80.0f, hi = std::min (10000.0f, sampleRate * 0.42f);
        logStep = std::log2 (hi / lo) / (float) (B - 1);   // octaves per band
        for (int b = 0; b < B; ++b)
        {
            const float f = lo * std::exp2 (logStep * (float) b);
            bl[b].bandPass (f, 4.2f, sr); br[b] = bl[b];
            env[b] = 0.0f; gain[b] = 1.0f;
        }
        atk = onePoleCoef (0.002f, sr);
        rel = onePoleCoef (0.025f, sr);
        gSm = onePoleCoef (0.004f, sr);
    }

    void reset() { for (int b = 0; b < B; ++b) { bl[b].reset(); br[b].reset(); env[b] = 0.0f; gain[b] = 1.0f; } }

    // shiftSemis = how far the formants must move compared with where they are now
    inline void process (float& L, float& R, float shiftSemis)
    {
        float yl[B], yr[B], mean = 0.0f;
        for (int b = 0; b < B; ++b)
        {
            yl[b] = bl[b].process (L);
            yr[b] = br[b].process (R);
            const float a = 0.5f * (std::abs (yl[b]) + std::abs (yr[b]));
            env[b] += (a > env[b] ? atk : rel) * (a - env[b]);
            mean += env[b];
        }
        mean *= 1.0f / (float) B;
        const float eps = 1.0e-6f + 0.06f * mean;
        // a band at frequency x should get the level the signal has at x / ratio
        const float off = -(shiftSemis / 12.0f) / logStep;
        float dl = 0.0f, dr = 0.0f;
        for (int b = 0; b < B; ++b)
        {
            const float src = (float) b + off;
            float es;
            if (src <= 0.0f) es = env[0] * clampf (1.0f + src * 0.5f, 0.0f, 1.0f);
            else if (src >= (float) (B - 1)) es = env[B - 1] * clampf (1.0f - (src - (float) (B - 1)) * 0.5f, 0.0f, 1.0f);
            else { const int i = (int) src; const float f = src - (float) i; es = env[i] + f * (env[i + 1] - env[i]); }
            const float g = std::min (6.0f, (es + eps) / (env[b] + eps));
            gain[b] += gSm * (g - gain[b]);
            dl += yl[b] * (gain[b] - 1.0f);
            dr += yr[b] * (gain[b] - 1.0f);
        }
        L += dl; R += dr;
    }

private:
    float sr = 48000.0f, logStep = 0.25f, atk = 0.1f, rel = 0.01f, gSm = 0.01f;
    Biquad bl[B], br[B];
    float env[B] {}, gain[B] {};
};

class DemonVoice
{
public:
    struct Params
    {
        float mix = 0.0f;       // 0 = your plain voice, 1 = fully transformed
        float pitch = 0.0f;     // semitones
        float formant = 0.0f;   // semitones, relative to your real voice
        float growl = 0.0f;     // 0..1 sub-octave voice
        float metal = 0.0f;     // 0..1 comb + ring mod
        float metalHz = 110.0f;
        float radio = 0.0f;     // 0..1 broken transmitter
    };

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        for (int c = 0; c < 2; ++c)
        {
            shift[c].prepare (sr, 0.075f);
            growlShift[c].prepare (sr, 0.09f);
            comb[c].prepare ((int) (sr / 18.0f) + 8);
            combLp[c].setLP (5000.0f, sr);
            growlLp[c].setLP (900.0f, sr);
            radioHp[c].highPass (420.0f, 0.8f, sr);
            radioLp[c].lowPass (2900.0f, 1.1f, sr);
            dc[c].prepare (sr);
        }
        formant.prepare (sr);
        for (auto* s : { &smMix, &smPitch, &smForm, &smGrowl, &smMetal, &smMetalHz, &smRadio }) s->setTime (0.03f, sr);
        smPitch.setTime (0.05f, sr); smForm.setTime (0.05f, sr); smMetalHz.setTime (0.08f, sr);
        smMetalHz.reset (110.0f);
        cw = 0; ringPh = 0.0f;
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c) { shift[c].reset(); growlShift[c].reset(); comb[c].clear(); }
        formant.reset();
    }

    void process (float* L, float* R, int n, const Params& p)
    {
        for (int i = 0; i < n; ++i)
        {
            const float mix = smMix.next (p.mix);
            const float pitch = smPitch.next (p.pitch);
            const float form = smForm.next (p.formant);
            const float growl = smGrowl.next (p.growl);
            const float metal = smMetal.next (p.metal);
            const float mHz = smMetalHz.next (p.metalHz);
            const float radio = smRadio.next (p.radio);
            const float ratio = semisToRatio (pitch);

            const float inL = L[i], inR = R[i];
            float x[2];
            x[0] = shift[0].process (inL, ratio);
            x[1] = shift[1].process (inR, ratio);
            // near 0 semitones the shifter would only add a comb filter: glide over to the untouched voice
            const float direct = clampf (1.0f - std::abs (pitch) / 0.6f, 0.0f, 1.0f);
            if (direct > 0.0f) { x[0] += direct * (inL - x[0]); x[1] += direct * (inR - x[1]); }

            // the shifter moved the formants by 'pitch'; move them on to 'form'
            formant.process (x[0], x[1], form - pitch);

            // growl: same voice one octave lower again, dark and slightly driven
            if (growl > 1.0e-4f)
            {
                const float gr = ratio * 0.5f;
                for (int c = 0; c < 2; ++c)
                {
                    const float g = growlShift[c].process (c == 0 ? inL : inR, gr);
                    x[c] += growl * 0.9f * softClip (growlLp[c].lp (g) * 2.2f) * 0.55f;
                }
            }
            else { growlShift[0].process (inL, 1.0f); growlShift[1].process (inR, 1.0f); }

            // metal: tuned comb (left and right slightly apart) and a ring modulator
            {
                const float fb = 0.55f + 0.4f * metal;
                const float norm = (1.0f - fb);
                ringPh += mHz * 0.5f / sr; if (ringPh >= 1.0f) ringPh -= 1.0f;
                const float ring = std::sin (kTwoPi * ringPh);
                for (int c = 0; c < 2; ++c)
                {
                    const double d = (double) sr / (double) (mHz * (c == 0 ? 1.0f : 1.006f));
                    const float delayed = comb[c].read ((double) cw - d);
                    const float y = x[c] + fb * combLp[c].lp (delayed);
                    comb[c].write (cw, sanitize (y));
                    const float metallic = y * norm * 1.4f;
                    const float ringed = x[c] * ring;
                    x[c] += metal * ((metallic - x[c]) * 0.8f + ringed * metal * 0.45f);
                }
                ++cw;
            }

            // radio: band-limited, driven, a little crackle
            if (radio > 1.0e-4f)
            {
                const float crackle = (rng.uni() < 0.0006f * radio) ? rng.bi() * 0.25f : 0.0f;
                for (int c = 0; c < 2; ++c)
                {
                    float r = radioLp[c].process (radioHp[c].process (x[c]));
                    r = softClip (r * (2.0f + 4.0f * radio)) * 0.42f + crackle;
                    x[c] += radio * (r - x[c]);
                }
            }

            L[i] = inL + mix * (dc[0].process (x[0]) - inL);
            R[i] = inR + mix * (dc[1].process (x[1]) - inR);
        }
    }

private:
    float sr = 48000.0f;
    GrainShifter shift[2], growlShift[2];
    FormantMover formant;
    History comb[2];
    OnePole combLp[2], growlLp[2];
    Biquad radioHp[2], radioLp[2];
    DcBlock dc[2];
    Smooth smMix, smPitch, smForm, smGrowl, smMetal, smMetalHz, smRadio;
    int64_t cw = 0;
    float ringPh = 0.0f;
    Rng rng { 777u };
};

} // namespace gz
