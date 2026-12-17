#include "PresetManager.h"
#include "PluginProcessor.h"

/*  Fabricki preseti.
    Podjele (lengthDiv / stopDiv): 0=1/32 1=1/16T 2=1/16 3=1/8T 4=1/8 5=1/8D 6=1/4T 7=1/4 8=1/4D 9=1/2 10=1/2D 11=1 BAR 12=2 BARS
    TAPE STOP preseti: pritisni STOP (ili MIDI) da traka uspori do stopa, pusti da ponovo krene.        */
const PresetManager::Factory PresetManager::factory[kNumFactory] =
{
    //  naziv                    speed  pitch  time  length rand  blend dir kill  stopT  loCut   hiCut   sync lenD stopD
    { "Init",                     1.00f,   0.f, 1.00f, 1.00f, 0.00f, 0.50f, 0, false, 0.80f,   20.f, 20000.f, false, 7,  9 },
    { "Tape Stop - Slow",         1.00f,   0.f, 1.00f, 4.70f, 0.00f, 1.00f, 0, true,  2.50f,   20.f, 20000.f, false, 7,  9 },
    { "Tape Stop - 1/2 Sync",     1.00f,   0.f, 1.00f, 4.70f, 0.00f, 1.00f, 0, true,  0.80f,   20.f, 20000.f, true,  11, 9 },
    { "Tape Stop - Quick Brake",  1.00f,   0.f, 1.00f, 4.70f, 0.00f, 1.00f, 0, true,  0.25f,   40.f, 16000.f, false, 7,  4 },
    { "Reverse Swell",           -1.00f,   0.f, 1.00f, 1.20f, 0.00f, 0.60f, 0, false, 0.80f,   20.f,  9000.f, false, 7,  9 },
    { "Reverse Octave Down",     -1.00f, -12.f, 1.00f, 1.50f, 0.00f, 0.65f, 0, false, 0.80f,  120.f, 12000.f, false, 7,  9 },
    { "Reverse Slices 1/8",      -1.00f,   0.f, 1.00f, 0.50f, 0.00f, 0.70f, 0, false, 0.80f,   20.f, 20000.f, true,  4,  9 },
    { "Half-Speed Echo",          0.50f,   0.f, 1.00f, 2.00f, 0.00f, 0.55f, 0, false, 0.80f,   20.f,  6000.f, false, 7,  9 },
    { "Octave Up Shimmer",        1.00f,  12.f, 1.00f, 0.50f, 0.00f, 0.45f, 0, false, 0.80f,  300.f, 20000.f, false, 7,  9 },
    { "Sub Octave",               1.00f, -12.f, 1.00f, 1.00f, 0.00f, 0.50f, 0, false, 0.80f,   20.f,  4000.f, false, 7,  9 },
    { "Fifth Harmony",            1.00f,   7.f, 1.00f, 0.70f, 0.00f, 0.40f, 0, false, 0.80f,   80.f, 20000.f, false, 7,  9 },
    { "Freeze Stretch 4:1",       1.00f,   0.f, 4.00f, 2.50f, 0.00f, 0.70f, 0, false, 0.80f,   20.f, 20000.f, false, 7,  9 },
    { "Time Compress",            1.00f,   0.f, 0.33f, 0.80f, 0.00f, 0.60f, 0, false, 0.80f,   20.f, 20000.f, false, 7,  9 },
    { "Glacial Pad",              0.50f,  12.f, 2.00f, 4.70f, 0.00f, 0.80f, 1, false, 0.80f,  150.f,  7000.f, false, 7,  9 },
    { "Pendulum 1/4",             1.00f,   0.f, 1.00f, 0.50f, 0.00f, 0.60f, 1, false, 0.80f,   20.f, 20000.f, true,  7,  9 },
    { "Stutter 1/16",             1.00f,   0.f, 1.00f, 0.25f, 0.35f, 0.70f, 0, false, 0.80f,   20.f, 20000.f, true,  2,  9 },
    { "CD Skip",                  1.00f,   0.f, 1.00f, 0.60f, 0.35f, 0.60f, 0, false, 0.80f,   20.f, 20000.f, false, 7,  9 },
    { "Glitch Machine",           1.00f,   0.f, 1.00f, 0.25f, 0.70f, 0.75f, 0, false, 0.80f,   60.f, 20000.f, true,  2,  9 },
    { "Dusty Reverse Tape",      -0.50f,   0.f, 1.00f, 2.00f, 0.10f, 0.60f, 0, false, 0.80f,  250.f,  3500.f, false, 7,  9 },
    { "Ghost",                   -0.50f, -12.f, 3.00f, 4.70f, 0.15f, 1.00f, 0, true,  0.80f,   20.f,  5000.f, false, 7,  9 },
};

const juce::StringArray PresetManager::presetParamIDs
{
    ParamIDs::speed, ParamIDs::pitch, ParamIDs::time, ParamIDs::length, ParamIDs::random,
    ParamIDs::blend, ParamIDs::direction, ParamIDs::killDry, ParamIDs::stopTime, ParamIDs::loCut,
    ParamIDs::hiCut, ParamIDs::sync, ParamIDs::lengthDiv, ParamIDs::stopDiv
};

static const char* kExt = ".vrijeme";

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    refreshUserList();
    snapshot();
}

juce::File PresetManager::getUserFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("fiftyONE3").getChildFile ("VRIJEME").getChildFile ("Presets");
}

juce::File PresetManager::fileFor (const juce::String& name) const
{
    return getUserFolder().getChildFile (juce::File::createLegalFileName (name.trim()) + kExt);
}

bool PresetManager::userPresetExists (const juce::String& name) const
{
    return fileFor (name).existsAsFile();
}

void PresetManager::refreshUserList()
{
    const auto currentName = getCurrentName();
    userFiles.clear();

    auto dir = getUserFolder();
    if (dir.isDirectory())
    {
        userFiles = dir.findChildFiles (juce::File::findFiles, false, juce::String ("*") + kExt);
        std::sort (userFiles.begin(), userFiles.end(), [] (const juce::File& a, const juce::File& b)
        {
            return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0;
        });
    }

    restoreByName (currentName);
    ++version;
}

juce::String PresetManager::getName (int index) const
{
    if (juce::isPositiveAndBelow (index, kNumFactory))
        return juce::String::fromUTF8 (factory[index].name);
    if (isUserPreset (index))
        return userFiles[index - kNumFactory].getFileNameWithoutExtension();
    return {};
}

void PresetManager::setParam (const juce::String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        const float norm = p->convertTo0to1 (value);
        if (std::abs (p->getValue() - norm) > 1.0e-6f)
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (norm);
            p->endChangeGesture();
        }
    }
}

void PresetManager::snapshot()
{
    loadedValues.clear();
    for (const auto& id : presetParamIDs)
        if (auto* p = apvts.getParameter (id))
            loadedValues.push_back (p->getValue());
}

bool PresetManager::isModified() const
{
    size_t i = 0;
    for (const auto& id : presetParamIDs)
        if (auto* p = apvts.getParameter (id))
        {
            if (i >= loadedValues.size() || std::abs (p->getValue() - loadedValues[i]) > 1.0e-4f)
                return true;
            ++i;
        }
    return false;
}

void PresetManager::loadFactory (int index)
{
    if (! juce::isPositiveAndBelow (index, kNumFactory)) return;
    const auto& f = factory[index];
    setParam (ParamIDs::speed,     f.speed);
    setParam (ParamIDs::pitch,     f.pitch);
    setParam (ParamIDs::time,      f.time);
    setParam (ParamIDs::length,    f.length);
    setParam (ParamIDs::random,    f.random);
    setParam (ParamIDs::blend,     f.blend);
    setParam (ParamIDs::direction, (float) f.direction);
    setParam (ParamIDs::killDry,   f.killDry ? 1.0f : 0.0f);
    setParam (ParamIDs::stopTime,  f.stopTime);
    setParam (ParamIDs::loCut,     f.loCut);
    setParam (ParamIDs::hiCut,     f.hiCut);
    setParam (ParamIDs::sync,      f.sync ? 1.0f : 0.0f);
    setParam (ParamIDs::lengthDiv, (float) f.lengthDiv);
    setParam (ParamIDs::stopDiv,   (float) f.stopDiv);
    current = index;
    snapshot();
    ++version;
}

bool PresetManager::load (int index)
{
    if (index < kNumFactory) { loadFactory (index); return true; }
    if (! isUserPreset (index)) return false;

    auto xml = juce::XmlDocument::parse (userFiles[index - kNumFactory]);
    if (xml == nullptr || ! xml->hasTagName ("VRIJEME_PRESET")) return false;

    // parametri kojih nema u starijem fajlu dobijaju default vrijednost
    for (const auto& id : presetParamIDs)
        if (auto* p = apvts.getParameter (id))
            setParam (id, p->convertFrom0to1 (p->getDefaultValue()));

    for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
    {
        const auto id = e->getStringAttribute ("id");
        if (presetParamIDs.contains (id))
            setParam (id, (float) e->getDoubleAttribute ("value"));
    }
    current = index;
    snapshot();
    ++version;
    return true;
}

static bool writePresetFile (juce::AudioProcessorValueTreeState& apvts, const juce::File& file, const juce::String& name)
{
    if (! file.getParentDirectory().createDirectory()) return false;

    juce::XmlElement xml ("VRIJEME_PRESET");
    xml.setAttribute ("name", name);
    xml.setAttribute ("version", 2);
    for (const auto& id : PresetManager::presetParamIDs)
    {
        if (auto* p = apvts.getParameter (id))
        {
            auto* e = xml.createNewChildElement ("PARAM");
            e->setAttribute ("id", id);
            e->setAttribute ("value", (double) p->convertFrom0to1 (p->getValue()));
        }
    }
    return xml.writeTo (file);
}

void PresetManager::selectFile (const juce::File& f)
{
    for (int i = 0; i < userFiles.size(); ++i)
        if (userFiles[i] == f) current = kNumFactory + i;
}

bool PresetManager::save()
{
    const int idx = current.load();
    if (! isUserPreset (idx)) return false;
    const auto file = userFiles[idx - kNumFactory];
    if (! writePresetFile (apvts, file, file.getFileNameWithoutExtension())) return false;
    snapshot();
    ++version;
    return true;
}

bool PresetManager::saveAs (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;

    const auto file = fileFor (name);
    if (! writePresetFile (apvts, file, name)) return false;

    refreshUserList();
    selectFile (file);
    snapshot();
    ++version;
    return true;
}

bool PresetManager::rename (int index, const juce::String& rawName)
{
    if (! isUserPreset (index)) return false;
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;

    const auto src = userFiles[index - kNumFactory];
    const auto dst = fileFor (name);
    if (dst == src) return true;
    if (dst.exists() || ! src.moveFileTo (dst)) return false;

    if (auto xml = juce::XmlDocument::parse (dst))
    {
        xml->setAttribute ("name", name);
        xml->writeTo (dst);
    }

    const bool wasCurrent = current.load() == index;
    refreshUserList();
    if (wasCurrent) selectFile (dst);
    ++version;
    return true;
}

bool PresetManager::remove (int index)
{
    if (! isUserPreset (index)) return false;
    if (! userFiles[index - kNumFactory].deleteFile()) return false;
    current = 0;
    refreshUserList();
    current = juce::jmin (index, getNumPresets() - 1);
    ++version;
    return true;
}

void PresetManager::restoreByName (const juce::String& name)
{
    for (int i = 0; i < getNumPresets(); ++i)
        if (getName (i) == name) { current = i; snapshot(); ++version; return; }
}
