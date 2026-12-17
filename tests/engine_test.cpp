// Brzi test DSP jezgra (bez JUCE-a):  g++ -O2 -std=c++17 -I../Source engine_test.cpp -o engine_test
#include "TensorEngine.h"
#include <cstdio>
#include <chrono>
#include <cmath>
#include <vector>

using vrijeme::TensorEngine;

static int failures = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf ("FAIL: %s\n", msg); ++failures; } else std::printf ("ok:   %s\n", msg); } while (0)

struct Stats { double peak = 0, rms = 0; bool finite = true; double maxStep = 0; };

static Stats run (TensorEngine& e, TensorEngine::Params p, double sr, double seconds, std::vector<float>* capture = nullptr, int block = 256)
{
    e.setParams (p);
    const int total = (int) (sr * seconds);
    std::vector<float> inL (block), inR (block), oL (block), oR (block);
    static long long phase = 0;
    Stats s; double acc = 0; float prev = 0; bool first = true;
    for (int done = 0; done < total; done += block)
    {
        for (int i = 0; i < block; ++i, ++phase)
        {
            const double t = (double) phase / sr;
            inL[i] = (float) (0.5 * std::sin (2 * M_PI * 220.0 * t) + 0.2 * std::sin (2 * M_PI * 1330.0 * t));
            inR[i] = (float) (0.5 * std::sin (2 * M_PI * 330.0 * t));
        }
        e.process (inL.data(), inR.data(), oL.data(), oR.data(), block);
        for (int i = 0; i < block; ++i)
        {
            if (! std::isfinite (oL[i]) || ! std::isfinite (oR[i])) s.finite = false;
            s.peak = std::max (s.peak, (double) std::abs (oL[i]));
            acc += oL[i] * oL[i];
            if (! first) s.maxStep = std::max (s.maxStep, (double) std::abs (oL[i] - prev));
            first = false;
            prev = oL[i];
            if (capture) capture->push_back (oL[i]);
        }
    }
    s.rms = std::sqrt (acc / total);
    return s;
}

int main()
{
    const double sr = 48000.0;
    TensorEngine e;
    e.prepare (sr);
    std::printf ("buffer = %lld samples (%.2f s), grain = %d\n", (long long) e.getBufferSize(), e.getBufferSize() / sr, e.getGrainLength());

    // 1) neutralno: izlaz mora biti identican ulazu sa malim kasnjenjem
    {
        TensorEngine id; id.prepare (sr);
        TensorEngine::Params p;
        std::vector<float> in, out;
        const int N = 48000;
        std::vector<float> l (N), r (N), ol (N), orr (N);
        for (int i = 0; i < N; ++i) { l[i] = (float) std::sin (i * 0.0371) * 0.7f; r[i] = l[i]; }
        id.setParams (p);
        for (int i = 0; i < N; i += 128) id.process (&l[i], &r[i], &ol[i], &orr[i], 128);
        int bestLag = -1; double bestErr = 1e9;
        for (int lag = 0; lag < 64; ++lag)
        {
            double err = 0;
            for (int i = 10000; i < N; ++i) err = std::max (err, (double) std::abs (ol[i] - l[i - lag]));
            if (err < bestErr) { bestErr = err; bestLag = lag; }
        }
        std::printf ("      neutral latency = %d samples, max error = %.2e\n", bestLag, bestErr);
        CHECK (bestErr < 1e-5 && bestLag < 16, "neutral = transparentno (bit-tacno uz par uzoraka kasnjenja)");
    }

    struct Case { const char* name; TensorEngine::Params p; };
    std::vector<Case> cases;
    { TensorEngine::Params p; p.speed = -1; cases.push_back ({ "reverse", p }); }
    { TensorEngine::Params p; p.speed = 0.5f; cases.push_back ({ "half speed (oktava dolje)", p }); }
    { TensorEngine::Params p; p.speed = 2.0f; cases.push_back ({ "double speed", p }); }
    { TensorEngine::Params p; p.pitchSemis = 12; cases.push_back ({ "pitch +12", p }); }
    { TensorEngine::Params p; p.pitchSemis = -24; p.speed = -2; cases.push_back ({ "pitch -24 + speed -2", p }); }
    { TensorEngine::Params p; p.stretch = 4; cases.push_back ({ "stretch 4:1", p }); }
    { TensorEngine::Params p; p.stretch = 0.25f; p.speed = 2; cases.push_back ({ "compress 1:4 + speed 2", p }); }
    { TensorEngine::Params p; p.direction = 1; p.lengthSec = 0.4f; cases.push_back ({ "alternate live", p }); }
    { TensorEngine::Params p; p.random = 1; cases.push_back ({ "random 100%", p }); }
    { TensorEngine::Params p; p.random = 1; p.speed = -1.3f; p.pitchSemis = 7; p.stretch = 2.5f; p.direction = 1; cases.push_back ({ "sve ekstremno", p }); }

    for (auto& c : cases)
    {
        auto s = run (e, c.p, sr, 3.0);
        char msg[256];
        std::snprintf (msg, sizeof msg, "%-28s peak %.3f rms %.3f", c.name, s.peak, s.rms);
        CHECK (s.finite && s.peak < 1.5 && s.rms > 0.01, msg);
    }

    // HOLD: petlja, onda pustanje
    for (int dir = 0; dir < 3; ++dir)
    {
        TensorEngine::Params p; p.lengthSec = 0.75f; p.direction = dir;
        run (e, p, sr, 1.0);
        p.hold = true;
        auto s = run (e, p, sr, 3.0);
        char msg[128]; std::snprintf (msg, sizeof msg, "hold dir=%d  peak %.3f rms %.3f maxStep %.3f", dir, s.peak, s.rms, s.maxStep);
        CHECK (s.finite && s.peak < 1.5 && s.rms > 0.05 && e.isHeld(), msg);
        p.hold = false;
        s = run (e, p, sr, 1.0);
        CHECK (s.finite && ! e.isHeld(), "hold release");
    }

    // Brzo okretanje svih parametara (automatika) - stabilnost
    {
        bool ok = true;
        for (int k = 0; k < 400; ++k)
        {
            TensorEngine::Params p;
            p.speed = (float) std::sin (k * 0.37) * 2.0f;
            p.pitchSemis = (float) ((k * 7) % 49 - 24);
            p.stretch = 0.25f + (float) ((k * 13) % 100) / 100.0f * 3.75f;
            p.lengthSec = 0.05f + (float) ((k * 31) % 100) / 100.0f * 4.6f;
            p.random = (float) ((k * 3) % 10) / 10.0f;
            p.direction = k % 3;
            p.hold = (k / 17) % 2;
            auto s = run (e, p, sr, 0.02, nullptr, 64);
            ok &= s.finite && s.peak < 2.0;
        }
        CHECK (ok, "agresivna automatika svih parametara: stabilno");
    }

    // TAPE STOP: usporava do tisine za stopTime, pa se vraca; bez klikova
    {
        TensorEngine t; t.prepare (sr);
        TensorEngine::Params p; p.stopTimeSec = 0.5f; p.lengthSec = 4.7f;
        const int B = 64; std::vector<float> l (B), r (B), ol (B), orr (B);
        double ph = 0; double maxStep = 0; float prev = 0; bool first = true;
        double rmsStopped = 0; int nStopped = 0; double rmsBack = 0; int nBack = 0;
        for (int blk = 0; blk < (int) (sr * 3.0) / B; ++blk)
        {
            const double tt = blk * B / sr;
            p.tapeStop = tt > 1.0 && tt < 2.0;
            t.setParams (p);
            for (int i = 0; i < B; ++i, ph += 1) { l[i] = r[i] = (float) (0.5 * std::sin (2 * M_PI * 220 * ph / sr)); }
            t.process (l.data(), r.data(), ol.data(), orr.data(), B);
            for (int i = 0; i < B; ++i)
            {
                if (! first) maxStep = std::max (maxStep, (double) std::abs (ol[i] - prev));
                prev = ol[i]; first = false;
                if (tt > 1.6 && tt < 2.0) { rmsStopped += ol[i] * ol[i]; ++nStopped; }
                if (tt > 2.6) { rmsBack += ol[i] * ol[i]; ++nBack; }
            }
        }
        rmsStopped = std::sqrt (rmsStopped / nStopped); rmsBack = std::sqrt (rmsBack / nBack);
        char msg[160]; std::snprintf (msg, sizeof msg, "tape stop: stoji rms %.4f, nazad rms %.3f, maxStep %.4f", rmsStopped, rmsBack, maxStep);
        CHECK (rmsStopped < 0.001 && rmsBack > 0.3 && maxStep < 0.03, msg);
    }

    // SYNC RESTART: neutralno -> identicno ulazu i uz restart svakih 100 ms; uz speed 0.5 bez klikova
    for (float spd : { 1.0f, 0.5f, -1.0f })
    {
        TensorEngine t; t.prepare (sr);
        TensorEngine::Params p; p.speed = spd; p.externalClock = true; p.lengthSec = 0.25f;
        t.setParams (p);
        const int N = (int) sr * 3, every = (int) (sr * 0.1);
        std::vector<float> l (N), ol (N), orr (N);
        for (int i = 0; i < N; ++i) l[i] = (float) (0.5 * std::sin (2 * M_PI * 220 * i / sr));
        for (int s0 = 0; s0 < N; s0 += every)
        {
            t.syncRestart();
            t.process (&l[s0], &l[s0], &ol[s0], &orr[s0], std::min (every, N - s0));
        }
        double maxStep = 0, err = 0, peak = 0;
        for (int i = (int) sr; i < N; ++i)
        {
            maxStep = std::max (maxStep, (double) std::abs (ol[i] - ol[i - 1]));
            err = std::max (err, (double) std::abs (ol[i] - l[i - 7]));
            peak = std::max (peak, (double) std::abs (ol[i]));
        }
        char msg[160]; std::snprintf (msg, sizeof msg, "sync restart speed %.1f: maxStep %.4f peak %.3f%s", spd, maxStep, peak,
                                      spd == 1.0f ? (err < 1e-4 ? " (bit-tacno)" : " (NIJE tacno)") : "");
        CHECK (maxStep < 0.06 && peak < 0.75 && (spd != 1.0f || err < 1e-4), msg);
    }

    // MONO: R == L i pola posla
    {
        TensorEngine t; t.prepare (sr);
        TensorEngine::Params p; p.mono = true; p.pitchSemis = 5; t.setParams (p);
        std::vector<float> l (4800), r (4800), ol (4800), orr (4800);
        for (int i = 0; i < 4800; ++i) { l[i] = (float) std::sin (i * 0.05); r[i] = l[i]; }
        t.process (l.data(), r.data(), ol.data(), orr.data(), 4800);
        bool same = true; for (int i = 0; i < 4800; ++i) same &= ol[i] == orr[i];
        CHECK (same, "mono: lijevi i desni izlaz identicni");
    }

    // CPU
    {
        TensorEngine::Params p; p.pitchSemis = 7; p.stretch = 2; p.random = 0.5f;
        const double secs = 60.0;
        auto t0 = std::chrono::high_resolution_clock::now();
        run (e, p, sr, secs, nullptr, 512);
        auto t1 = std::chrono::high_resolution_clock::now();
        const double used = std::chrono::duration<double> (t1 - t0).count();
        std::printf ("      CPU: %.1f s audija za %.3f s  ->  %.3f%% jednog jezgra (ukljucujuci generisanje test signala)\n",
                     secs, used, 100.0 * used / secs);
    }

    std::printf (failures ? "\n%d FAIL\n" : "\nSVE OK\n", failures);
    return failures ? 1 : 0;
}
