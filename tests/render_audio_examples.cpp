// Renderuje audio primjere kroz isto DSP jezgro koje koristi plugin
#include "TensorEngine.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <functional>
#include <string>
#include <cstdint>
using vrijeme::TensorEngine;
static const double SR = 48000.0;

// --- suvi izvor: "gitara" (Karplus-Strong) arpeggio, Am - F - C - G
static std::vector<float> makeSource (double secs)
{
    const int N = (int) (secs * SR);
    std::vector<float> out (N, 0.f);
    const double chords[4][4] = { {57,60,64,69}, {53,57,60,65}, {48,55,60,64}, {55,59,62,67} };
    const double step = 0.25;                       // osmine na 120 BPM
    uint32_t rs = 12345;
    auto rnd = [&]{ rs = rs*1664525u + 1013904223u; return (float)((rs>>8)/16777216.0)*2.f-1.f; };
    int idx = 0;
    for (double t = 0; t < secs - 0.1; t += step, ++idx)
    {
        const auto& ch = chords[(idx / 8) % 4];
        const int pat[8] = {0,1,2,3,2,1,3,2};
        double midi = ch[pat[idx % 8]];
        if (idx % 8 == 0) midi -= 12;
        double f = 440.0 * std::pow (2.0, (midi - 69) / 12.0);
        int L = (int) (SR / f);
        std::vector<float> dl (L);
        for (auto& v : dl) v = rnd();
        // blagi low-pass pobude
        for (int i = 1; i < L; ++i) dl[i] = 0.5f*(dl[i] + dl[i-1]);
        int start = (int) (t * SR); int p = 0;
        float vel = (idx % 8 == 0) ? 0.55f : 0.38f;
        for (int n = start; n < N && n < start + (int)(SR*2.2); ++n)
        {
            float a = dl[p]; int q = (p + 1) % L; float b = dl[q];
            float y = 0.4985f * (a + b);
            dl[p] = y; p = q;
            out[n] += a * vel;
        }
    }
    // mekano zasićenje
    for (auto& v : out) v = std::tanh (v * 1.2f) * 0.8f;
    return out;
}

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    const uint32_t n = (uint32_t) L.size(), bytes = n * 4;
    auto w32 = [&](uint32_t v){ std::fwrite (&v, 4, 1, f); };
    auto w16 = [&](uint16_t v){ std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); w32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    w32 (16); w16 (1); w16 (2); w32 ((uint32_t) SR); w32 ((uint32_t) SR * 4); w16 (4); w16 (16);
    std::fwrite ("data", 1, 4, f); w32 (bytes);
    for (uint32_t i = 0; i < n; ++i)
        for (float v : { L[i], R[i] })
        {
            float c = std::fmax (-1.f, std::fmin (1.f, v));
            int16_t s = (int16_t) std::lrint (c * 32767.f); std::fwrite (&s, 2, 1, f);
        }
    std::fclose (f);
}

struct Ctl { TensorEngine::Params p; float blend = 0.6f; bool killDry = false; };
using Automation = std::function<void (double t, Ctl&, TensorEngine&)>;

static void render (const std::string& name, const std::vector<float>& src, Automation autom)
{
    TensorEngine e; e.prepare (SR);
    const int N = (int) src.size(), B = 256;
    std::vector<float> L (N), R (N), wl (B), wr (B);
    float dryG = 1, wetG = 0;
    for (int s = 0; s < N; s += B)
    {
        const int n = std::min (B, N - s);
        Ctl c; autom (s / SR, c, e);
        e.setParams (c.p);
        e.process (&src[s], &src[s], wl.data(), wr.data(), n);
        const float td = c.killDry ? 0.f : std::cos (c.blend * 1.5707963f), tw = std::sin (c.blend * 1.5707963f);
        for (int i = 0; i < n; ++i)
        {
            dryG += (td - dryG) * 0.002f; wetG += (tw - wetG) * 0.002f;
            L[s+i] = src[s+i] * dryG + wl[i] * wetG;
            R[s+i] = src[s+i] * dryG + wr[i] * wetG;
        }
    }
    writeWav (name, L, R);
    std::printf ("%s\n", name.c_str());
}

int main()
{
    auto src = makeSource (14.0);
    render ("00_dry.wav", src, [] (double, Ctl& c, TensorEngine&) { c.blend = 0.0f; });
    render ("01_reverse.wav", src, [] (double, Ctl& c, TensorEngine&) { c.p.speed = -1; c.p.lengthSec = 1.0f; });
    render ("02_pola_brzine.wav", src, [] (double, Ctl& c, TensorEngine&) { c.p.speed = 0.5f; c.p.lengthSec = 2.0f; });
    render ("03_oktava_gore.wav", src, [] (double, Ctl& c, TensorEngine&) { c.p.pitchSemis = 12; c.blend = 0.5f; });
    render ("04_reverse_oktava_dolje.wav", src, [] (double, Ctl& c, TensorEngine&) { c.p.speed = -1; c.p.pitchSemis = -12; c.p.lengthSec = 1.5f; });
    render ("05_stretch_4_1.wav", src, [] (double, Ctl& c, TensorEngine&) { c.p.stretch = 4; c.p.lengthSec = 3.0f; c.blend = 0.75f; });
    render ("06_tape_stop.wav", src, [] (double t, Ctl& c, TensorEngine&)
    {
        // traka usporava do stopa i ponovo krece, dva puta
        double ph = std::fmod (t, 7.0);
        c.p.speed = ph < 3.0 ? 1.0f : ph < 5.0 ? (float) (1.0 - (ph - 3.0) / 2.0) : (float) ((ph - 5.0) / 2.0);
        c.p.lengthSec = 4.7f; c.blend = 1.0f;
    });
    render ("07_hold_klatno.wav", src, [] (double t, Ctl& c, TensorEngine&)
    {
        c.p.lengthSec = 1.0f; c.p.direction = 1; c.p.hold = t > 4.0; c.blend = t > 4.0 ? 1.0f : 0.0f;
        c.killDry = t > 4.0;
    });
    render ("08_cd_skip.wav", src, [] (double, Ctl& c, TensorEngine&) { c.p.random = 0.35f; c.p.lengthSec = 0.6f; c.blend = 0.8f; });
    render ("09_haos.wav", src, [] (double, Ctl& c, TensorEngine&) { c.p.speed = -1.3f; c.p.pitchSemis = 7; c.p.stretch = 2; c.p.lengthSec = 0.8f; c.p.random = 0.9f; c.p.direction = 1; c.blend = 0.7f; });
    render ("10_midi_note_retrigger.wav", src, [] (double t, Ctl& c, TensorEngine& e)
    {
        // HOLD od 2 s, zatim MIDI note svakih 0.5 s: C3, Eb3, G3, C4 ... (retrigger + transpozicija)
        c.p.lengthSec = 0.5f; c.p.hold = t > 2.0; c.blend = 1.0f; c.killDry = t > 2.0;
        static int last = -1;
        if (t > 2.0)
        {
            const int k = (int) ((t - 2.0) / 0.5);
            if (k != last) { last = k; const int notes[8] = {0,3,7,12,10,7,3,-5}; e.setTranspose ((float) notes[k % 8]); e.retrigger(); }
        }
    });
    return 0;
}
