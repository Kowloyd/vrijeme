/*
    VRIJEME…  —  LO CUT / HI CUT
    2-polni TPT state-variable filteri (Zavalishin), Butterworth (Q = 0.7071): bez rezonance,
    stabilni pri brzoj modulaciji (nema "zipper" i eksplozija kao kod direktnih biquad formi).
    Frekvencija se gladi eksponencijalno, koeficijenti se racunaju svakih 16 uzoraka.
    Na krajnjim polozajima (LO CUT 20 Hz, HI CUT 20 kHz) filter se zaobilazi -> potpuno transparentno.
*/
#pragma once

#include <cmath>
#include <algorithm>

namespace vrijeme
{

class CutFilters
{
public:
    static constexpr float kLoOff = 20.0f;      // LO CUT na minimumu = iskljucen
    static constexpr float kHiOff = 20000.0f;   // HI CUT na maksimumu = iskljucen

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        smooth = 1.0f - std::exp (-16.0f / (0.020f * sr));   // ~20 ms, po bloku od 16
        reset();
    }

    void reset()
    {
        for (auto& c : ch) c = State{};
        loF = loT; hiF = hiT;
        counter = 0;
        update();
    }

    void setCutoffs (float loHz, float hiHz)
    {
        loT = std::clamp (loHz, kLoOff, 20000.0f);
        hiT = std::clamp (hiHz, 200.0f, kHiOff);
    }

    /** Obrada na mjestu, 1 ili 2 kanala. */
    void process (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            if (counter-- <= 0)
            {
                counter = 15;
                loF += (loT - loF) * smooth;
                hiF += (hiT - hiF) * smooth;
                update();
            }
            if (loActive) { L[i] = hp (ch[0], L[i]); if (R != nullptr) R[i] = hp (ch[1], R[i]); }
            if (hiActive) { L[i] = lp (ch[0], L[i]); if (R != nullptr) R[i] = lp (ch[1], R[i]); }
        }
    }

private:
    struct State { float h1 = 0, h2 = 0, l1 = 0, l2 = 0; };

    void update()
    {
        const float nyq = 0.45f * sr;
        const bool newLo = loF > kLoOff + 0.5f;
        const bool newHi = hiF < std::min (kHiOff - 1.0f, nyq);
        if (newLo && ! loActive) for (auto& c : ch) c.h1 = c.h2 = 0.0f;   // cist start
        if (newHi && ! hiActive) for (auto& c : ch) c.l1 = c.l2 = 0.0f;
        loActive = newLo; hiActive = newHi;

        const float k = 1.41421356f;   // 1/Q, Q = 0.7071
        const float gl = std::tan (3.14159265f * std::min (loF, nyq) / sr);
        const float gh = std::tan (3.14159265f * std::min (hiF, nyq) / sr);
        loG = gl; loK = k; loA1 = 1.0f / (1.0f + gl * (gl + k));
        hiG = gh; hiK = k; hiA1 = 1.0f / (1.0f + gh * (gh + k));
    }

    // Cytomic TPT SVF:  v1 = band, v2 = low, high = x - k*v1 - v2
    inline float hp (State& s, float x) noexcept
    {
        const float v3 = x - s.h2;
        const float v1 = loA1 * s.h1 + loG * loA1 * v3;
        const float v2 = s.h2 + loG * v1;
        s.h1 = 2.0f * v1 - s.h1;
        s.h2 = 2.0f * v2 - s.h2;
        return x - loK * v1 - v2;
    }

    inline float lp (State& s, float x) noexcept
    {
        const float v3 = x - s.l2;
        const float v1 = hiA1 * s.l1 + hiG * hiA1 * v3;          // band
        const float v2 = s.l2 + hiG * v1;                        // low
        s.l1 = 2.0f * v1 - s.l1;
        s.l2 = 2.0f * v2 - s.l2;
        return v2;
    }

    float sr = 44100.0f, smooth = 0.1f;
    float loT = kLoOff, hiT = kHiOff, loF = kLoOff, hiF = kHiOff;
    float loG = 0, loK = 1.414f, loA1 = 1, hiG = 0, hiK = 1.414f, hiA1 = 1;
    bool loActive = false, hiActive = false;
    int counter = 0;
    State ch[2];
};

} // namespace vrijeme
