#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace bld
{

namespace
{
    juce::String pct (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
    juce::String swingText (float v, int) { return juce::String (juce::roundToInt (v)) + "%"; }

    juce::StringArray styleNames()
    {
        juce::StringArray a;
        for (auto& s : styles()) a.add (s.name);
        return a;
    }
    juce::StringArray scaleNames()
    {
        juce::StringArray a;
        for (auto& s : scales()) a.add (s.name);
        return a;
    }
    juce::StringArray demoNames()
    {
        juce::StringArray a;
        for (auto& d : demoProgressions()) a.add (d.name);
        return a;
    }
    juce::StringArray pitchNames()
    {
        juce::StringArray a;
        for (int i = 0; i < 12; ++i) a.add (pitchClassName (i));
        return a;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout BasslineProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return ParameterID { s, 1 }; };
    auto fAttr = [] (auto fn) { return AudioParameterFloatAttributes().withStringFromValueFunction (fn); };
    const Settings d;

    l.add (std::make_unique<AudioParameterBool> (id ("enabled"), "On", true));
    l.add (std::make_unique<AudioParameterChoice> (id ("style"), "Style", styleNames(), d.style));
    l.add (std::make_unique<AudioParameterChoice> (id ("octave"), "Octave", StringArray { "C0", "C1", "C2", "C3" }, d.octave));
    l.add (std::make_unique<AudioParameterFloat> (id ("octaveJumps"), "Octave Jumps", NormalisableRange<float> (0.0f, 1.0f), d.octaveJumps, fAttr (pct)));
    l.add (std::make_unique<AudioParameterFloat> (id ("rests"), "Rests", NormalisableRange<float> (0.0f, 1.0f), d.rests, fAttr (pct)));
    l.add (std::make_unique<AudioParameterFloat> (id ("variation"), "Variation", NormalisableRange<float> (0.0f, 1.0f), d.variation, fAttr (pct)));
    l.add (std::make_unique<AudioParameterFloat> (id ("gate"), "Gate", NormalisableRange<float> (0.1f, 1.0f), d.gate, fAttr (pct)));
    l.add (std::make_unique<AudioParameterFloat> (id ("swing"), "Swing", NormalisableRange<float> (50.0f, 75.0f), d.swing, fAttr (swingText)));
    l.add (std::make_unique<AudioParameterInt> (id ("velocity"), "Velocity", 1, 127, d.velocity));
    l.add (std::make_unique<AudioParameterInt> (id ("accent"), "Accent", 0, 60, d.accent));
    l.add (std::make_unique<AudioParameterInt> (id ("humanise"), "Humanise", 0, 30, d.humanise));
    l.add (std::make_unique<AudioParameterBool> (id ("glide"), "Glide", d.glide));
    l.add (std::make_unique<AudioParameterBool> (id ("hold"), "Hold", d.hold));
    l.add (std::make_unique<AudioParameterChoice> (id ("rootSource"), "Root From", StringArray { "Chord root", "Lowest note" }, d.rootSource));
    l.add (std::make_unique<AudioParameterChoice> (id ("scale"), "Scale Lock", scaleNames(), d.scale));
    l.add (std::make_unique<AudioParameterChoice> (id ("scaleRoot"), "Scale Root", pitchNames(), d.scaleRoot));
    l.add (std::make_unique<AudioParameterChoice> (id ("grid"), "Grid", StringArray { "1/8", "1/16" }, d.grid));
    l.add (std::make_unique<AudioParameterChoice> (id ("phrase"), "Phrase", StringArray { "1 bar", "2 bars", "4 bars", "8 bars" }, d.phrase));
    l.add (std::make_unique<AudioParameterInt> (id ("outChannel"), "Output Channel", 1, 16, d.outChannel));
    l.add (std::make_unique<AudioParameterBool> (id ("through"), "Chords Through", d.through));
    l.add (std::make_unique<AudioParameterChoice> (id ("demo"), "Demo Chords", demoNames(), 0));
    l.add (std::make_unique<AudioParameterBool> (id ("sync"), "Host Sync", true));
    l.add (std::make_unique<AudioParameterFloat> (id ("bpm"), "Internal BPM", NormalisableRange<float> (60.0f, 200.0f, 0.1f), d.internalBpm));
    l.add (std::make_unique<AudioParameterBool> (id ("preview"), "Preview Synth", false));
    l.add (std::make_unique<AudioParameterFloat> (id ("previewLevel"), "Preview Level", NormalisableRange<float> (0.0f, 1.0f), 0.7f, fAttr (pct)));
    return l;
}

juce::AudioProcessor::BusesProperties BasslineProcessor::makeBuses()
{
#if JucePlugin_IsMidiEffect
    return BusesProperties();
#else
    return BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true);
#endif
}

BasslineProcessor::BasslineProcessor()
    : AudioProcessor (makeBuses()),
      params (*this, nullptr, "BasslineDraftParams", createLayout())
{
    midiIn.reserve (2048);
    midiOut.reserve (4096);
    if (wrapperType == wrapperType_Standalone)
    {
        setParam ("preview", 1.0f);   // standalone: audible out of the box
        setParam ("demo", 1.0f);      // and playing something before a keyboard is connected
    }
}

bool BasslineProcessor::isMidiEffect() const
{
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

bool BasslineProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
#else
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
#endif
}

void BasslineProcessor::prepareToPlay (double sampleRate, int)
{
    const juce::SpinLock::ScopedLockType lock (engineLock);
    eng.setSettings (currentSettings());
    eng.prepare (sampleRate);
    preview.prepare (sampleRate);
}

void BasslineProcessor::setParam (const char* id, float plainValue)
{
    if (auto* prm = params.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
}

Settings BasslineProcessor::currentSettings() const
{
    Settings s;
    s.enabled = p ("enabled") > 0.5f;
    s.style = (int) p ("style");
    s.octave = (int) p ("octave");
    s.octaveJumps = p ("octaveJumps");
    s.rests = p ("rests");
    s.variation = p ("variation");
    s.gate = p ("gate");
    s.swing = p ("swing");
    s.velocity = (int) p ("velocity");
    s.accent = (int) p ("accent");
    s.humanise = (int) p ("humanise");
    s.glide = p ("glide") > 0.5f;
    s.hold = p ("hold") > 0.5f;
    s.rootSource = (int) p ("rootSource");
    s.scale = (int) p ("scale");
    s.scaleRoot = (int) p ("scaleRoot");
    s.grid = (int) p ("grid");
    s.phrase = (int) p ("phrase");
    s.outChannel = (int) p ("outChannel");
    s.through = p ("through") > 0.5f;
    s.demo = (int) p ("demo");
    s.syncToHost = p ("sync") > 0.5f;
    s.internalBpm = p ("bpm");
    s.seed = seed.load();
    return s;
}

void BasslineProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    TransportInfo tr;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            tr.hostPlaying = pos->getIsPlaying();
            if (auto ppq = pos->getPpqPosition()) tr.ppq = *ppq;
            else tr.hostPlaying = false;
            if (auto bpm = pos->getBpm()) tr.bpm = *bpm;
        }
    }
    if (wrapperType == wrapperType_Standalone) { tr.hostPlaying = false; tr.bpm = 0.0; }
    lastBpm = tr.bpm > 0.0 ? tr.bpm : (double) p ("bpm");

    midiIn.clear();
    juce::MidiBuffer passThroughLong;   // sysex and other long messages pass straight through
    for (const auto m : midi)
    {
        if (m.numBytes >= 1 && m.numBytes <= 3)
            midiIn.push_back ({ m.samplePosition, m.data[0],
                                (uint8_t) (m.numBytes > 1 ? m.data[1] : 0),
                                (uint8_t) (m.numBytes > 2 ? m.data[2] : 0) });
        else
            passThroughLong.addEvent (m.data, m.numBytes, m.samplePosition);
    }

    midiOut.clear();
    {
        const juce::SpinLock::ScopedLockType lock (engineLock);
        eng.setSettings (currentSettings());
        eng.process (midiIn, midiOut, n, tr);
    }

    midi.clear();
    midi.addEvents (passThroughLong, 0, n, 0);

    const bool usePreview = p ("preview") > 0.5f && buffer.getNumChannels() > 0;
    const float level = p ("previewLevel");
    const int bassChannel = (int) p ("outChannel") - 1;
    int rendered = 0;
    float* left = buffer.getNumChannels() > 0 ? buffer.getWritePointer (0) : nullptr;
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : left;
    int soundingNotes = 0;

    for (auto& e : midiOut)
    {
        const int type = e.status & 0xF0;
        const int len = juce::jlimit (1, 3, juce::MidiMessage::getMessageLengthFromFirstByte (e.status));
        const uint8_t bytes[3] = { e.status, e.data1, e.data2 };
        const int pos = juce::jlimit (0, juce::jmax (0, n - 1), e.sampleOffset);
        midi.addEvent (bytes, len, pos);

        const bool isBass = (e.status & 0x0F) == bassChannel;
        if (type == 0x90 && e.data2 > 0 && isBass) ++outputActivity;
        if (usePreview && isBass && (type == 0x90 || type == 0x80))
        {
            if (pos > rendered) { preview.render (left, right, rendered, pos - rendered, level); rendered = pos; }
            if (type == 0x90 && e.data2 > 0) { preview.noteOn (e.data1, e.data2, soundingNotes > 0); ++soundingNotes; }
            else { preview.noteOff (e.data1); soundingNotes = juce::jmax (0, soundingNotes - 1); }
        }
    }
    if (usePreview)
    {
        if (n > rendered) preview.render (left, right, rendered, n - rendered, level);
    }
    else
        preview.allOff();

    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, n);
}

// ---- presets ----------------------------------------------------------------------------------

void BasslineProcessor::loadPreset (const Preset& pr)
{
    const auto& s = pr.settings;
    setParam ("style", (float) s.style);
    setParam ("octave", (float) s.octave);
    setParam ("octaveJumps", s.octaveJumps);
    setParam ("rests", s.rests);
    setParam ("variation", s.variation);
    setParam ("gate", s.gate);
    setParam ("swing", s.swing);
    setParam ("velocity", (float) s.velocity);
    setParam ("accent", (float) s.accent);
    setParam ("humanise", (float) s.humanise);
    setParam ("glide", s.glide ? 1.0f : 0.0f);
    setParam ("hold", s.hold ? 1.0f : 0.0f);
    setParam ("rootSource", (float) s.rootSource);
    setParam ("scale", (float) s.scale);
    setParam ("scaleRoot", (float) s.scaleRoot);
    setParam ("grid", (float) s.grid);
    setParam ("phrase", (float) s.phrase);
    // Channel, sync, tempo, demo, through and preview are setup choices, not part of a sound.
    seed = s.seed;
    presetName = pr.name;
}

Preset BasslineProcessor::makePreset (const juce::String& name, const juce::String& category) const
{
    Preset pr;
    pr.name = name.toStdString();
    pr.category = category.toStdString();
    pr.settings = currentSettings();
    return pr;
}

void BasslineProcessor::newSeed()
{
    seed = (uint32_t) juce::Random::getSystemRandom().nextInt (1000000) + 1u;
}

int BasslineProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

void BasslineProcessor::setCurrentProgram (int index)
{
    if (juce::isPositiveAndBelow (index, (int) factoryPresets().size()))
    {
        currentProgram = index;
        loadPreset (factoryPresets()[(size_t) index]);
    }
}

const juce::String BasslineProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, (int) factoryPresets().size())
               ? juce::String (factoryPresets()[(size_t) index].name) : juce::String();
}

juce::File BasslineProcessor::userPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Bassline Draft").getChildFile ("Presets");
}

juce::Array<juce::File> BasslineProcessor::userPresetFiles() const
{
    auto files = userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.bdpreset");
    files.sort();
    return files;
}

bool BasslineProcessor::saveUserPreset (const juce::String& name)
{
    auto folder = userPresetFolder();
    if (! folder.createDirectory()) return false;
    const auto safe = juce::File::createLegalFileName (name.trim().isEmpty() ? "Untitled" : name.trim());
    presetName = safe;
    return folder.getChildFile (safe + ".bdpreset").replaceWithText (toText (makePreset (safe, "User")));
}

bool BasslineProcessor::loadPresetFile (const juce::File& f)
{
    Preset pr;
    if (! fromText (f.loadFileAsString().toStdString(), pr)) return false;
    if (pr.name.empty()) pr.name = f.getFileNameWithoutExtension().toStdString();
    loadPreset (pr);
    return true;
}

// ---- MIDI clip export -------------------------------------------------------------------------

juce::File BasslineProcessor::exportClip (int bars)
{
    std::vector<RecNote> clip;
    {
        const juce::SpinLock::ScopedLockType lock (engineLock);
        clip = eng.clipFromCapture (bars);
    }
    const auto s = currentSettings();
    if (clip.empty())
    {
        // Nothing has played yet: render over the held chord, the demo chords, or C minor.
        std::vector<std::vector<int>> chords;
        const int mask = eng.uiHeldMask.load();
        if (mask != 0)
        {
            std::vector<int> c;
            for (int pc = 0; pc < 12; ++pc) if ((mask >> pc) & 1) c.push_back (48 + pc);
            chords.push_back (c);
        }
        else
        {
            const auto& demos = demoProgressions();
            const int d = s.demo > 0 ? s.demo : 1;
            for (auto& ch : demos[(size_t) d].chords)
            {
                std::vector<int> c;
                for (int n : ch) if (n >= 0) c.push_back (n);
                chords.push_back (c);
            }
        }
        clip = BassEngine::renderClip (s, chords, bars);
    }

    const int tpq = 960;
    const int ch = juce::jlimit (1, 16, s.outChannel);
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::llround (60000000.0 / juce::jmax (1.0, lastBpm.load()))), 0.0);
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0.0);
    for (auto& n : clip)
    {
        seq.addEvent (juce::MidiMessage::noteOn (ch, n.pitch, (juce::uint8) n.velocity), std::round (n.on * tpq));
        seq.addEvent (juce::MidiMessage::noteOff (ch, n.pitch), std::round (n.off * tpq));
    }
    seq.updateMatchedPairs();
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (tpq);
    mf.addTrack (seq);

    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Bassline Draft");
    dir.createDirectory();
    const auto name = juce::File::createLegalFileName (juce::String ("Bassline ") + styles()[(size_t) s.style].name
                                                       + " " + juce::String (bars) + " bars.mid");
    auto f = dir.getChildFile (name);
    f.deleteFile();
    juce::FileOutputStream os (f);
    if (os.openedOk()) mf.writeTo (os);
    return f;
}

// ---- state ------------------------------------------------------------------------------------

void BasslineProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = params.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    auto* extra = xml->createNewChildElement ("BasslineDraft");
    extra->setAttribute ("seed", juce::String ((juce::int64) seed.load()));
    extra->setAttribute ("presetName", presetName);
    extra->setAttribute ("theme", themeIndex);
    copyXmlToBinary (*xml, destData);
}

void BasslineProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr) return;
    if (auto* extra = xml->getChildByName ("BasslineDraft"))
    {
        seed = (uint32_t) extra->getStringAttribute ("seed", "1").getLargeIntValue();
        presetName = extra->getStringAttribute ("presetName", "Init");
        themeIndex = extra->getIntAttribute ("theme", 0);
        xml->removeChildElement (extra, true);
    }
    if (xml->hasTagName (params.state.getType()))
        params.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* BasslineProcessor::createEditor() { return new BasslineEditor (*this); }

} // namespace bld

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new bld::BasslineProcessor(); }
