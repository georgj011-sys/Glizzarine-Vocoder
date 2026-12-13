#pragma once
// SPACE: a worn ping-pong echo (can fall an octave or rise an octave with every repeat)
// and a big, dark hall. The hall is the clean 8-line network from the Glizzarine Harmonizer.
#include "Dsp.h"
#include "Demon.h"

namespace gz
{

class EchoDelay
{
public:
    struct Params { float mix = 0.0f, timeSamples = 12000.0f, feedback = 0.4f, tone = 0.4f, wobble = 0.2f; int pitch = 0; /* -1 down, 0, +1 up */ };

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        line[0].prepare ((int) (sr * 4.2f)); line[1].prepare ((int) (sr * 4.2f));
        for (int c = 0; c < 2; ++c) { hp[c].highPass (160.0f, 0.7f, sr); shifter[c].prepare (sr, 0.06f); }
        timeSm.setTime (0.25f, sr); timeSm.reset (12000.0f);
        mixSm.setTime (0.05f, sr); mixSm.reset (0.0f);
        fbSm.setTime (0.05f, sr);
        wobble.prepare (sr, 0.6f, rng);
        w = 0; lastTone = -1.0f;
    }
    void reset() { line[0].clear(); line[1].clear(); }

    void process (float* L, float* R, int n, const Params& p)
    {
        if (std::abs (p.tone - lastTone) > 1.0e-4f)
        {
            lastTone = p.tone;
            lp[0].lowPass (12000.0f * std::pow (900.0f / 12000.0f, p.tone), 0.6f, sr);
            lp[1].copyCoefs (lp[0]);
        }
        const float ratio = p.pitch < 0 ? 0.5f : (p.pitch > 0 ? 2.0f : 1.0f);
        const double maxT = sr * 4.0;
        for (int i = 0; i < n; ++i)
        {
            const float mix = mixSm.next (p.mix);
            const float fb = fbSm.next (clampf (p.feedback, 0.0f, 0.95f));
            const double t = clampf ((float) timeSm.next (p.timeSamples), 32.0f, (float) maxT) + p.wobble * 0.004 * sr * wobble.next (rng);
            const float dL = line[0].read ((double) w - t), dR = line[1].read ((double) w - t);
            if (mix < 1.0e-5f && p.mix < 1.0e-5f)
            {
                line[0].write (w, 0.0f); line[1].write (w, 0.0f); ++w;
                continue;
            }
            float fL = shape (1, dR), fR = shape (0, dL);   // ping-pong: each side feeds the other
            if (p.pitch != 0) { fL = shifter[0].process (fL, ratio); fR = shifter[1].process (fR, ratio); }
            const float in = 0.5f * (L[i] + R[i]);
            line[0].write (w, sanitize (in + fL * fb));
            line[1].write (w, sanitize (fR * fb + in * 0.25f));
            L[i] = L[i] * (1.0f - 0.2f * mix) + dL * mix;
            R[i] = R[i] * (1.0f - 0.2f * mix) + dR * mix;
            ++w;
        }
    }

private:
    float shape (int c, float x) { return softClip (lp[c].process (hp[c].process (x)) * 1.15f) / 1.15f; }

    float sr = 48000.0f, lastTone = -1.0f;
    History line[2];
    Biquad hp[2], lp[2];
    GrainShifter shifter[2];
    Smooth timeSm, mixSm, fbSm;
    Drift wobble;
    int64_t w = 0;
    Rng rng { 5u };
};

class Hall
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const double scale = sr / 44100.0;
        static const int diffLen[4] = { 142, 107, 379, 277 };
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 4; ++k)
            {
                const int len = std::max (2, (int) ((diffLen[k] + (c ? 23 : 0)) * scale));
                ap[c][k].assign ((size_t) len, 0.0f); apW[c][k] = 0;
            }
        lineMax = (int) (0.17 * sr) + 8;
        for (int i = 0; i < N; ++i) { line[i].assign ((size_t) lineMax, 0.0f); lp[i] = 0.0f; modPh[i] = (float) i / (float) N; }
        w = 0; lastSize = -1.0f; lastDamp = -1.0f;
    }

    // 100 % wet, in place
    void process (float* L, float* R, int n, float size, float damping, float decayMul)
    {
        if (line[0].empty()) return;
        if (std::abs (size - lastSize) > 1.0e-4f || std::abs (damping - lastDamp) > 1.0e-4f || std::abs (decayMul - lastMul) > 1.0e-4f) setup (size, damping, decayMul);
        for (int i = 0; i < n; ++i)
        {
            float x[2] = { L[i], R[i] };
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < 4; ++k)
                {
                    auto& b = ap[c][k]; int& ww = apW[c][k];
                    const float d = b[(size_t) ww];
                    const float v = x[c] + 0.62f * d;
                    b[(size_t) ww] = v;
                    x[c] = d - 0.62f * v;
                    if (++ww >= (int) b.size()) ww = 0;
                }
            float o[N], sum = 0.0f;
            for (int k = 0; k < N; ++k)
            {
                modPh[k] += modRate[k]; if (modPh[k] >= 1.0f) modPh[k] -= 1.0f;
                curLen[k] += lenGlide * (len[k] - curLen[k]);
                const float d = curLen[k] + modDepth * std::sin (kTwoPi * modPh[k]);
                const float rp = (float) w - d;
                int i0 = (int) std::floor (rp); const float fr = rp - (float) i0;
                i0 %= lineMax; if (i0 < 0) i0 += lineMax;
                const int i1 = (i0 + 1) % lineMax;
                const float v = line[k][(size_t) i0] + fr * (line[k][(size_t) i1] - line[k][(size_t) i0]);
                lp[k] += dampC * (v - lp[k]);
                o[k] = lp[k] * gain[k];
                sum += o[k];
            }
            const float h = sum * (2.0f / (float) N);
            for (int k = 0; k < N; ++k)
                line[k][(size_t) w] = sanitize ((o[k] - h) + ((k & 1) ? x[1] : x[0]) * 0.35f);
            if (++w >= lineMax) w = 0;
            L[i] = (o[0] - o[2] + o[4] - o[6] + o[1] * 0.5f - o[7] * 0.5f) * outGain;
            R[i] = (o[1] - o[3] + o[5] - o[7] + o[2] * 0.5f - o[4] * 0.5f) * outGain;
        }
    }

private:
    static constexpr int N = 8;
    void setup (float size, float damping, float decayMul)
    {
        const bool first = lastSize < 0.0f;
        lastSize = size; lastDamp = damping; lastMul = decayMul;
        size = clampf (size, 0.0f, 1.0f); damping = clampf (damping, 0.0f, 1.0f);
        static const float baseMs[N] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 73.1f };
        const float scale = 0.55f + 1.05f * size;
        const float rt60 = (0.5f + 4.2f * size * size + 2.6f * size * size * size * size) * clampf (decayMul, 0.3f, 3.0f);
        for (int k = 0; k < N; ++k)
        {
            len[k] = std::min ((float) lineMax - 8.0f, baseMs[k] * scale * 0.001f * (float) sr);
            gain[k] = std::pow (10.0f, -3.0f * len[k] / (rt60 * (float) sr));
            modRate[k] = (0.11f + 0.07f * (float) k) / (float) sr;
            if (first) curLen[k] = len[k];
        }
        lenGlide = 1.0f - std::exp (-1.0f / (0.08f * (float) sr));
        modDepth = 0.0004f * (float) sr;
        const float fc = 3200.0f + 14000.0f * std::pow (1.0f - damping, 1.6f);
        dampC = 1.0f - std::exp (-kTwoPi * fc / (float) sr);
        outGain = 0.42f;
    }

    double sr = 44100.0;
    std::vector<float> ap[2][4]; int apW[2][4] {};
    std::vector<float> line[N]; float lp[N] {}, len[N] {}, curLen[N] {}, gain[N] {}, modPh[N] {}, modRate[N] {};
    int lineMax = 0, w = 0;
    float modDepth = 0.0f, dampC = 0.5f, outGain = 0.4f, lastSize = -1.0f, lastDamp = -1.0f, lastMul = 1.0f, lenGlide = 0.001f;
};

class Reverb
{
public:
    struct Params { float mix = 0.0f, size = 0.7f, damp = 0.5f, decay = 1.0f, predelayMs = 20.0f; };

    void prepare (float sampleRate, int maxBlock)
    {
        sr = sampleRate;
        hall.prepare (sr);
        pre[0].prepare ((int) (sr * 0.3f)); pre[1].prepare ((int) (sr * 0.3f));
        for (int c = 0; c < 2; ++c) { inHp[c].highPass (220.0f, 0.7f, sr); outHp[c].highPass (120.0f, 0.7f, sr); }
        wl.assign ((size_t) maxBlock, 0.0f); wr.assign ((size_t) maxBlock, 0.0f);
        mixSm.setTime (0.05f, sr); mixSm.reset (0.0f);
        preSm.setTime (0.2f, sr); preSm.reset (0.02f * sr);
        w = 0;
    }

    void process (float* L, float* R, int n, const Params& p)
    {
        n = std::min (n, (int) wl.size());
        for (int i = 0; i < n; ++i)
        {
            pre[0].write (w, inHp[0].process (L[i]));
            pre[1].write (w, inHp[1].process (R[i]));
            const double d = 2.0 + preSm.next (p.predelayMs * 0.001f * sr);
            wl[(size_t) i] = pre[0].read ((double) w - d);
            wr[(size_t) i] = pre[1].read ((double) w - d);
            ++w;
        }
        hall.process (wl.data(), wr.data(), n, p.size, p.damp, p.decay);
        for (int i = 0; i < n; ++i)
        {
            const float mix = mixSm.next (p.mix);
            const float g = mix * 1.25f;
            L[i] = L[i] * (1.0f - 0.25f * mix) + outHp[0].process (wl[(size_t) i]) * g;
            R[i] = R[i] * (1.0f - 0.25f * mix) + outHp[1].process (wr[(size_t) i]) * g;
        }
    }

private:
    float sr = 48000.0f;
    Hall hall;
    History pre[2];
    Biquad inHp[2], outHp[2];
    std::vector<float> wl, wr;
    Smooth mixSm, preSm;
    int64_t w = 0;
};

} // namespace gz
