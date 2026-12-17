/*
    VRIJEME…  —  fiftyONE³
    TensorEngine: time-warp DSP jezgro (bez JUCE zavisnosti).

    Koncept:
      * "Always listening" stereo kruzni bafer (~6 s, potencija dvojke -> brzi wrap maskom).
      * Virtuelna glava trake H krece se brzinom  scan = smjer * speed / stretch.
      * Zvuk se cita sa dva preklapajuca grain-a (sin^2 prozor, 50% preklop -> suma = 1),
        svaki cita brzinom  inc = smjer * speed * pitchRatio.
        -> speed  = traka (pitch prati brzinu, ukljucujuci reverse i stop)
        -> pitch  = promjena visine bez promjene vremena
        -> stretch= promjena vremena bez promjene visine
      * Kad je speed=1, pitch=0, stretch=1 grainovi su fazno poravnati -> savrsena rekonstrukcija
        (izlaz = ulaz sa 8 uzoraka kasnjenja), dakle nema "granular" artefakata u neutralnom polozaju.
      * LIVE: glava se vraca ka "sadasnjosti" svakih LENGTH sekundi (segment).
      * HOLD: bafer se zamrzava, petlja = zadnjih LENGTH sekundi, spoj petlje se
        pretapa (equal-power) da nema klika. Smjer: FWD / ALT (ping-pong) / REV.
      * RANDOM: CD-skip ispadi, stuttering, slucajni pitch skokovi, reverse rezovi.
      * 4-tackasta Hermite interpolacija.
*/
#pragma once

#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace vrijeme
{

class TensorEngine
{
public:
    enum Direction { Forward = 0, Alternate = 1, Reverse = 2 };

    struct Params
    {
        float speed      = 1.0f;   // -2 .. +2  (negativno = reverse, 0 = stop)
        float pitchSemis = 0.0f;   // -24 .. +24
        float stretch    = 1.0f;   // 0.25 .. 4  (>1 = sporije/duze, bez promjene visine)
        float lengthSec  = 1.0f;   // 0.05 .. 4.7
        float random     = 0.0f;   // 0 .. 1
        int   direction  = Forward;
        bool  hold       = false;
        bool  tapeStop   = false;  // true = traka usporava do stopa, false = ponovo ubrzava
        float stopTimeSec = 0.8f;  // trajanje usporavanja / ubrzavanja
        bool  mono       = false;  // racuna samo jedan kanal (pola CPU-a)
        bool  externalClock = false; // segmente restartuje host tempo (syncRestart), ne interni brojac
    };

    static constexpr double kBufferSeconds = 6.0;
    static constexpr double kMaxLoopSeconds = 4.7;

    void prepare (double sampleRate)
    {
        sr = sampleRate > 0 ? sampleRate : 44100.0;

        const auto need = (size_t) std::ceil (sr * kBufferSeconds);
        size_t n = 1;
        while (n < need) n <<= 1;
        size = (int64_t) n;
        mask = size - 1;
        buf[0].assign (n, 0.0f);
        buf[1].assign (n, 0.0f);

        grainLen = std::max (256, (int) std::lround (sr * 0.046));
        grainLen &= ~1;
        hop = grainLen / 2;

        window.resize ((size_t) grainLen);
        const double pi = 3.14159265358979323846;
        for (int i = 0; i < grainLen; ++i)
        {
            const double s = std::sin (pi * (double) i / (double) grainLen);
            window[(size_t) i] = (float) (s * s);   // w[i] + w[i+hop] == 1
        }

        smoothCoef = (float) (1.0 - std::exp (-1.0 / (0.030 * sr)));
        reset();
    }

    void reset()
    {
        std::fill (buf[0].begin(), buf[0].end(), 0.0f);
        std::fill (buf[1].begin(), buf[1].end(), 0.0f);
        W = 0;
        recorded = 0;
        H = -8.0;
        hopCounter = 0;
        held = false;
        sgn = 1;
        segElapsed = 0;
        segLen = 1;
        forceRestart = true;
        curScan = 1.0;
        for (auto& g : grains) g = Grain{};
        stopR = target.tapeStop ? 1.0f : 0.0f;
        speedS = target.speed;
        stretchS = target.stretch;
        clearRandomEvents();
    }

    void setParams (const Params& p)       { target = p; }
    void setTranspose (float semis)        { transpose = semis; }

    /** Restart: u HOLD-u vraca petlju na pocetak, u LIVE-u premotava na "sada". */
    void retrigger()
    {
        if (held)
            H = (sgn > 0) ? (double) loopStart : (double) (loopStart + loopLen - 1);
        else
            forceRestart = true;

        clearRandomEvents();
        // hopCounter se NE resetuje: raspored grainova mora ostati 50% preklopljen (suma prozora = 1)
    }

    /** Restart TACNO na ovom uzorku (tempo sync). Aktivni grainovi se pretapaju (cos^2) u novi
        grain (sin^2) tokom jednog hop-a, tako da suma prozora ostaje tacno 1 -> bez klika. */
    void syncRestart()
    {
        if (stopR > 0.0f) return;                 // tokom tape stopa traka ne skace

        for (auto& g : grains)
        {
            if (! g.active) continue;
            const float w = g.released ? g.relW0 * (1.0f - window[(size_t) g.relAge]) : window[(size_t) g.age];
            g.released = true;
            g.relW0 = w;
            g.relAge = 0;
        }

        if (held) H = (sgn > 0) ? (double) loopStart : (double) (loopStart + loopLen - 1);
        else      { forceRestart = true; syncForced = true; }
        stutterRepeats = 0;
        hopCounter = 0;                           // novi grain krece odmah
    }

    /** Pun obracun. in/out mogu biti isti baferi. */
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples)
    {
        updateHoldState();

        for (int n = 0; n < numSamples; ++n)
        {
            speedS   += (target.speed   - speedS)   * smoothCoef;
            stretchS += (target.stretch - stretchS) * smoothCoef;

            // tape stop / start rampa (smoothstep -> bez trzaja na pocetku i kraju)
            {
                const float step = 1.0f / std::max (1.0f, target.stopTimeSec * (float) sr);
                stopR = target.tapeStop ? std::min (1.0f, stopR + step) : std::max (0.0f, stopR - step);
                stopMul = 1.0f - stopR * stopR * (3.0f - 2.0f * stopR);
            }

            if (! held)
            {
                buf[0][(size_t) (W & mask)] = inL[n];
                buf[1][(size_t) (W & mask)] = inR[n];
                ++W;
                ++recorded;
            }

            if (hopCounter <= 0)
            {
                spawnGrain();
                hopCounter = hop;
            }
            --hopCounter;

            float yl = 0.0f, yr = 0.0f;
            const bool mono = target.mono;
            for (auto& g : grains)
                if (g.active)
                    renderGrain (g, yl, yr, mono);

            // traka koja stoji ne svira (i SPEED = 0 i tape stop)
            const float stopGain = std::min (1.0f, std::abs (speedS * stopMul) * 4.0f);
            outL[n] = yl * stopGain;
            outR[n] = (mono ? yl : yr) * stopGain;

            advanceHead();
        }
    }

    /** Bypass: samo slusa (puni bafer), bez racunanja grainova -> skoro nula CPU. */
    void listenOnly (const float* inL, const float* inR, int numSamples)
    {
        updateHoldState();
        if (held) return;

        for (int n = 0; n < numSamples; ++n)
        {
            buf[0][(size_t) (W & mask)] = inL[n];
            buf[1][(size_t) (W & mask)] = inR[n];
            ++W;
        }
        recorded += numSamples;
        speedS = target.speed;
        stretchS = target.stretch;
        stopR = target.tapeStop ? 1.0f : 0.0f;
        for (auto& g : grains) g.active = false;
        forceRestart = true;
        hopCounter = 0;
    }

    bool isHeld() const noexcept           { return held; }

    /** Polozaj glave unutar petlje (HOLD) ili segmenta (LIVE), 0..1 - za prikaz u GUI-ju. */
    float getPlayPhase() const noexcept
    {
        if (held)
            return (float) std::clamp ((H - (double) loopStart) / (double) loopLen, 0.0, 1.0);
        return segLen > 0 ? (float) std::clamp ((double) segElapsed / (double) segLen, 0.0, 1.0) : 0.0f;
    }

    /** Stvarna duzina petlje/segmenta u sekundama. */
    float getLoopSeconds() const noexcept  { return (float) ((held ? (double) loopLen : (double) segLen) / sr); }
    /** 1 = traka ide normalno, 0 = potpuno zaustavljena (tape stop). */
    float getTapeSpeed() const noexcept    { return stopMul; }
    int  getGrainLength() const noexcept   { return grainLen; }
    int64_t getBufferSize() const noexcept { return size; }

private:
    struct Grain
    {
        double pos = 0.0, inc = 1.0;
        int age = 0;
        float gain = 1.0f;
        bool looped = false;
        bool active = false;
        bool released = false;   // pretapanje nakon syncRestart()
        int relAge = 0;
        float relW0 = 0.0f;
    };

    // ------------------------------------------------------------------ helpers
    static inline float hermite (float xm1, float x0, float x1, float x2, float t) noexcept
    {
        const float c = (x1 - xm1) * 0.5f;
        const float v = x0 - x1;
        const float w = c + v;
        const float a = w + v + (x2 - x0) * 0.5f;
        const float b = w + a;
        return (((a * t) - b) * t + c) * t + x0;
    }

    inline int64_t mapIndex (int64_t i, bool looped) const noexcept
    {
        if (looped)
        {
            int64_t r = (i - loopStart) % loopLen;
            if (r < 0) r += loopLen;
            return loopStart + r;
        }
        // live grain: nikad ne citaj nenapisano
        if (i >= W)
            i = held ? i - loopLen * (1 + (i - W) / loopLen) : W - 1;
        return i;
    }

    inline void renderGrain (Grain& g, float& yl, float& yr, bool mono) noexcept
    {
        const double fl = std::floor (g.pos);
        const auto i0 = (int64_t) fl;
        const float t = (float) (g.pos - fl);

        const auto a = (size_t) (mapIndex (i0 - 1, g.looped) & mask);
        const auto b = (size_t) (mapIndex (i0,     g.looped) & mask);
        const auto c = (size_t) (mapIndex (i0 + 1, g.looped) & mask);
        const auto d = (size_t) (mapIndex (i0 + 2, g.looped) & mask);

        const float w = (g.released ? g.relW0 * (1.0f - window[(size_t) g.relAge]) : window[(size_t) g.age]) * g.gain;
        const float* L = buf[0].data();
        yl += w * hermite (L[a], L[b], L[c], L[d], t);
        if (! mono)
        {
            const float* R = buf[1].data();
            yr += w * hermite (R[a], R[b], R[c], R[d], t);
        }

        g.pos += g.inc;
        ++g.age;
        if (g.released) { if (++g.relAge >= hop) g.active = false; }
        else if (g.age >= grainLen) g.active = false;
    }

    inline double marginFor (double inc) const noexcept { return std::max (0.0, inc - 1.0) * grainLen + 8.0; }
    inline double backFor   (double inc) const noexcept { return (std::max (0.0, -inc) + 1.0) * grainLen + 8.0; }

    void updateHoldState()
    {
        if (target.hold && ! held)
        {
            const int64_t splice = std::max<int64_t> (32, (int64_t) (0.010 * sr));
            const int64_t avail  = std::min<int64_t> (recorded, size - 4 * grainLen) - splice - 8;
            if (avail < 2 * grainLen)
                return; // jos nema dovoljno snimljenog zvuka

            int64_t len = (int64_t) std::lround (std::clamp ((double) target.lengthSec, 0.05, kMaxLoopSeconds) * sr);
            len = std::clamp<int64_t> (len, (int64_t) grainLen, avail);

            loopLen = len;
            loopStart = W - len;
            const int64_t loopEnd = W;

            // Pretapanje kraja petlje u ono sto prethodi pocetku -> spoj bez klika.
            // Zakon pretapanja se prilagodjava korelaciji signala (linearno za korelisan,
            // equal-power za nekorelisan materijal) tako da glasnoca ostane konstantna.
            const int64_t X = std::min<int64_t> (splice, len / 4);
            double sxy = 0.0, sxx = 0.0, syy = 0.0;
            for (int64_t i = 0; i < X; ++i)
            {
                const auto a = (size_t) ((loopEnd - X + i) & mask);
                const auto b = (size_t) ((loopStart - X + i) & mask);
                for (int ch = 0; ch < 2; ++ch)
                {
                    sxy += (double) buf[ch][a] * buf[ch][b];
                    sxx += (double) buf[ch][a] * buf[ch][a];
                    syy += (double) buf[ch][b] * buf[ch][b];
                }
            }
            const double rho = (sxx > 1e-12 && syy > 1e-12) ? std::clamp (sxy / std::sqrt (sxx * syy), -1.0, 1.0) : 0.0;

            for (int64_t i = 0; i < X; ++i)
            {
                const double f = (double) (i + 1) / (double) (X + 1);
                const double lo = 1.0 - f, ln = f;
                const double norm = 1.0 / std::sqrt (std::max (0.25, lo * lo + ln * ln + 2.0 * rho * lo * ln));
                const float gOld = (float) (lo * norm);
                const float gNew = (float) (ln * norm);
                const auto dst = (size_t) ((loopEnd - X + i) & mask);
                const auto src = (size_t) ((loopStart - X + i) & mask);
                for (int ch = 0; ch < 2; ++ch)
                    buf[ch][dst] = buf[ch][dst] * gOld + buf[ch][src] * gNew;
            }

            held = true;
            sgn = (target.direction == Reverse) ? -1 : 1;
            H = (sgn > 0) ? (double) loopStart : (double) (loopEnd - 1);
            clearRandomEvents();
        }
        else if (! target.hold && held)
        {
            held = false;
            forceRestart = true;
            clearRandomEvents();
        }
    }

    void restartSegment (double scan, double inc)
    {
        double L = std::clamp ((double) target.lengthSec, 0.05, kMaxLoopSeconds) * sr;
        const double margin = marginFor (inc);
        const double back   = backFor (inc);
        const double room   = (double) size - margin - back - 16.0;
        const double drift  = std::abs (scan - 1.0);
        if (drift > 1e-9)
            L = std::min (L, std::max ((double) hop, room / drift));

        const double d0 = margin + std::max (0.0, scan - 1.0) * L;
        H = (double) W - d0;
        segLen = (int64_t) L;
        segElapsed = 0;
        forceRestart = false;
    }

    void spawnGrain()
    {
        randomTick();

        if (! held)
        {
            if (target.direction == Alternate) { /* sgn se mijenja na restartu segmenta */ }
            else sgn = (target.direction == Reverse) ? -1 : 1;
        }
        else if (target.direction != Alternate)
        {
            sgn = (target.direction == Reverse) ? -1 : 1;
        }

        auto computeRates = [this] (double& scan, double& inc)
        {
            const double dir = (double) sgn * (revHops > 0 ? -1.0 : 1.0);
            const double ratio = std::exp2 ((target.pitchSemis + transpose + randPitch) / 12.0);
            const double sp = (double) speedS * (double) stopMul;
            scan = dir * sp / std::max (0.25, (double) stretchS);
            inc  = std::clamp (dir * sp * ratio, -4.0, 4.0);
        };

        double scan, inc;
        computeRates (scan, inc);

        if (! held)
        {
            const double d = (double) W - H;
            // vremenski restart samo kad traka ide normalno i kad tempo nije spoljni sat
            const bool timeUp = stopR <= 0.0f && ! target.externalClock && segElapsed >= segLen;
            const bool stale = forceRestart
                            || timeUp
                            || d < marginFor (inc)
                            || d > (double) size - backFor (inc);
            if (stale)
            {
                if (target.direction == Alternate && (! forceRestart || syncForced))
                {
                    sgn = -sgn;
                    computeRates (scan, inc);
                }
                restartSegment (scan, inc);
                syncForced = false;
                stutterRepeats = 0;
            }
        }

        // ---- stutter (ponavljanje isjecka)
        if (stutterRepeats > 0)
        {
            if (++stutterHopPos >= stutterLenHops)
            {
                stutterHopPos = 0;
                --stutterRepeats;
                const double d = (double) W - stutterAnchor;
                if (held || (d >= marginFor (inc) && d <= (double) size - backFor (inc)))
                    H = stutterAnchor;
                else
                    stutterRepeats = 0;
            }
        }

        curScan = scan;

        Grain* free = &grains[0];
        for (auto& cand : grains)
            if (! cand.active) { free = &cand; break; }
        Grain& g = *free;
        g.active = true;
        g.released = false;
        g.relAge = 0;
        g.pos = H;
        g.inc = inc;
        g.age = 0;
        g.gain = dropoutHops > 0 ? 0.0f : 1.0f;
        g.looped = held;
    }

    void advanceHead()
    {
        H += curScan;

        if (held)
        {
            const double a = (double) loopStart;
            const double b = (double) (loopStart + loopLen);
            const double len = (double) loopLen;

            if (target.direction == Alternate)
            {
                if (H >= b)       { H = 2.0 * b - H - 1.0; sgn = -sgn; curScan = -curScan; }
                else if (H < a)   { H = 2.0 * a - H;       sgn = -sgn; curScan = -curScan; }
                H = std::clamp (H, a, b - 1.0);
            }
            else
            {
                while (H >= b) H -= len;
                while (H < a)  H += len;
            }
        }
        else
        {
            ++segElapsed;
        }
    }

    // ------------------------------------------------------------------ random
    inline uint32_t rng() noexcept
    {
        rngState ^= rngState << 13;
        rngState ^= rngState >> 17;
        rngState ^= rngState << 5;
        return rngState;
    }
    inline float rand01() noexcept { return (float) (rng() >> 8) * (1.0f / 16777216.0f); }

    void clearRandomEvents()
    {
        stutterRepeats = 0; stutterHopPos = 0;
        pitchHops = 0; randPitch = 0.0f;
        dropoutHops = 0; revHops = 0;
    }

    void randomTick()
    {
        if (dropoutHops > 0) --dropoutHops;
        if (revHops > 0)     --revHops;
        if (pitchHops > 0 && --pitchHops == 0) randPitch = 0.0f;

        const float r = target.random;
        if (r <= 0.001f) { if (stutterRepeats == 0) clearRandomEvents(); return; }

        const bool busy = stutterRepeats > 0 || pitchHops > 0 || dropoutHops > 0 || revHops > 0;
        if (busy) return;

        // vjerovatnoca po hop-u (~23 ms). Niski RANDOM = rijetki "CD skip", visoki = haos.
        const float p = r * r * 0.30f;
        if (rand01() >= p) return;

        const float pick = rand01();
        // Na niskim vrijednostima dominiraju ispadi i stutteri, na visokim pitch i reverse rezovi.
        const float wDrop = 0.40f - 0.20f * r;
        const float wStut = 0.40f;
        const float wPitch = 0.10f + 0.15f * r;

        if (pick < wDrop)
        {
            dropoutHops = 1 + (int) (rand01() * (1.0f + 2.0f * r));
        }
        else if (pick < wDrop + wStut)
        {
            stutterAnchor = H;
            stutterLenHops = 1 + (int) (rand01() * (2.0f + 6.0f * r));
            stutterRepeats = 1 + (int) (rand01() * (2.0f + 4.0f * r));
            stutterHopPos = 0;
        }
        else if (pick < wDrop + wStut + wPitch)
        {
            static constexpr float steps[] = { -12.0f, -5.0f, 7.0f, 12.0f, -24.0f, 19.0f };
            const int range = r < 0.5f ? 4 : 6;
            randPitch = steps[(int) (rand01() * (float) range) % range];
            pitchHops = 4 + (int) (rand01() * 12.0f * r);
        }
        else
        {
            revHops = 4 + (int) (rand01() * 12.0f * r);
        }
    }

    // ------------------------------------------------------------------ state
    double sr = 44100.0;
    std::vector<float> buf[2];
    std::vector<float> window;
    int64_t size = 1, mask = 0;
    int grainLen = 2048, hop = 1024;

    int64_t W = 0, recorded = 0;
    double H = 0.0, curScan = 1.0;
    int hopCounter = 0;
    int sgn = 1;

    int64_t segElapsed = 0, segLen = 1;
    bool forceRestart = true;

    bool held = false;
    int64_t loopStart = 0, loopLen = 1;

    Grain grains[4];   // 2 u radu + do 2 koja se pretapaju nakon syncRestart()
    float stopR = 0.0f, stopMul = 1.0f;
    bool syncForced = false;

    Params target;
    float speedS = 1.0f, stretchS = 1.0f, smoothCoef = 0.001f;
    float transpose = 0.0f;

    uint32_t rngState = 0x9E3779B9u;
    double stutterAnchor = 0.0;
    int stutterLenHops = 0, stutterRepeats = 0, stutterHopPos = 0;
    int pitchHops = 0, dropoutHops = 0, revHops = 0;
    float randPitch = 0.0f;
};

} // namespace vrijeme
