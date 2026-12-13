#pragma once
// SAMPLE: an older recording or any audio file, played next to (or instead of) the live mic.
// Modes: Off, Loop with the song (follows Cakewalk's play position), Free loop, One-shot (pad / button).
// Speed works like a tape machine: slower = lower. 5 ms fades at every loop point and start/stop.
#include "Dsp.h"

namespace gz
{

struct SampleData
{
    std::vector<float> l, r;
    double sampleRate = 44100.0;
    int length() const { return (int) l.size(); }
};

class SamplePlayer
{
public:
    enum Mode { Off = 0, HostLoop, FreeLoop, OneShot };
    struct Params { int mode = Off; float semis = 0.0f; bool reverse = false; float start = 0.0f, length = 1.0f; };

    void prepare (float sampleRate) { sr = sampleRate; fade = 0.0f; pos = 0.0; playing = false; fadeStep = 1.0f / (0.005f * sr); }
    void trigger() { triggerReq = true; }
    float progress() const { return uiProgress; }

    // host: playing + position in seconds (only used in HostLoop)
    void render (const SampleData* d, float* L, float* R, int n, const Params& p, bool hostPlaying, double hostSeconds)
    {
        if (d == nullptr || d->length() < 16 || p.mode == Off)
        {
            for (int i = 0; i < n; ++i) { L[i] = 0.0f; R[i] = 0.0f; }
            playing = false; fade = 0.0f; uiProgress = -1.0f;
            return;
        }
        const int len = d->length();
        const double a = clampf (p.start, 0.0f, 0.98f) * len;
        const double regionLen = std::max (64.0, clampf (p.length, 0.02f, 1.0f) * (len - a));
        const double rate = std::exp2 (p.semis / 12.0) * d->sampleRate / sr;
        const double fadeLen = 0.005 * d->sampleRate;

        if (p.mode == HostLoop)
        {
            playing = hostPlaying;
            if (hostPlaying) pos = std::fmod (std::max (0.0, hostSeconds) * d->sampleRate * std::exp2 (p.semis / 12.0), regionLen);
        }
        else if (p.mode == FreeLoop) playing = true;
        else if (p.mode == OneShot && triggerReq) { pos = 0.0; playing = true; fade = 0.0f; }
        triggerReq = false;

        for (int i = 0; i < n; ++i)
        {
            const float target = playing ? 1.0f : 0.0f;
            if (fade < target) fade = std::min (target, fade + fadeStep);
            else if (fade > target) fade = std::max (target, fade - fadeStep);

            float l = 0.0f, r = 0.0f;
            if (fade > 0.0f)
            {
                const double rp = p.reverse ? (regionLen - 1.0 - pos) : pos;
                const double ap = a + std::max (0.0, std::min (rp, regionLen - 2.0));
                const float edge = (float) std::min (1.0, std::min (pos, regionLen - pos) / fadeLen);
                l = readAt (d->l, ap) * edge * fade;
                r = readAt (d->r, ap) * edge * fade;
            }
            L[i] = l; R[i] = r;

            if (playing || fade > 0.0f)
            {
                pos += rate;
                if (pos >= regionLen)
                {
                    if (p.mode == OneShot) { playing = false; pos = regionLen - 1.0; }
                    else pos = std::fmod (pos, regionLen);
                }
            }
        }
        uiProgress = (float) (pos / regionLen);
    }

private:
    static float readAt (const std::vector<float>& v, double p)
    {
        const int n = (int) v.size();
        const int i = (int) p; const float f = (float) (p - i);
        const int i1 = std::min (n - 1, i + 1);
        return v[(size_t) std::max (0, std::min (n - 1, i))] * (1.0f - f) + v[(size_t) i1] * f;
    }

    float sr = 48000.0f, fade = 0.0f, fadeStep = 0.004f, uiProgress = -1.0f;
    double pos = 0.0;
    bool playing = false, triggerReq = false;
};

} // namespace gz
