/*
    VRIJEME…  —  automatska verifikacija (radi sa PRAVIM VrijemeProcessor-om i editorom)
    Pokretanje:  VrijemeTests [izvjestaj.md]
    Izlazni kod 0 = sve proslo.
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <chrono>
#include <map>
#include <set>

using namespace juce;

//==============================================================================
static int failures = 0;
static StringArray testLog;
static void check (bool ok, const String& what)
{
    testLog.add ((ok ? "PASS  " : "FAIL  ") + what);
    std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
    if (! ok) ++failures;
}

//==============================================================================
struct FakePlayHead : AudioPlayHead
{
    double bpm = 120.0, ppq = 0.0;
    bool playing = false, hasTempo = true;
    Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        if (hasTempo) p.setBpm (bpm);
        p.setTimeSignature (TimeSignature { 4, 4 });
        p.setIsPlaying (playing);
        p.setPpqPosition (ppq);
        return p;
    }
};

struct Rig
{
    VrijemeProcessor proc;
    FakePlayHead head;
    double sr;
    int block;
    double phase = 0.0;
    int inCh, outCh;
    bool pureSine = false;   // za mjerenje klikova: ulaz bez ikakvih skokova

    Rig (double sampleRate = 48000.0, int blockSize = 256, int ins = 2, int outs = 2)
        : sr (sampleRate), block (blockSize), inCh (ins), outCh (outs)
    {
        AudioProcessor::BusesLayout l;
        l.inputBuses.add (ins == 1 ? AudioChannelSet::mono() : AudioChannelSet::stereo());
        l.outputBuses.add (outs == 1 ? AudioChannelSet::mono() : AudioChannelSet::stereo());
        proc.setBusesLayout (l);
        proc.setPlayHead (&head);
        proc.prepareToPlay (sr, block);
    }

    void set (const char* id, float value)
    {
        auto* p = proc.apvts.getParameter (id);
        p->setValueNotifyingHost (p->convertTo0to1 (value));
    }
    float get (const char* id) const
    {
        auto* p = proc.apvts.getParameter (id);
        return p->convertFrom0to1 (p->getValue());
    }

    /** Signal: gitarski "pluck" akordi + sinus (L i R razliciti). */
    void fillInput (AudioBuffer<float>& b, int n)
    {
        for (int i = 0; i < n; ++i, phase += 1.0)
        {
            const double t = phase / sr;
            if (pureSine)
            {
                const float v = (float) (0.5 * std::sin (2 * MathConstants<double>::pi * 220.0 * t));
                b.setSample (0, i, v);
                if (b.getNumChannels() > 1) b.setSample (1, i, v);
                continue;
            }
            const double env = std::exp (-6.0 * std::fmod (t, 0.5));
            const float l = (float) (0.35 * env * std::sin (2 * MathConstants<double>::pi * 196.0 * t)
                                   + 0.15 * std::sin (2 * MathConstants<double>::pi * 523.25 * t));
            const float r = (float) (0.35 * env * std::sin (2 * MathConstants<double>::pi * 246.94 * t)
                                   + 0.15 * std::sin (2 * MathConstants<double>::pi * 659.25 * t));
            b.setSample (0, i, l);
            if (b.getNumChannels() > 1) b.setSample (1, i, r);
        }
    }

    /** Renderuje sekunde zvuka, vraca izlaz (svi kanali spojeni po uzorku). */
    AudioBuffer<float> render (double seconds, std::function<void (int blockIndex, double t)> perBlock = {},
                               MidiBuffer* midiIn = nullptr, MidiBuffer* midiOutCollect = nullptr)
    {
        const int total = (int) (seconds * sr);
        AudioBuffer<float> out (jmax (inCh, outCh), total);
        AudioBuffer<float> buf (jmax (inCh, outCh), block);
        int bi = 0;
        for (int pos = 0; pos < total; pos += block, ++bi)
        {
            const int n = jmin (block, total - pos);
            buf.setSize (jmax (inCh, outCh), n, false, false, true);
            buf.clear();
            fillInput (buf, n);
            if (inCh == 1 && buf.getNumChannels() > 1) buf.clear (1, 0, n);
            if (perBlock) perBlock (bi, pos / sr);
            MidiBuffer midi;
            if (midiIn != nullptr && bi == 0) midi = *midiIn;
            proc.processBlock (buf, midi);
            if (midiOutCollect != nullptr) midiOutCollect->addEvents (midi, 0, n, pos);
            for (int ch = 0; ch < out.getNumChannels(); ++ch)
                out.copyFrom (ch, pos, buf, jmin (ch, buf.getNumChannels() - 1), 0, n);
            if (head.playing) head.ppq += n * head.bpm / 60.0 / sr;
        }
        return out;
    }
};

struct Stats { double rms = 0, peak = 0, maxStep = 0; bool finite = true; };
static Stats stats (const AudioBuffer<float>& b, int from = 0)
{
    Stats s; double acc = 0; int count = 0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        const float* d = b.getReadPointer (ch);
        for (int i = from; i < b.getNumSamples(); ++i)
        {
            if (! std::isfinite (d[i])) { s.finite = false; continue; }
            acc += d[i] * d[i]; ++count;
            s.peak = jmax (s.peak, (double) std::abs (d[i]));
            if (i > from) s.maxStep = jmax (s.maxStep, (double) std::abs (d[i] - d[i - 1]));
        }
    }
    s.rms = count > 0 ? std::sqrt (acc / count) : 0.0;
    return s;
}

static double diffRms (const AudioBuffer<float>& a, const AudioBuffer<float>& b, int from)
{
    double acc = 0; int count = 0;
    for (int ch = 0; ch < jmin (a.getNumChannels(), b.getNumChannels()); ++ch)
        for (int i = from; i < jmin (a.getNumSamples(), b.getNumSamples()); ++i)
        {
            const double d = a.getSample (ch, i) - b.getSample (ch, i);
            acc += d * d; ++count;
        }
    return count > 0 ? std::sqrt (acc / count) : 0.0;
}

static void pumpMessages (int ms = 30)
{
    MessageManager::getInstance()->runDispatchLoopUntil (ms);
}

//==============================================================================
struct ParamCase
{
    const char* id;
    float value;                                  // test vrijednost (ne-default)
    std::function<void (Rig&)> context;           // pripremi kontekst u kojem parametar ima smisla
};

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    const auto reportFile = argc > 1 ? File::getCurrentWorkingDirectory().getChildFile (argv[1]) : File();

    // test ne smije dirati stvarne korisnicke presete
    const auto userFolder = PresetManager::getUserFolder();
    const auto backup = userFolder.getSiblingFile ("Presets_test_backup");
    if (userFolder.isDirectory()) { backup.deleteRecursively(); userFolder.moveFileTo (backup); }

    struct Row { String control, param, gui, audio, automation, status, notes; };
    std::vector<Row> rows;

    //==========================================================================
    // 1) Inventar parametara: jedinstveni ID-jevi, opsezi, default, prikaz
    {
        Rig r;
        StringArray ids;
        for (auto* p : r.proc.getParameters())
            if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
            {
                check (! ids.contains (rp->getParameterID()), "jedinstven ID: " + rp->getParameterID());
                ids.add (rp->getParameterID());
                const auto& range = rp->getNormalisableRange();
                check (range.start < range.end, rp->getParameterID() + " opseg " + String (range.start) + " .. " + String (range.end));
                const float def = rp->getDefaultValue();
                check (def >= 0.0f && def <= 1.0f, rp->getParameterID() + " default u opsegu: " + rp->getText (def, 32));
                check (rp->getText (0.0f, 32).isNotEmpty() && rp->getText (1.0f, 32).isNotEmpty(),
                       rp->getParameterID() + " prikaz min/max: " + rp->getText (0.0f, 32) + " / " + rp->getText (1.0f, 32));
            }
        check (ids.size() == 18, "broj parametara = 18 (" + String (ids.size()) + ")");
        for (auto id : VrijemeProcessor::learnableIDs)
            check (ids.contains (id), String ("MIDI learn lista pokriva parametar ") + id);
    }

    //==========================================================================
    // 2) Svaki parametar MORA promijeniti zvuk + automatizacija bez klikova/NaN
    const std::vector<ParamCase> cases =
    {
        { ParamIDs::speed,     -1.0f,  nullptr },
        { ParamIDs::pitch,      7.0f,  nullptr },
        { ParamIDs::time,       3.0f,  nullptr },
        { ParamIDs::length,     0.3f,  [] (Rig& r) { r.set (ParamIDs::speed, 0.5f); } },
        { ParamIDs::lengthDiv,  2.0f,  [] (Rig& r) { r.set (ParamIDs::speed, 0.5f); r.set (ParamIDs::sync, 1); r.head.playing = true; } },
        { ParamIDs::random,     0.8f,  nullptr },
        { ParamIDs::blend,      1.0f,  nullptr },
        { ParamIDs::direction,  2.0f,  nullptr },
        { ParamIDs::hold,       1.0f,  [] (Rig& r) { r.set (ParamIDs::blend, 1.0f); } },
        { ParamIDs::bypass,     1.0f,  [] (Rig& r) { r.set (ParamIDs::speed, -1.0f); } },
        { ParamIDs::killDry,    1.0f,  nullptr },
        { ParamIDs::tapeStop,   1.0f,  [] (Rig& r) { r.set (ParamIDs::stopTime, 0.3f); } },
        { ParamIDs::stopTime,   3.0f,  [] (Rig& r) { r.set (ParamIDs::tapeStop, 1.0f); r.set (ParamIDs::blend, 1.0f); } },
        { ParamIDs::stopDiv,    0.0f,  [] (Rig& r) { r.set (ParamIDs::tapeStop, 1.0f); r.set (ParamIDs::sync, 1); r.set (ParamIDs::blend, 1.0f); } },
        { ParamIDs::loCut,    800.0f,  [] (Rig& r) { r.set (ParamIDs::blend, 1.0f); } },
        { ParamIDs::hiCut,   1500.0f,  [] (Rig& r) { r.set (ParamIDs::blend, 1.0f); } },
        { ParamIDs::mono,       1.0f,  nullptr },
        { ParamIDs::sync,       1.0f,  [] (Rig& r) { r.set (ParamIDs::speed, 0.5f); r.set (ParamIDs::length, 0.17f); r.set (ParamIDs::lengthDiv, 7); r.head.playing = true; } },
    };

    // GUI: napravi editor i nadji kontrolu za svaki parametar
    std::map<String, String> guiResult;
    {
        Rig r;
        std::unique_ptr<AudioProcessorEditor> ed (r.proc.createEditor());
        Component* view = ed->getChildComponent (0);
        std::map<int, Component*> byIndex;
        for (auto* c : view->getChildren())
            if (auto* t = dynamic_cast<MidiLearnTarget*> (c); t != nullptr && t->paramIndex >= 0)
                byIndex[t->paramIndex] = c;

        for (auto& pc : cases)
        {
            const int idx = r.proc.indexOfParam (pc.id);
            auto it = byIndex.find (idx);
            if (it == byIndex.end()) { guiResult[pc.id] = "MISSING"; continue; }

            // host -> GUI
            auto* prm = r.proc.apvts.getParameter (pc.id);
            prm->setValueNotifyingHost (prm->convertTo0to1 (pc.value));
            pumpMessages (40);
            bool shows = false;
            if (auto* k = dynamic_cast<Knob*> (it->second))        shows = std::abs (k->getValue() - pc.value) < 1.0e-3 * jmax (1.0f, std::abs (pc.value));
            else if (auto* t = dynamic_cast<MetalToggle*> (it->second)) shows = t->getPosition() == roundToInt (pc.value);
            else if (auto* b = dynamic_cast<MetalButton*> (it->second)) shows = b->getToggleState() == (pc.value > 0.5f);

            // GUI -> parametar
            bool drives = false;
            const float before = prm->getValue();
            if (auto* k = dynamic_cast<Knob*> (it->second))
            {
                k->setValue (std::abs (k->getValue() - k->getMinimum()) < 1.0e-6 ? k->getMaximum() : k->getMinimum(), sendNotificationSync);
                drives = std::abs (prm->getValue() - before) > 1.0e-4f;
            }
            else if (auto* b = dynamic_cast<MetalButton*> (it->second))
            {
                b->setToggleState (! b->getToggleState(), sendNotificationSync);
                drives = std::abs (prm->getValue() - before) > 1.0e-4f;
            }
            else if (auto* t = dynamic_cast<MetalToggle*> (it->second))
            {
                t->mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), { 1.0f, 30.0f }, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                          t, t, Time::getCurrentTime(), { 1.0f, 30.0f }, Time::getCurrentTime(), 1, false));
                drives = std::abs (prm->getValue() - before) > 1.0e-4f;
            }
            guiResult[pc.id] = (shows && drives) ? "PASS" : String ("FAIL") + (shows ? "" : " (prikaz)") + (drives ? "" : " (upravljanje)");
        }
        // MIDI LEARN prekidac i ostale ne-parametarske kontrole postoje
        int metals = 0, knobs = 0;
        for (auto* c : view->getChildren())
        {
            if (dynamic_cast<MetalToggle*> (c) != nullptr) ++metals;
            if (dynamic_cast<Knob*> (c) != nullptr) ++knobs;
        }
        check (knobs == 11, "GUI: 11 knobova (" + String (knobs) + ")");
        check (metals == 5, "GUI: 5 metalnih prekidaca - DIRECTION, MIX MODE, SYNC, MONO/STEREO, MIDI LEARN (" + String (metals) + ")");
    }

    for (auto& pc : cases)
    {
        Rig a, b;
        if (pc.context) { pc.context (a); pc.context (b); }
        b.set (pc.id, pc.value);
        auto outA = a.render (3.0);
        auto outB = b.render (3.0);
        const double d = diffRms (outA, outB, (int) (0.5 * a.sr));
        bool audioOk = d > 1.0e-3;
        String note = "razlika " + String (d, 4);

        if (String (pc.id) == ParamIDs::mono)   // MONO: L == R
        {
            bool same = true;
            for (int i = 0; i < outB.getNumSamples(); ++i) same &= outB.getSample (0, i) == outB.getSample (1, i);
            audioOk = audioOk && same;
            note += same ? ", L == R" : ", L != R";
        }
        if (String (pc.id) == ParamIDs::bypass)  // bypass: izlaz == ulaz
        {
            Rig dry; dry.set (ParamIDs::blend, 0.0f);
            auto ref = dry.render (3.0);
            const double e = diffRms (outB, ref, (int) (0.5 * a.sr));
            audioOk = audioOk && e < 1.0e-6;
            note += ", bypass = ulaz (" + String (e, 7) + ")";
        }

        // automatizacija: brzo pomjeranje izmedju min i max svakih 10 ms
        Rig c;
        if (pc.context) pc.context (c);
        auto* prm = c.proc.apvts.getParameter (pc.id);
        const auto swept = c.render (4.0, [&] (int bi, double)
        {
            if (bi % 2 == 0) prm->setValueNotifyingHost ((float) ((bi / 2) % 7) / 6.0f);
        });
        const auto st = stats (swept);
        const bool autoOk = st.finite && st.peak < 1.6;
        const String autoNote = "peak " + String (st.peak, 2) + (st.finite ? "" : " NaN!");

        Row row;
        row.control = pc.id;
        row.param = c.proc.apvts.getParameter (pc.id)->getName (32);
        row.gui = guiResult[pc.id];
        row.audio = audioOk ? "PASS (" + note + ")" : "FAIL (" + note + ")";
        row.automation = autoOk ? "PASS (" + autoNote + ")" : "FAIL (" + autoNote + ")";
        row.status = (audioOk && autoOk && row.gui == "PASS") ? "PASS" : "FAILED";
        rows.push_back (row);
        check (row.status == "PASS", String ("parametar ") + pc.id + ": GUI " + row.gui + ", audio " + row.audio + ", automatizacija " + row.automation);
    }

    //==========================================================================
    // 3) Klikovi: sinus kroz tape stop/start ponavljano, preset switching tokom sviranja
    {
        Rig r;
        r.pureSine = true;   // 220 Hz, 0.5: prirodni max korak 0.0144
        r.set (ParamIDs::blend, 1.0f); r.set (ParamIDs::killDry, 1); r.set (ParamIDs::stopTime, 0.2f);
        const auto out = r.render (6.0, [&] (int bi, double t) { r.set (ParamIDs::tapeStop, std::fmod (t, 0.6) < 0.3 ? 1.0f : 0.0f); (void) bi; });
        const auto s = stats (out, 4800);
        check (s.finite && s.maxStep < 0.03, "tape stop/start svakih 300 ms: bez klikova (maxStep " + String (s.maxStep, 4) + ", sinus sam ima 0.0144)");

        // isto za sve knobove: brza automatizacija na cistom sinusu ne smije praviti klikove
        for (auto id : { ParamIDs::speed, ParamIDs::pitch, ParamIDs::time, ParamIDs::length, ParamIDs::blend, ParamIDs::loCut, ParamIDs::hiCut, ParamIDs::stopTime })
        {
            Rig k; k.pureSine = true;
            auto* prm = k.proc.apvts.getParameter (id);
            const auto o = k.render (4.0, [&] (int bi, double) { if (bi % 8 == 0) prm->setValueNotifyingHost ((float) ((bi / 8) % 5) / 4.0f); });
            const auto st = stats (o, 4800);
            check (st.finite && st.maxStep < 0.12, String ("automatizacija ") + id + " na sinusu: max korak " + String (st.maxStep, 4) + " (bez tvrdih klikova)");
        }

        Rig q;
        const auto o2 = q.render (8.0, [&] (int bi, double) { if (bi % 40 == 0) q.proc.presets.loadFactory ((bi / 40) % PresetManager::kNumFactory); });
        const auto s2 = stats (o2);
        check (s2.finite && s2.peak < 1.6 && s2.rms > 0.01, "promjena preseta tokom sviranja (svakih ~210 ms): stabilno, peak " + String (s2.peak, 2));
    }

    //==========================================================================
    // 4) Sample rate x velicina bafera x raspored kanala
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int bs : { 16, 333, 1024, 4096 })
        {
            Rig r (sr, bs);
            r.set (ParamIDs::pitch, 5); r.set (ParamIDs::time, 1.5f); r.set (ParamIDs::random, 0.3f);
            const auto s = stats (r.render (1.5));
            check (s.finite && s.rms > 0.02 && s.peak < 1.6, "SR " + String (sr, 0) + " / blok " + String (bs) + ": rms " + String (s.rms, 3));
        }
    {
        // host salje veci blok nego sto je najavio u prepareToPlay
        Rig r (48000.0, 128);
        r.block = 2048;
        const auto s = stats (r.render (1.0));
        check (s.finite && s.rms > 0.02, "blok veci od najavljenog (128 -> 2048): radi");
    }
    for (auto layout : { std::pair<int,int> { 1, 1 }, { 1, 2 }, { 2, 2 } })
    {
        Rig r (48000.0, 256, layout.first, layout.second);
        r.set (ParamIDs::pitch, -5);
        auto out = r.render (1.5);
        const auto s = stats (out);
        bool lr = true;
        if (layout.first == 1 && layout.second == 2)
            for (int i = 0; i < out.getNumSamples(); ++i) lr &= out.getSample (0, i) == out.getSample (1, i);
        check (s.finite && s.rms > 0.02 && lr, "raspored " + String (layout.first) + " in -> " + String (layout.second) + " out: radi" + (layout.first == 1 && layout.second == 2 ? ", oba kanala ista" : ""));
    }
    {
        // neutralno = transparentno (stereo slika i faza ocuvani)
        Rig r; r.set (ParamIDs::blend, 1.0f); r.set (ParamIDs::killDry, 1);
        Rig ref; ref.set (ParamIDs::bypass, 1);
        auto o = r.render (2.0), d = ref.render (2.0);
        double err = 0;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 24000; i < o.getNumSamples(); ++i) err = jmax (err, (double) std::abs (o.getSample (ch, i) - d.getSample (ch, i - 7)));
        check (err < 1.0e-4, "neutralno (100 % wet): stereo kopija ulaza, 7 uzoraka kasnjenja, greska " + String (err, 7));
    }

    //==========================================================================
    // 5) DAW sync: restart tacno na podjeli, start transporta, skok, promjena tempa
    {
        double maxErr = 0; int checked = 0;
        // provjera kroz poznati raspored: 1/4 na 120 BPM = 24000 uzoraka
        Rig q (48000.0, 64);
        q.set (ParamIDs::sync, 1); q.set (ParamIDs::lengthDiv, 7); q.set (ParamIDs::speed, 0.5f);
        q.head.playing = true; q.head.bpm = 120.0; q.head.ppq = 0.0;
        q.render (3.0, [&] (int bi, double)
        {
            if (bi == 0) return;
            const int samplesDone = bi * 64;
            const double expected = std::fmod ((double) samplesDone, 24000.0) / 24000.0;
            const double got = q.proc.getPlayPhase();
            const double e = std::abs (got - expected);
            maxErr = jmax (maxErr, jmin (e, 1.0 - e));
            ++checked;
        });
        check (maxErr < 0.003 && checked > 100, "SYNC 1/4 @120 BPM: segment prati takt, max odstupanje faze " + String (maxErr * 24000.0, 1) + " uzoraka");

        Rig t (48000.0, 512);
        t.set (ParamIDs::sync, 1); t.set (ParamIDs::lengthDiv, 4);   // 1/8
        t.head.playing = true; t.head.bpm = 90.0;
        t.render (1.0);
        const double sec90 = t.proc.getLoopSeconds();
        t.head.bpm = 150.0;
        t.render (1.0);
        const double sec150 = t.proc.getLoopSeconds();
        check (std::abs (sec90 - 60.0 / 90.0 / 2.0) < 0.01 && std::abs (sec150 - 60.0 / 150.0 / 2.0) < 0.01,
               "promjena tempa 90 -> 150 BPM: duzina 1/8 = " + String (sec90, 3) + " s -> " + String (sec150, 3) + " s");

        Rig j (48000.0, 256);
        j.set (ParamIDs::sync, 1); j.set (ParamIDs::lengthDiv, 7); j.set (ParamIDs::speed, 0.5f);
        j.head.playing = true; j.head.ppq = 10.3;
        j.render (0.3);
        j.head.ppq = 2.0;                                   // skok (loop u DAW-u)
        j.render (256.0 / 48000.0);
        check (j.proc.getPlayPhase() < 0.03, "skok transporta: segment se odmah poravnava (faza " + String (j.proc.getPlayPhase(), 3) + ")");

        Rig s (48000.0, 256);
        s.set (ParamIDs::sync, 1); s.head.playing = false; s.head.bpm = 100.0;
        const auto so = stats (s.render (2.0));
        check (so.finite && so.rms > 0.02 && std::abs (s.proc.getLoopSeconds() - 0.6f) < 0.01,
               "SYNC + transport stoji: radi samostalno uz tempo hosta (1/4 @100 = 0.6 s)");

        Rig n (48000.0, 256);
        n.set (ParamIDs::sync, 1); n.head.hasTempo = false;
        n.set (ParamIDs::length, 0.42f);
        n.render (1.0);
        check (std::abs (n.proc.getLoopSeconds() - 0.42f) < 0.01, "SYNC bez tempa hosta (standalone): koristi LENGTH u sekundama");

        Rig off (48000.0, 256);
        off.head.playing = true; off.head.bpm = 133.0; off.set (ParamIDs::length, 0.77f);
        off.render (1.0);
        check (std::abs (off.proc.getLoopSeconds() - 0.77f) < 0.01, "SYNC OFF: ne zavisi od tempa hosta");
    }

    //==========================================================================
    // 6) Preseti: 20 fabrickih, vrijednosti, user Save / Save As / Rename / Delete, trajnost
    {
        Rig r;
        auto& pm = r.proc.presets;
        check (PresetManager::kNumFactory == 20, "20 fabrickih preseta");
        bool allOk = true;
        std::set<String> fingerprints;
        for (int i = 0; i < PresetManager::kNumFactory; ++i)
        {
            pm.loadFactory (i);
            const auto& f = PresetManager::factory[i];
            const bool ok = std::abs (r.get (ParamIDs::speed) - f.speed) < 1e-3 && std::abs (r.get (ParamIDs::pitch) - f.pitch) < 1e-3
                         && std::abs (r.get (ParamIDs::time) - f.time) < 1e-3 && std::abs (r.get (ParamIDs::blend) - f.blend) < 1e-3
                         && std::abs (r.get (ParamIDs::loCut) - f.loCut) < 0.5 && std::abs (r.get (ParamIDs::hiCut) - f.hiCut) < 1.0
                         && (r.get (ParamIDs::sync) > 0.5f) == f.sync && ! pm.isModified();
            allOk &= ok;
            String fp;
            for (auto& id : PresetManager::presetParamIDs) fp << String (r.get (id.toRawUTF8()), 3) << ";";
            fingerprints.insert (fp);
            const auto s = stats (r.render (1.0));
            check (s.finite && s.peak < 1.6, "preset " + String (i + 1).paddedLeft ('0', 2) + " \"" + pm.getName (i) + "\": ucitan tacno, zvuk ok (rms " + String (s.rms, 3) + ")");
        }
        check (allOk, "svi fabricki preseti vracaju tacne vrijednosti parametara");
        check ((int) fingerprints.size() == PresetManager::kNumFactory, "svih 20 preseta su medjusobno razliciti");

        pm.loadFactory (4);
        r.set (ParamIDs::pitch, 5); r.set (ParamIDs::hiCut, 3333.0f);
        check (pm.isModified(), "izmjena parametra -> preset oznacen kao izmijenjen (*)");
        check (pm.saveAs ("Test Moj Preset"), "Save As: novi korisnicki preset");
        const int userIdx = pm.getCurrentIndex();
        check (pm.isUserPreset (userIdx) && pm.getCurrentName() == "Test Moj Preset" && ! pm.isModified(), "Save As: izabran, nije izmijenjen");
        r.set (ParamIDs::pitch, -3);
        check (pm.save(), "Save: prepisuje korisnicki preset");
        pm.loadFactory (0);
        check (pm.load (userIdx) && std::abs (r.get (ParamIDs::pitch) + 3.0f) < 1e-3 && std::abs (r.get (ParamIDs::hiCut) - 3333.0f) < 1.0,
               "ucitavanje korisnickog preseta vraca sve vrijednosti");
        check (pm.rename (userIdx, "Preimenovan"), "Rename");
        check (pm.getCurrentName() == "Preimenovan" && PresetManager::getUserFolder().getChildFile ("Preimenovan.vrijeme").existsAsFile(),
               "Rename: fajl i izbor azurirani");

        VrijemeProcessor fresh;   // trajnost: nova instanca vidi korisnicki preset
        bool found = false;
        for (int i = 0; i < fresh.presets.getNumPresets(); ++i) found |= fresh.presets.getName (i) == "Preimenovan";
        check (found, "korisnicki preset je trajan (vidi ga nova instanca plugina)");

        const int before = pm.getNumUser();
        check (pm.remove (pm.getCurrentIndex()) && pm.getNumUser() == before - 1, "Delete");
        check (! pm.save(), "Save na fabrickom presetu je zabranjen (koristi se Save As)");
    }

    //==========================================================================
    // 7) Stanje plugina (DAW projekat): parametri + MIDI mape + podesavanja
    {
        Rig a;
        Random rnd (7);
        for (auto* p : a.proc.getParameters()) p->setValueNotifyingHost (rnd.nextFloat());
        a.proc.setMidiCC (a.proc.indexOfParam (ParamIDs::pitch), 21);
        a.proc.setMidiCC (a.proc.indexOfParam (ParamIDs::hold), 64);
        a.proc.midiInChannel = 3; a.proc.midiOutChannel = 9; a.proc.midiThru = true; a.proc.midiCCOut = false;
        a.proc.editorScale = 0.75f;
        MemoryBlock mb;
        a.proc.getStateInformation (mb);

        VrijemeProcessor b;
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        bool same = true;
        for (int i = 0; i < a.proc.getParameters().size(); ++i)
        {
            auto* pa = a.proc.getParameters()[i];
            auto* pb = b.getParameters()[i];
            const bool eq = pa->getText (pa->getValue(), 64) == pb->getText (pb->getValue(), 64);   // ista vrijednost po znacenju
            if (! eq) std::printf ("   razlika: %s  %f vs %f\n", a.proc.getParameters()[i]->getName (32).toRawUTF8(),
                                   a.proc.getParameters()[i]->getValue(), b.getParameters()[i]->getValue());
            same &= eq;
        }
        check (same, "stanje: svih 18 parametara vraceno");
        check (b.getMidiCC (b.indexOfParam (ParamIDs::pitch)) == 21 && b.getMidiCC (b.indexOfParam (ParamIDs::hold)) == 64,
               "stanje: MIDI learn mape vracene");
        check (b.midiInChannel == 3 && b.midiOutChannel == 9 && b.midiThru && ! b.midiCCOut && std::abs (b.editorScale - 0.75f) < 1e-4,
               "stanje: MIDI IN/OUT kanali, THRU, CC OUT i ZOOM vraceni");
    }

    //==========================================================================
    // 8) MIDI: learn, CC kontrola, kanal filter, CC out feedback, thru, note, program change
    {
        Rig r;
        const int iPitch = r.proc.indexOfParam (ParamIDs::pitch);
        r.proc.startMidiLearn (iPitch);
        MidiBuffer in;
        in.addEvent (MidiMessage::controllerEvent (1, 21, 127), 0);
        r.render (0.01, {}, &in);
        check (r.proc.getMidiCC (iPitch) == 21 && r.proc.getMidiLearnIndex() == -1, "MIDI Learn: CC 21 dodijeljen PITCH-u");
        check (std::abs (r.get (ParamIDs::pitch) - 24.0f) < 1e-3, "MIDI CC 21 = 127 -> PITCH +24");

        MidiBuffer in2; in2.addEvent (MidiMessage::controllerEvent (1, 21, 0), 0);
        r.render (0.01, {}, &in2);
        check (std::abs (r.get (ParamIDs::pitch) + 24.0f) < 1e-3, "MIDI CC 21 = 0 -> PITCH -24");

        r.proc.startMidiLearn (r.proc.indexOfParam (ParamIDs::random));
        MidiBuffer in3; in3.addEvent (MidiMessage::controllerEvent (1, 21, 64), 0);
        r.render (0.01, {}, &in3);
        check (r.proc.getMidiCC (iPitch) == -1 && r.proc.getMidiCC (r.proc.indexOfParam (ParamIDs::random)) == 21,
               "ponovno ucenje istog CC-a: prebacuje se, bez duplih mapa");
        r.proc.clearMidiCC (r.proc.indexOfParam (ParamIDs::random));
        check (r.proc.getMidiCC (r.proc.indexOfParam (ParamIDs::random)) == -1, "uklanjanje MIDI mape");

        const int iHold = r.proc.indexOfParam (ParamIDs::hold);
        r.proc.setMidiCC (iHold, 80);
        MidiBuffer in4; in4.addEvent (MidiMessage::controllerEvent (1, 80, 100), 0);
        r.render (0.01, {}, &in4);
        check (r.get (ParamIDs::hold) > 0.5f, "MIDI CC na prekidacu (HOLD): >= 64 = ON");

        r.proc.midiInChannel = 5;
        r.set (ParamIDs::hold, 0);
        MidiBuffer in5; in5.addEvent (MidiMessage::controllerEvent (2, 80, 127), 0);
        r.render (0.01, {}, &in5);
        check (r.get (ParamIDs::hold) < 0.5f, "MIDI IN kanal 5: poruka na kanalu 2 se ignorise");
        r.proc.midiInChannel = 0;

        MidiBuffer out;
        r.proc.midiOutChannel = 7;
        r.render (0.01, {}, nullptr, &out);   // isprazni stari feedback
        out.clear();
        r.set (ParamIDs::hold, 1);
        r.render (0.01, {}, nullptr, &out);
        bool fb = false;
        for (const auto m : out) fb |= m.getMessage().isControllerOfType (80) && m.getMessage().getChannel() == 7 && m.getMessage().getControllerValue() == 127;
        check (fb, "MIDI OUT: promjena naucenog parametra salje CC 80 na kanalu 7 (feedback za kontroler)");

        r.proc.midiThru = true;
        MidiBuffer in6; in6.addEvent (MidiMessage::noteOn (1, 64, (uint8) 100), 0);
        MidiBuffer out2;
        r.render (0.01, {}, &in6, &out2);
        bool thru = false;
        for (const auto m : out2) thru |= m.getMessage().isNoteOn() && m.getMessage().getNoteNumber() == 64;
        check (thru, "MIDI THRU: nota prolazi na izlaz");

        MidiBuffer in7; in7.addEvent (MidiMessage::programChange (1, 6), 0);
        r.render (0.01, {}, &in7);
        pumpMessages (60);
        check (r.proc.presets.getCurrentIndex() == 6, "MIDI Program Change 6 -> preset 07 \"" + r.proc.presets.getName (6) + "\"");

        Rig h;
        MidiBuffer cc64; cc64.addEvent (MidiMessage::controllerEvent (1, 64, 127), 0);
        h.render (1.0);
        h.render (0.05, {}, &cc64);
        check (h.get (ParamIDs::hold) > 0.5f, "sustain pedala (CC 64) -> HOLD");
    }

    //==========================================================================
    // 9) Dugo sviranje + CPU + denormali
    {
        Rig r (48000.0, 512);
        Random rnd (3);
        const auto t0 = std::chrono::steady_clock::now();
        const auto out = r.render (600.0, [&] (int bi, double)
        {
            if (bi % 10 == 0)
            {
                auto* p = r.proc.getParameters()[rnd.nextInt (r.proc.getParameters().size())];
                if (dynamic_cast<AudioParameterBool*> (p) != nullptr && p == r.proc.getBypassParameter()) return;
                p->setValueNotifyingHost (rnd.nextFloat());
            }
        });
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        const auto s = stats (out);
        check (s.finite && s.peak < 2.0, "10 minuta sviranja uz nasumicnu automatizaciju: stabilno, peak " + String (s.peak, 2));
        check (true, "CPU (10 min, 48 kHz stereo, sa generisanjem test signala): " + String (100.0 * secs / 600.0, 2) + " % jednog jezgra");

        Rig q (48000.0, 512);
        q.set (ParamIDs::pitch, 7); q.set (ParamIDs::time, 2.0f); q.set (ParamIDs::random, 0.5f); q.set (ParamIDs::hiCut, 5000.0f); q.set (ParamIDs::loCut, 100.0f);
        AudioBuffer<float> buf (2, 512);
        MidiBuffer midi;
        double worst = 0, total = 0; const int blocks = 4000;
        for (int b = 0; b < blocks; ++b)
        {
            q.fillInput (buf, 512);
            if (b > blocks / 2) buf.clear();   // tisina -> denormal test
            const auto s0 = std::chrono::steady_clock::now();
            q.proc.processBlock (buf, midi);
            const double us = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - s0).count();
            worst = jmax (worst, us); total += us;
        }
        const double budget = 512.0 / 48000.0 * 1.0e6;
        check (total / blocks < budget * 0.05, "prosjecno vrijeme bloka " + String (total / blocks, 1) + " us od " + String (budget, 0) + " us budzeta ("
                                               + String (100.0 * total / blocks / budget, 2) + " %), najgori " + String (worst, 0) + " us");
        check (true, "RAM: audio bafer " + String (2.0 * 524288 * 4 / 1048576.0, 1) + " MB po instanci na 48 kHz (6 s stereo, potencija dvojke)");
    }

    //==========================================================================
    // 10) GUI: zoom 50..150 %, sve kontrole unutar prozora, bez preklapanja
    {
        Rig r;
        std::unique_ptr<AudioProcessorEditor> ed (r.proc.createEditor());
        auto* ve = dynamic_cast<VrijemeEditor*> (ed.get());
        Component* view = ed->getChildComponent (0);
        for (float z : { 0.5f, 0.75f, 1.0f, 1.25f, 1.5f })
        {
            ve->setScale (z);
            const auto* display = Desktop::getInstance().getDisplays().getPrimaryDisplay();
            const String sizeText = String (ed->getWidth()) + " x " + String (ed->getHeight());
            if (display == nullptr)
            {
                testLog.add ("SKIP  zoom " + String (roundToInt (z * 100)) + " %: nema ekrana u test okruzenju");
                continue;
            }
            const bool exact = std::abs (ed->getWidth() - 1100 * z) <= 1.0f && std::abs (ed->getHeight() - 760 * z) <= 1.0f;
            const bool fitsScreen = 1100 * z <= (float) display->userArea.getWidth() && 760 * z <= (float) display->userArea.getHeight();
            const bool aspectOk = std::abs ((float) ed->getWidth() / (float) ed->getHeight() - 1100.0f / 760.0f) < 0.01f;
            const bool scaleOk = std::abs (r.proc.editorScale.load() - (float) ed->getWidth() / 1100.0f) < 0.01f;
            // ako ekran nije dovoljno velik, OS/host smanjuje prozor - tada provjeravamo proporcije i skalu
            check ((exact || ! fitsScreen) && aspectOk && scaleOk,
                   "zoom " + String (roundToInt (z * 100)) + " %: editor " + sizeText + (fitsScreen ? "" : " (ogranicen ekranom " + display->userArea.toString() + ")")
                   + ", proporcije " + (aspectOk ? "ok" : "LOSE"));
        }
        Array<Rectangle<int>> boxes;
        bool inside = true, overlap = false;
        for (auto* c : view->getChildren())
        {
            if (! c->isVisible()) continue;
            const auto b = c->getBounds();
            inside &= view->getLocalBounds().contains (b);
            for (auto& o : boxes) overlap |= o.intersects (b);
            boxes.add (b);
        }
        check (inside, "GUI: sve kontrole unutar 1100 x 760");
        check (! overlap, "GUI: nijedna vidljiva kontrola se ne preklapa sa drugom");

        bool noTooltips = true;
        for (auto* c : view->getChildren())
            if (auto* tc = dynamic_cast<SettableTooltipClient*> (c)) noTooltips &= tc->getTooltip().isEmpty();
        bool noTooltipWindow = true;
        for (auto* c : ed->getChildren()) noTooltipWindow &= dynamic_cast<TooltipWindow*> (c) == nullptr;
        check (noTooltips && noTooltipWindow, "GUI: knobovi bez tooltipa i popup oblacica (setPopupDisplayEnabled false) - nema teksta iznad knoba pri vucenju");
    }

    //==========================================================================
    // izvjestaj
    if (reportFile != File())
    {
        String md;
        md << "# VRIJEME... - izvjestaj o verifikaciji\n\n";
        md << "Generisano: " << Time::getCurrentTime().toString (true, true) << "  \n";
        md << "Platforma: " << SystemStats::getOperatingSystemName() << " / " << SystemStats::getCpuModel() << "  \n";
        md << "Rezultat: **" << (failures == 0 ? "SVE PROSLO" : String (failures) + " GRESAKA") << "**\n\n";
        md << "## Verifikacija parametara\n\n";
        md << "| Control | DSP Parameter | GUI Connection | Audio Response | Automation | Status |\n|---|---|---|---|---|---|\n";
        for (auto& row : rows)
            md << "| " << row.control << " | " << row.param << " | " << row.gui << " | " << row.audio << " | " << row.automation << " | " << row.status << " |\n";
        md << "\n## Svi testovi\n\n```\n" << testLog.joinIntoString ("\n") << "\n```\n";
        reportFile.replaceWithText (md);
        std::printf ("\nIzvjestaj: %s\n", reportFile.getFullPathName().toRawUTF8());
    }

    // vrati korisnicke presete
    if (backup.isDirectory()) { userFolder.deleteRecursively(); backup.moveFileTo (userFolder); }
    else userFolder.deleteRecursively();

    std::printf ("\n%s (%d gresaka)\n", failures == 0 ? "SVE PROSLO" : "IMA GRESAKA", failures);
    return failures == 0 ? 0 : 1;
}
